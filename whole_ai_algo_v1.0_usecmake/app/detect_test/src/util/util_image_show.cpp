#include <unistd.h>
#include <exception>
#include <chrono>
 
#include "util_image_show.h"
#include "util_tools.h"
#include "http_streamer.h"
#include "util_websocket.h"

extern WebSocketClient client;


extern bool test_stop_case;
//-----------------------------------------------------------------

int ImageShow::onEvent(const std::string &strEventType, const std::string &strEventData)
{
	//LOGI("onEvent !!!\n");
	//std::cout<<"strEventType: "<<strEventType<< std::endl;
	//实况炒面事件
	if ("live_noodles" == strEventType)
	{
		try
        {
            json jsRoot = json::parse(strEventData, nullptr, false);
				
			std::string strTimeStamp = jsRoot["timeStamp"].get<std::string>();
			std::string _strEventType = jsRoot["eventType"].get<std::string>();
			std::string strEventResult = jsRoot["eventResult"].get<std::string>();
			std::string strImgPath = jsRoot["imgPath"].get<std::string>();
				
			snprintf(m_LiveNoodlesEventResult.timeStamp, sizeof(m_LiveNoodlesEventResult.timeStamp), "%s", strTimeStamp.c_str());
			snprintf(m_LiveNoodlesEventResult.eventType, sizeof(m_LiveNoodlesEventResult.eventType), "%s", _strEventType.c_str());
			snprintf(m_LiveNoodlesEventResult.eventResult, sizeof(m_LiveNoodlesEventResult.eventResult), "%s", strEventResult.c_str());
			snprintf(m_LiveNoodlesEventResult.imgPath, sizeof(m_LiveNoodlesEventResult.imgPath), "%s", strImgPath.c_str());
			//std::cout<< "m_LiveNoodlesEventResult.eventResult"<< m_LiveNoodlesEventResult.eventResult<< std::endl;
			wrong_send = strEventData;
        }
        catch (std::exception &e)
        {
            LOGE("exception: %s\n", e.what());
        }
	}
	//喷嘴炒面事件
	else if("nozzle_noodles" == strEventType)
	{
		try
        {
			json jsRoot = json::parse(strEventData, nullptr, false);
				
        }
        catch (std::exception &e)
        {
            LOGE("exception: %s\n", e.what());
        }
	}
	//喷嘴裹头事件
	else if("nozzle_wrap" == strEventType)
	{
		try
		{
			json jsRoot = json::parse(strEventData.c_str(), nullptr, false);

			std::string strTimeStamp = jsRoot["timeStamp"].get<std::string>();
			std::string _strEventType = jsRoot["eventType"].get<std::string>();
			std::string strEventResult = jsRoot["eventResult"].get<std::string>();
			std::string strImgPath = jsRoot["imgPath"].get<std::string>();
			snprintf(m_NozzleWrapEventResult.timeStamp, sizeof(m_NozzleWrapEventResult.timeStamp), "%s", strTimeStamp.c_str());
			snprintf(m_NozzleWrapEventResult.eventType, sizeof(m_NozzleWrapEventResult.eventType), "%s", _strEventType.c_str());
			snprintf(m_NozzleWrapEventResult.eventResult, sizeof(m_NozzleWrapEventResult.eventResult), "%s", strEventResult.c_str());
			snprintf(m_NozzleWrapEventResult.imgPath, sizeof(m_NozzleWrapEventResult.imgPath), "%s", strImgPath.c_str());			
			wrong_send = strEventData;
		}
		catch (std::exception &e)
		{
			LOGE("exception: %s\n", e.what());
		}						
	}
		//打印板类型事件
	else if("board_type" == strEventType)
	{
		try
		{
			json jsRoot = json::parse(strEventData.c_str(), nullptr, false);
				
		}
		catch (std::exception &e)
		{
			LOGE("exception: %s\n", e.what());
		}			
	}
	//实况异物事件
	else if("foreign_matter" == strEventType)
	{
		try
		{
			json jsRoot = json::parse(strEventData.c_str(), nullptr, false);

			std::string strTimeStamp = jsRoot["timeStamp"].get<std::string>();
			std::string _strEventType = jsRoot["eventType"].get<std::string>();
			std::string strEventResult = jsRoot["eventResult"].get<std::string>();
			std::string strImgPath = jsRoot["imgPath"].get<std::string>();

			snprintf(m_ForeignMatterEventResult.timeStamp, sizeof(m_ForeignMatterEventResult.timeStamp), "%s", strTimeStamp.c_str());
			snprintf(m_ForeignMatterEventResult.eventType, sizeof(m_ForeignMatterEventResult.eventType), "%s", _strEventType.c_str());
			snprintf(m_ForeignMatterEventResult.eventResult, sizeof(m_ForeignMatterEventResult.eventResult), "%s", strEventResult.c_str());
			snprintf(m_ForeignMatterEventResult.imgPath, sizeof(m_ForeignMatterEventResult.imgPath), "%s", strImgPath.c_str());
			wrong_send = strEventData;
		}
		catch (std::exception &e)
		{
			LOGE("exception: %s\n", e.what());
		}
	}
		
	return 0;
}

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
		/* 打印板类型检测OSD */
		if (ALGO_TYPE_BOARD_TYPE == m_AlgoType)
		{
			m_PutBoardTypeOSD = true;
		}
		
		/* 异物检测OSD */
		if( ALGO_TYPE_FOREIGN_MATTER == m_AlgoType)
		{
			m_PutForeignMatterOSD = true;
		}
		
		/* 实况炒面检测OSD */
		if (ALGO_TYPE_LIVE_NOODLES == m_AlgoType)
		{
			m_PutLiveNoodlesOSD = true;
		}

		/* 喷嘴裹头OSD */
		if (ALGO_TYPE_NOZZLE_WRAP == m_AlgoType)
		{
			m_PutNozzleWrapOSD = true;
		}
		
		/* 喷嘴炒面检测OSD */
		if (ALGO_TYPE_NOZZLE_NOODLES == m_AlgoType)
		{
			m_PutNozzleNoodlesOSD = true;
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

void ImageShow::putEventResultOSD(cv::Mat &Frame_BGR, const std::string text_osd)
{
	/* 文本尺寸计算 */
	int thickness = 2;
	int baseline;
	double fontScale = 1.2;
 
	/* 计算背景区域大小（文本尺寸 + 四周各10像素）*/
	cv::Size text_size = cv::getTextSize(text_osd, cv::FONT_HERSHEY_COMPLEX, fontScale, thickness, &baseline);	
	int padding = 10;
	int bg_width = text_size.width + 2 * padding;
	int bg_height = text_size.height + baseline + 2 * padding;
 
	/* 右边距保留10像素, 上边距保留20像素 */
	int bg_x = Frame_BGR.cols - bg_width - padding;  
	int bg_y = 2 * padding;  

	cv::Rect bgRect(bg_x, bg_y, bg_width, bg_height);
	cv::rectangle(Frame_BGR, bgRect, cv::Scalar(0, 255, 0), -1);
 
	/* 文本位置:水平居中, 垂直居中 */
	cv::Point text_position(bgRect.x + (bg_width - text_size.width) / 2,
                            bgRect.y + (bg_height + text_size.height - baseline) / 2);

	/* 绘制文本 */
	cv::putText(Frame_BGR, text_osd, text_position, cv::FONT_HERSHEY_COMPLEX, 
				fontScale, cv::Scalar(0, 0, 255), thickness);	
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

	bool eventFlag = false;
	std::string strEventResult;
	int frameCount_OSD = 0;
	//while (true == m_ImgShow || true == m_ImgSave)
	while(!test_stop_case)
	{
		OnDetectInfo tOnDetectInfo;
        
        {
			std::unique_lock<std::mutex> lock(m_queueMutex);

			if (m_resultQueue.empty())
            {
				if (m_queueCondVar.wait_for(lock, std::chrono::milliseconds(10)) == std::cv_status::timeout)
                {
                    continue;
                }

                if (m_resultQueue.empty())
                {
                    continue;
                }
            }
			//m_queueCondVar.wait(lock, [this]() { return !m_resultQueue.empty(); });
			tOnDetectInfo = std::move(m_resultQueue.front());
			m_resultQueue.pop();
			lock.unlock();
		}
       	if (tOnDetectInfo.bFrameExit) break;

		if (tOnDetectInfo.sptrFrame)
		{
			// 转换为BGR, 用于显示
			if (!tOnDetectInfo.sptrFrame.get()) {
				LOGE("processFrame: null frame\n");
				return;
			}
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
				cv::Mat Frame_BGR_UPTO = Frame_BGR_Resize.clone();
				if (m_PutLiveNoodlesOSD)
				{
					/* 实况炒面事件OSD显示 */
					std::string text_osd;
					if (std::string("Middle_Noodles") == m_LiveNoodlesEventResult.eventResult
						|| std::string("Heavy_Noodles") == m_LiveNoodlesEventResult.eventResult)
					{
						eventFlag = true;
						wrong_send_switch = true;
						strEventResult = m_LiveNoodlesEventResult.eventResult;
					}

					if (eventFlag)
					{
						text_osd = std::string("Event Result: ") + strEventResult;
						frameCount_OSD++;
						if (frameCount_OSD >= 10)
						{
							/* 检测到炒面事件后在画面上显示10帧 */
							frameCount_OSD = 0;
							eventFlag = false;
						}
					}
					else
					{
						text_osd = std::string("Event Result: normal");
					}

					putEventResultOSD(Frame_BGR_Resize, text_osd);
				}

				/* 打印板类型事件OSD */
				if (m_PutBoardTypeOSD)
				{

				}

				/* 异物检测事件OSD */
				if (m_PutForeignMatterOSD)
				{
					std::string text_osd;
					text_osd = std::string("Event Result: ") + m_ForeignMatterEventResult.eventResult;
					putEventResultOSD(Frame_BGR_Resize, text_osd);	
					if (std::string("Possible_ForeignMatter") == m_ForeignMatterEventResult.eventResult
						|| std::string("ForeignMatter") == m_ForeignMatterEventResult.eventResult)
					{
						wrong_send_switch = true;
					}



				}

				/* 喷嘴裹头事件OSD */
				if (m_PutNozzleWrapOSD)
				{
					/* 喷嘴裹头事件OSD显示 */
					std::string text_osd;
					if (std::string("Middle_NozzleWrap") == m_NozzleWrapEventResult.eventResult
						|| std::string("Heavy_NozzleWrap") == m_NozzleWrapEventResult.eventResult)
					{
						eventFlag = true;
						wrong_send_switch = true;
						strEventResult = m_NozzleWrapEventResult.eventResult;
					}

					if (eventFlag)
					{
						text_osd = std::string("Event Result: ") + strEventResult;
						frameCount_OSD++;
						if (frameCount_OSD >= 10)
						{
							/* 检测到喷嘴裹头事件后在画面上显示10帧 */
							frameCount_OSD = 0;
							eventFlag = false;
						}
					}
					else
					{
						text_osd = std::string("Event Result: normal");
					}

					putEventResultOSD(Frame_BGR_Resize, text_osd);
				}

				/* 喷嘴炒面事件OSD */
				if (m_PutNozzleNoodlesOSD)
				{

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
					if(true == wrong_send_switch)
					{
						cv::rectangle(Frame_BGR_UPTO, cv::Point(pRectBox->Left_TopX/m_ResizeScale, pRectBox->Left_TopY/m_ResizeScale),
                        cv::Point(pRectBox->Right_BottomX/m_ResizeScale, pRectBox->Right_BottomY/m_ResizeScale),
                        cv::Scalar(0, 0, 255), 2, 8, 0);
					}			  
			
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
					
            		int comback = input_image_opencv(Frame_BGR_Resize, m_ChannelId);
					printf("\ninput_image_opencv m_AlgoType:%d m_ChannelId:%d comback:%d\n",m_AlgoType,m_ChannelId,comback);

					//uint32_t costTime = Util_GetMillisecondTimeStamp() - curTime;
					//LOGI("############ costTime = %d\n", costTime);
#if 0
					cv::imshow("detect result", Frame_BGR_Resize);
					cv::waitKey(1);
#endif
				}
				if(true == wrong_send_switch && m_PutLiveNoodlesOSD)
				{
					bool success = cv::imwrite("/home/lyt/wrong_save/noddles.jpg", Frame_BGR_UPTO);
					printf("\nimwrite noddles success:%d\n",success);
					wrong_send_switch = false;
					std::cout << "send noddles message:" << wrong_send << std::endl;
					if(!wrong_send.empty())
					{
						if (!client.sendText(wrong_send)) {
							std::cerr << "send noddles error !" << std::endl;
						}
						wrong_send.clear();
					}

				}

				//printf("\nwrong_send_switch:%d m_PutNozzleWrapOSD:%d \n",wrong_send_switch,m_PutForeignMatterOSD);
				if(true == wrong_send_switch && m_PutForeignMatterOSD)
				{
					bool success = cv::imwrite("/home/lyt/wrong_save/matter.jpg", Frame_BGR_UPTO);
					printf("\nimwrite matter success:%d\n",success);
					wrong_send_switch = false;
					std::cout << "send matter message:" << wrong_send << std::endl;
					if(!wrong_send.empty())
					{
						if (!client.sendText(wrong_send)) {
							std::cerr << "send matter error !" << std::endl;
						}
						wrong_send.clear();
					}

				}

				if(true == wrong_send_switch && m_PutNozzleWrapOSD)
				{
					bool success = cv::imwrite("/home/lyt/wrong_save/nozzle.jpg", Frame_BGR_UPTO);
					printf("\nimwrite nozzle success:%d\n",success);
					wrong_send_switch = false;
					std::cout << "send nozzle message:" << wrong_send << std::endl;
					if(!wrong_send.empty())
					{
						if (!client.sendText(wrong_send)) {
							std::cerr << "send nozzle error !" << std::endl;
						}
						wrong_send.clear();
					}

				}
				/* 保存检测结果 */
				// if (true == m_ImgSave)
				// {
				// 	m_VideoWriter.write(Frame_BGR_Resize);			
				// }
			}
		}
	}

	if (m_ImgShow)
    {
        //cv::destroyWindow("detect result");
    }
}



int ImageShow::stopImageshow()
{
	if (m_pthreadImgShow)
	{
		printf("\nshow step 1\n");
		if (m_pthreadImgShow->joinable())
		{
			printf("\nshow step 2\n");
			m_pthreadImgShow->join();
		}
		printf("\nshow step 3\n");
		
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
