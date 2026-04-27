#include <unistd.h>
#include <exception>
#include <chrono>
 
#include "util_image_show.h"
#include "util_tools.h"
#include "json.hpp"
#include "http_streamer.h"


//-----------------------------------------------------------------
using json = nlohmann::json;


int ImageShow::setNeedType(bool ImgShow,bool ImgSave,int AlgoType,int ChannelId,const std::string &strCfg)
{
	m_ImgShow = ImgShow;
	m_ImgSave = ImgSave;
	m_AlgoType = AlgoType;
	m_ChannelId = ChannelId;
	m_strCfg = strCfg;
    json jsRoot = json::parse(m_strCfg.c_str(), nullptr, false);
    m_ImgW = jsRoot["imgW"].get<int>();
    m_ImgH = jsRoot["imgH"].get<int>();
	if (0 == m_ImgW || 0 == m_ImgH)
	{
		LOGE("m_ImgW or m_ImgH is 0!\n");
		return -1;
	}
	LOGI("setCfg success!\n");
	return 0;
}
int ImageShow::createAlgoInst()
{
	return CreateAlgoInterfaceInstance(m_uniptrAlgoInstance);
}

void ImageShow::addFrame(const SubscribeData &SubData)
{
	if (!SubData.bFrameEnd)
    {
		printf("\n44444444 enter addFrame AlgoType:%d VideoId:%d SubscribeId:%d \n",m_AlgoType,SubData.VideoId,SubData.SubscribeId);
        // 直接送入算法
        if (m_uniptrAlgoInstance)
        {
            m_uniptrAlgoInstance->feedFrame(SubData.sptrFrame);
        }
    }
    else
    {
        // 结束帧：传递空帧给算法
        if (m_uniptrAlgoInstance)
        {
            m_uniptrAlgoInstance->feedFrame(nullptr);
        }

        {
			std::lock_guard<std::mutex> lock(m_queueMutex);

			OnDetectInfo result;
            result.bFrameExit = true;
            result.sptrFrame = nullptr;
            m_resultQueue.push(std::move(result));
			m_queueCondVar.notify_one();
        }

        LOGI("SubData Frame End, Exit !!!\n");
        g_bExit = true;
    }
}

int ImageShow::startAlgo(const std::string &strCfg)
{
	 int Ret = -1;
	 
	 /* 启动算法 */
	 Ret = m_uniptrAlgoInstance->startAlgo(strCfg);
     if (0 != Ret)
     {
        LOGE("m_uniptrAlgoInstance->startAlgo() Failed !!!\n");
        return -1;
     }
	
    /* 设置数据回调 */
	Ret = m_uniptrAlgoInstance->setAlgoDataCallback(this);
    if (0 != Ret) 
    {
        LOGE("m_uniptrAlgoInstance->setAlgoDataCallback() Failed !!!\n");
        return -1;
    }
	
	return 0;
}

int ImageShow::initImageShow()
{
	LOGI("m_ImgShow[%d], m_ImgSave[%d]\n", m_ImgShow, m_ImgSave);

	if (true == m_ImgShow || true == m_ImgSave)
	{			
		/* 炒面检测OSD */
		if (ALGO_TYPE_NOODLES == m_AlgoType)
		{
			m_PutNoodlesOSD = true;
		}
		
		/* 异物检测OSD */
		if( ALGO_TYPE_FOREIGN_MATTER == m_AlgoType)
		{
			m_PutForeignMatterOSD = true;
		}
		
		/* 喷嘴裹头OSD */
		if (ALGO_TYPE_NOZZLE_WRAP == m_AlgoType)
		{
			m_PutNozzleWrapOSD = true;
		}

		/* 缩放比例 */
		if (m_ImgH >= 1080)
		{
			m_ResizeScale = 2;
		}
		else if (m_ImgH >= 480)
		{
			m_ResizeScale = 1;
		}
		m_ImgH = m_ImgH/m_ResizeScale;
		m_ImgW = m_ImgW/m_ResizeScale;
		
		if (true == m_ImgSave)
    	{
			Util_MkDir("./result");
            m_VideoSavePath = "./result/" + Util_GetDateTime() + "_out.mp4";
			
			bool bRet = m_VideoWriter.open(m_VideoSavePath.c_str(), cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), m_Fps, cv::Size(m_ImgW, m_ImgH));
			if (!bRet)
			{
				printf("Open[%s] Failed !!!\n", m_VideoSavePath.c_str());
				return -1;
			}
            else
            {
            	m_VideoWriter.set(cv::VIDEOWRITER_PROP_QUALITY, 100);
				printf("Open[%s] Success !!!\n", m_VideoSavePath.c_str());
            }
		}
		
		m_pthreadImgShow = new (std::nothrow)std::thread(&ImageShow::imageShowThread, this);
		if (nullptr == m_pthreadImgShow)
		{
			printf("new m_pthreadImgShow Failed !!!\n");
			return -1;
		}
		else
		{
			printf("new m_pthreadImgShow Success !!!\n");
		}
	}

	return 0;
}

cv::Mat ImageShow::convertToBGR(FrameImg *pFrame)
{
    if (!pFrame || !pFrame->WrapImg.atPlane[0].pVirBuffer) 
    {
        LOGE("convertToBGR: null frame or buffer\n");
        return cv::Mat();
    }
    
    WrapImage &WrapImg = pFrame->WrapImg;
    void *pVirBuff = WrapImg.atPlane[0].pVirBuffer;
    unsigned int ImgW = WrapImg.atPlane[0].Width;
    unsigned int ImgH = WrapImg.atPlane[0].Height;
    
    try 
	{
        switch (WrapImg.ImgType)
        {
        	case IMAGE_BGR24:
            	return cv::Mat(cv::Size(ImgW, ImgH), CV_8UC3, pVirBuff).clone();

        	case IMAGE_RGB24:
            	{
                	cv::Mat rgb(cv::Size(ImgW, ImgH), CV_8UC3, pVirBuff);
                	cv::Mat bgr;
                	cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
                	return bgr;
            	}

        	case IMAGE_NV12:
            	{
                	cv::Mat nv12(ImgH * 3/2, ImgW, CV_8UC1, pVirBuff);
                	cv::Mat bgr;
                	cv::cvtColor(nv12, bgr, cv::COLOR_YUV2BGR_NV12);
                	return bgr;
            	}

        	case IMAGE_NV21:
            	{
                	cv::Mat nv21(ImgH * 3/2, ImgW, CV_8UC1, pVirBuff);
                	cv::Mat bgr;
                	cv::cvtColor(nv21, bgr, cv::COLOR_YUV2BGR_NV21);
                	return bgr;
            	}

        	case IMAGE_I420:
            	{
                	cv::Mat i420(ImgH * 3/2, ImgW, CV_8UC1, pVirBuff);
                	cv::Mat bgr;
                	cv::cvtColor(i420, bgr, cv::COLOR_YUV2BGR_I420);
                	return bgr;
            	}

        	default:
            	LOGE("convertToBGR: unsupported format %d\n", WrapImg.ImgType);
            	return cv::Mat();
        }
    } 
	catch (const std::exception &e) 
	{
        LOGE("convertToBGR exception: %s\n", e.what());
        return cv::Mat();
    }
}

void ImageShow::imageShowThread()
{
	try
	{
		pthread_setname_np(pthread_self(), "imageShowThread");
	}
	catch (const std::exception& e) 
	{
		printf("Exception in imageShowThread: %s", e.what());
		return;
	}

	while (true == m_ImgShow || true == m_ImgSave)
	{
		OnDetectInfo tOnDetectInfo;
        
        //{
			std::unique_lock<std::mutex> lock(m_queueMutex);

			// if (m_resultQueue.empty())
            // {
			// 	if (m_queueCondVar.wait_for(lock, std::chrono::milliseconds(10)) == std::cv_status::timeout)
            //     {
            //         continue;
            //     }

            //     if (m_resultQueue.empty())
            //     {
            //         continue;
            //     }
            // }
			m_queueCondVar.wait(lock, [this]() { return !m_resultQueue.empty(); });
			tOnDetectInfo = std::move(m_resultQueue.front());
			m_resultQueue.pop();
			lock.unlock();
		//}
       	if (tOnDetectInfo.bFrameExit) break;

		if (tOnDetectInfo.sptrFrame)
		{
			// 转换为BGR, 用于显示
			cv::Mat bgr = convertToBGR(tOnDetectInfo.sptrFrame.get());
			tOnDetectInfo.sptrFrame.reset();
			if (!bgr.empty())
			{
				cv::Mat Frame_BGR_Resize;
				if (m_ResizeScale > 1)
				{
                	cv::resize(bgr, Frame_BGR_Resize, cv::Size(bgr.cols / m_ResizeScale, bgr.rows / m_ResizeScale));
				}
				else
				{
					Frame_BGR_Resize = bgr.clone();
				}
	
				/* 画检测结果 */
 				char text[256];  
				int text_positionX;
				int text_positionY;	
				for (int Idx = 0; Idx < tOnDetectInfo.vecDetectInfo.size(); Idx++)
				{
					/* 画目标框 */
					RectBox *pRectBox = &tOnDetectInfo.vecDetectInfo[Idx].tRectBox;
					cv::rectangle(Frame_BGR_Resize, cv::Point(pRectBox->Left_TopX/m_ResizeScale, pRectBox->Left_TopY/m_ResizeScale),
                          		cv::Point(pRectBox->Right_BottomX/m_ResizeScale, pRectBox->Right_BottomY/m_ResizeScale),
                          		cv::Scalar(0, 0, 255), 2, 8, 0);			  
			
					/* 添加文字信息 */
					text_positionX = pRectBox->Left_TopX/m_ResizeScale;
					if (pRectBox->Left_TopY/m_ResizeScale > 10)
					{
						text_positionY = pRectBox->Left_TopY/m_ResizeScale - 10;
					}
					else
					{
						text_positionY = pRectBox->Left_TopY/m_ResizeScale;
					}

					sprintf(text, "%s %.1f%%", tOnDetectInfo.vecDetectInfo[Idx].LabelName, tOnDetectInfo.vecDetectInfo[Idx].Prop * 100);

					cv::putText(Frame_BGR_Resize, text, cv::Point(text_positionX, text_positionY), cv::FONT_HERSHEY_COMPLEX, 0.5, cv::Scalar(0, 0, 255), 1);
				}

				/* 显示结果 */
				if (true == m_ImgShow)
				{	
					/* 基于OpenCV编码jpeg后进行http推流 */
					//uint32_t curTime = Util_GetMillisecondTimeStamp();
					printf("\ninput_image_opencv m_AlgoType:%d m_ChannelId:%d\n",m_AlgoType,m_ChannelId);
            		int comback = input_image_opencv(Frame_BGR_Resize, m_ChannelId);

					//uint32_t costTime = Util_GetMillisecondTimeStamp() - curTime;
					//LOGI("############ costTime = %d\n", costTime);
#if 0
					cv::imshow("detect result", Frame_BGR_Resize);
					cv::waitKey(1);
#endif
				}
			
				/* 保存检测结果 */
				if (true == m_ImgSave)
				{
					m_VideoWriter.write(Frame_BGR_Resize);			
				}
			}
		}
	}

	if (m_ImgShow)
    {
        //cv::destroyWindow("detect result");
    }
}

/* OSD 显示 */
void ImageShow::PutResultOSD()
{
	

}

int ImageShow::stopImageshow()
{
	if (m_pthreadImgShow)
	{
		if (m_pthreadImgShow->joinable())
		{
			m_pthreadImgShow->join();
		}
		
		delete m_pthreadImgShow;
		m_pthreadImgShow = nullptr;
		
		if (m_VideoWriter.isOpened())
		{
			m_VideoWriter.release();
		}
	}

	{
        std::lock_guard<std::mutex> lock(m_queueMutex);
        while (!m_resultQueue.empty())
        {
            m_resultQueue.pop();
        }
    }

	m_ImgShow = false;
	m_ImgSave = false;

	return 0;
}

ImageShow::~ImageShow()
{
	if (m_uniptrAlgoInstance)
	{
		m_uniptrAlgoInstance.reset(nullptr);
	}
	
	stopImageshow();

	LOGI("~ImageShow()\n");
}
