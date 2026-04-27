/****************************************************************************
 *文 件 名 称 : algo_interface.h
 *功 能 描 述 : 算法接口实现
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <iostream>
#include <exception>
#include <thread>
#include <mutex>
#include <unistd.h>

#include "util_tools.h"
#include "algo_param_parse.h"
#include "algo_interface.h"
#include "json.hpp"
#include "opencv2/opencv.hpp"
using json = nlohmann::json;
 

/* 算法处理线程 */
void AlgoFramework::algoProcThread()
{
    int Ret = -1;	
	
    while(!(m_ExitThread.load(std::memory_order_acquire)))
    { 	
        
		/* 读取图像帧数据入口 */
		std::shared_ptr<FrameImg> sptrFrame;
        
          	std::unique_lock<std::mutex> lock(m_stdMutex);
            if (m_frameQueue.empty())
            {
                m_cv.wait_for(lock, std::chrono::milliseconds(2000));
                continue;
            }
            //m_cv.wait(lock, [this]() { return !m_frameQueue.empty(); });
            
            bool has_data = m_cv.wait_for(lock, std::chrono::milliseconds(1000), [this]() { 
                                          return !m_frameQueue.empty() || m_ExitThread.load(); 
                                      });
        
        if (m_ExitThread.load(std::memory_order_acquire)) {
            break;  // 退出线程
        }
        if (!has_data) {
            // 超时但没有数据，继续等待
            continue;
        }
            // 取帧
            sptrFrame = std::move(m_frameQueue.front());
            m_frameQueue.pop_front();
            lock.unlock();

        /* 获取原始指针 pFrame */
        FrameImg *pFrame = sptrFrame.get();
        if (nullptr == pFrame)
        {
            LOGE("AlgoFramework: pFrame is nullptr, Exit!\n");
			break;
        }
       
		
		std::vector<ObjInfo> vecObjInfo;
		std::vector<DetectInfo> vecDetectInfo;
		
        /* 读图像宽高 */
        //unsigned int ImgW = pFrame->atPlane[0].Width;
        //unsigned int ImgH = pFrame->atPlane[0].Height;		
		
        /* 检测模型推理 */
        if(m_AlgoProcType & ALGO_PROC_TYPE_DET)
        {
            Ret = m_uniptrDetectModel->inference(pFrame, vecObjInfo);
			if(0 != Ret)
            {
                LOGE("m_uniptrDetectModel->inference Failed !!!\n");
            }
        }
        m_AlgoCfg.CameraId = pFrame->VideoId;
        //printf("\n!!!!!!!!  eventJudgeProcess m_AlgoCfg.CameraId:%d \n",m_AlgoCfg.CameraId);
        /* 事件判断处理 */
        if(0 != m_pEventJudge->eventJudgeProcess(m_AlgoCfg, vecObjInfo))
        {
            LOGE("m_pEventJudge->eventJudgeProcess() Failed !!!\r\n");
        }

		/* 算法结果回调 */
        if(nullptr != m_algoDataCallback) 
        {

            /* 输出检测结果 */
			if(m_AlgoProcType & ALGO_PROC_TYPE_DET)
            {             
                for(int idx = 0; idx < (int)vecObjInfo.size(); idx++)
				{
#if 0
					printf("vecObjInfo[%d].tRectBox.Left_TopX = %d\n", idx, vecObjInfo[idx].tRectBox.Left_TopX);
					printf("vecObjInfo[%d].tRectBox.Left_TopY = %d\n", idx, vecObjInfo[idx].tRectBox.Left_TopY);
					printf("vecObjInfo[%d].tRectBox.Right_BottomX = %d\n", idx, vecObjInfo[idx].tRectBox.Right_BottomX);
					printf("vecObjInfo[%d].tRectBox.Right_BottomY = %d\n", idx, vecObjInfo[idx].tRectBox.Right_BottomY);
                    printf("vecObjInfo[%d].Prop = %.2f\n\n", idx, vecObjInfo[idx].Prop);
                    printf("vecObjInfo[%d].LabelName = %s\n", idx, vecObjInfo[idx].LabelName);
#endif
                    std::string_view labelView(vecObjInfo[idx].LabelName);
                    if(labelView == "wire_drawing")
                    {
                        //printf("appear wire_drawing\n");
                        continue;
                    }
					DetectInfo tDetectInfo = {0};
					tDetectInfo.FrameId = pFrame->FrameId;
					tDetectInfo.tRectBox = vecObjInfo[idx].tRectBox;
                    tDetectInfo.Prop = vecObjInfo[idx].Prop;
					snprintf(tDetectInfo.LabelName, sizeof(tDetectInfo.LabelName), "%s", vecObjInfo[idx].LabelName);
					vecDetectInfo.push_back(tDetectInfo);
				}
                m_algoDataCallback->onDetect(pFrame->FrameId, vecDetectInfo, sptrFrame);
				/* 打印板类型检测数据上报 */
				if(ALGO_TYPE_BOARD_TYPE == m_ModelInitParam.AlgoType) 
				{
					std::string strEventType = std::string("board_type");
				 	std::string strEventData;

					json jsRoot;
					jsRoot["timeStamp"] = Util_GetDateTime();
					jsRoot["eventType"] = strEventType;
					jsRoot["eventResult"] = std::string("no_board");
					jsRoot["imgPath"] = std::string("/home/lyt/wrong_save/boardtype.jpg");
					
				 	for (int idx = 0; idx < (int)vecObjInfo.size(); idx++)
				 	{						
						if (0 == strcmp(vecObjInfo[idx].LabelName,"match"))
				 		{
							/* 打印板类型匹配 */
							jsRoot["eventResult"] = std::string("match");			 			
				 			break;
				 		}
						else if (0 == strcmp(vecObjInfo[idx].LabelName,"mismatch"))
						{
							/* 打印板类型不匹配 */
							jsRoot["eventResult"] = std::string("mismatch");				 			
				 			break;							
						}
				 	}

					strEventData = jsRoot.dump();
				 	m_algoDataCallback->onEvent(strEventType, strEventData);
				}

				/* 异物检测数据上报 */
				if(ALGO_TYPE_FOREIGN_MATTER == m_ModelInitParam.AlgoType)
				{
					std::string strEventType = std::string("foreign_matter");
				 	std::string strEventData;

					json jsRoot;
					jsRoot["timeStamp"] = Util_GetDateTime();
					jsRoot["eventType"] = strEventType;
					jsRoot["eventResult"] = std::string("normal");
					jsRoot["imgPath"] = std::string("/home/lyt/wrong_save/matter.jpg");

					if (vecObjInfo.size() > 0)
					{
						for (int idx = 0; idx < (int)vecObjInfo.size(); idx++)
						{
							/* 判断结果满足异物条件 */
							if (0 == strcmp(vecObjInfo[idx].LabelName,"Possible_ForeignMatter"))
							{
								/* 可能有异物 */
								jsRoot["eventResult"] = std::string("Possible_ForeignMatter");
								break;
							}
							else if (0 == strcmp(vecObjInfo[idx].LabelName,"ForeignMatter"))
							{
								/* 确定有异物 */
								jsRoot["eventResult"] = std::string("ForeignMatter");
								break;
							}
						}
					}
					strEventData = jsRoot.dump();
				 	m_algoDataCallback->onEvent(strEventType, strEventData);
				}
				
				/* 炒面检测数据上报 */
				 if(3 == test_AlgoProcType)
				{            
					std::string strEventType = std::string("live_noodles");
					std::string strEventData;

                    json jsRoot;
                    jsRoot["timeStamp"] = Util_GetDateTime();
                    jsRoot["eventType"] = strEventType;
                    jsRoot["eventResult"] = std::string("normal");
                    jsRoot["imgPath"] = std::string("/home/lyt/wrong_save/noddles.jpg");

					for (int idx = 0; idx < (int)vecObjInfo.size(); idx++)
					{
                        //printf("vecObjInfo[%d].LabelName = %s\n", idx, vecObjInfo[idx].LabelName);
						if (0 == strcmp(vecObjInfo[idx].LabelName,"Middle_Noodles"))
						{
                            //std::cout<<"!!! enter middle noddles !!!"<< std::endl;
							jsRoot["eventResult"] = std::string("Middle_Noodles");
							break;
						}
                        else if(0 == strcmp(vecObjInfo[idx].LabelName,"Heavy_Noodles"))
                        {
                            //std::cout<<"!!! enter heavy noddles !!!"<< std::endl;
                            jsRoot["eventResult"] = std::string("Heavy_Noodles");
							break;
                        }

                        //std::cout<<" dont enter noddles "<< std::endl;
					}	
					strEventData = jsRoot.dump();
                    //std::cout<<"!!!strEventData: "<< strEventData<< std::endl;
					m_algoDataCallback->onEvent(strEventType, strEventData);
				}
			
				/* 喷嘴裹头检测数据上报 */
				if(ALGO_TYPE_NOZZLE_WRAP == m_ModelInitParam.AlgoType)
				{
					std::string strEventType = std::string("nozzle_wrap");
				 	std::string strEventData;

					json jsRoot;
					jsRoot["timeStamp"] = Util_GetDateTime();
					jsRoot["eventType"] = strEventType;
					jsRoot["eventResult"] = std::string("normal");
					jsRoot["imgPath"] = std::string("/home/lyt/wrong_save/nozzle.jpg");
					
				 	for (int idx = 0; idx < (int)vecObjInfo.size(); idx++)
				 	{
						/* 判断结果满足喷嘴裹头条件 */
						if (0 == strcmp(vecObjInfo[idx].LabelName,"Middle_NozzleWrap"))
				 		{
							jsRoot["eventResult"] = std::string("Middle_NozzleWrap");			 			
				 			break;
				 		}
						else if (0 == strcmp(vecObjInfo[idx].LabelName,"Heavy_NozzleWrap"))
						{
							jsRoot["eventResult"] = std::string("Heavy_NozzleWrap");
							break;
						}
				 	}
					strEventData = jsRoot.dump();
				 	m_algoDataCallback->onEvent(strEventType, strEventData);
				}			
            }			
        }
		
		/* 释放管理权 */
		{
			std::lock_guard<std::mutex> lock(m_stdMutex);
			sptrFrame.reset();
		}
    }
}

/* 启动算法 */
int AlgoFramework::startAlgo(const std::string &strCfg) 
{
	LOGI("##########################################\n");
    LOGI("############### startAlgo ################\n");
	LOGI("##########################################\n");
    
    long long StartTime = 0, EndTime = 0;
	
	unsigned int AlgoProcType = 0;
	ALGO_CNF_INFO_ST AlgoCfg{0};
	ModelInitParam modelInitParam{0};

    /* 解析算法初始化参数 */
	if(0 == parseStartCfg(strCfg, AlgoCfg))
	{
		m_AlgoCfg = AlgoCfg;
        test_AlgoProcType =  m_AlgoCfg.AlgoType;
        printf("\n################   start algo m_AlgoCfg.AlgoType:%d \n",m_AlgoCfg.AlgoType);
	}
	else
	{
		LOGE("parse StartCfg Failed !!!\n");
        return -1;
	}

    /* 获取算法处理类型 */
	if(0 == getAlgoProcType(AlgoCfg, AlgoProcType))
	{
        m_AlgoProcType = AlgoProcType;
	}
	else
	{
		LOGE("getAlgoProcType Failed !!!\n");
        return -1;
	}

    /* 检测 */
    if(m_AlgoProcType & ALGO_PROC_TYPE_DET)
    {
		/* 获取检测模型初始化参数 */
		if(0 == getModelInitParam(AlgoCfg, modelInitParam))
		{
			m_ModelInitParam = modelInitParam;
		}
		else
		{
			LOGE("getModelInitParam Failed !!!\n");
            goto ERR_EXIT;
		}

        /* 创建检测模型实例化对象 */
		if(0 != CreateModelDetectInstance(m_uniptrDetectModel))  
			
        {
            LOGE("Create Model Detect Instance Failed !!!\n");
            goto ERR_EXIT;
        }
		
        /* 初始化检测模型 */
        StartTime = Util_GetMillisecondTimeStamp();
        if(0 != m_uniptrDetectModel->modelInit(m_ModelInitParam))
        {
            LOGE("DetectModel init Failed !!!\n");
            goto ERR_EXIT;
        }
        EndTime = Util_GetMillisecondTimeStamp();
        LOGI("DetectModel init cost time:%lld(ms)\n", EndTime - StartTime);
     }
    /* 事件判断 */
    m_pEventJudge = new EventJudge;
    if (nullptr == m_pEventJudge)
    {
        LOGE("new EventJudge Failed !!!\n");
        goto ERR_EXIT;
    }
    if (0 != m_pEventJudge->init(m_AlgoCfg.AlgoType))
    {
        LOGE("m_pEventJudge->init Failed !!!\n");
        goto ERR_EXIT;
    }
	
	/* 创建算法处理线程 */
	m_pthreadAlgoProc = new (std::nothrow)std::thread(&AlgoFramework::algoProcThread, this);
    if(nullptr == m_pthreadAlgoProc)
    {
        LOGE("algoProcess Failed !!!\n");
        goto ERR_EXIT;
    }

    m_InitFlag = true;
    LOGI("startAlgo Success !!!\n");

    return 0;

ERR_EXIT:
    stopAlgo();
    return -1;
}



cv::Mat convertToBGR(FrameImg *pFrame)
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

int AlgoFramework::startAlgoSingle(const std::string &strCfg,FrameImg * pFrame,std::string boardtype)
{
    LOGI("##########################################\n");
    LOGI("############### startSingleAlgo ################\n");
	LOGI("##########################################\n");
    
    long long StartTime = 0, EndTime = 0;
	
	unsigned int AlgoProcType = 0;
	ALGO_CNF_INFO_ST AlgoCfg{0};
	ModelInitParam modelInitParam{0};

    std::vector<ObjInfo> vecObjInfo;
    cv::Mat bgr;
    /* 解析算法初始化参数 */
	if(0 == parseStartCfg(strCfg, AlgoCfg))
	{
		m_AlgoCfg = AlgoCfg;
        test_AlgoProcType =  m_AlgoCfg.AlgoType;
        printf("\n################   start algo m_AlgoCfg.AlgoType:%d \n",m_AlgoCfg.AlgoType);
	}
	else
	{
		LOGE("parse StartCfg Failed !!!\n");
        return -1;
	}

    /* 获取算法处理类型 */
	if(0 == getAlgoProcType(AlgoCfg, AlgoProcType))
	{
        m_AlgoProcType = AlgoProcType;
	}
	else
	{
		LOGE("getAlgoProcType Failed !!!\n");
        return -1;
	}

    /* 检测 */
    if(m_AlgoProcType & ALGO_PROC_TYPE_DET)
    {
		/* 获取检测模型初始化参数 */
		if(0 == getModelInitParam(AlgoCfg, modelInitParam))
		{
			m_ModelInitParam = modelInitParam;
		}
		else
		{
			LOGE("getModelInitParam Failed !!!\n");
            goto ERR_EXIT;
		}

        /* 创建检测模型实例化对象 */
		if(0 != CreateModelDetectInstance(m_uniptrDetectModel))  
			
        {
            LOGE("Create Model Detect Instance Failed !!!\n");
            goto ERR_EXIT;
        }
		
        /* 初始化检测模型 */
        StartTime = Util_GetMillisecondTimeStamp();
        if(0 != m_uniptrDetectModel->modelInit(m_ModelInitParam))
        {
            LOGE("DetectModel init Failed !!!\n");
            goto ERR_EXIT;
        }
        EndTime = Util_GetMillisecondTimeStamp();
        LOGI("DetectModel init cost time:%lld(ms)\n", EndTime - StartTime);
     }

    /* 事件判断 */
    m_pEventJudge = new EventJudge;
    if (nullptr == m_pEventJudge)
    {
        LOGE("new EventJudge Failed !!!\n");
        goto ERR_EXIT;
    }
    if (0 != m_pEventJudge->init(m_AlgoCfg.AlgoType))
    {
        LOGE("m_pEventJudge->init Failed !!!\n");
        goto ERR_EXIT;
    }

	if(m_AlgoProcType & ALGO_PROC_TYPE_DET)
    {
		if(0 != m_uniptrDetectModel->inference(pFrame, vecObjInfo))
        {
            LOGE("m_uniptrDetectModel->inference Failed !!!\n");
        }
    }
    
    snprintf( m_AlgoCfg.BoardType, sizeof( m_AlgoCfg.BoardType), "%s", boardtype.c_str());
    /* 事件判断处理 */
    if(0 != m_pEventJudge->eventJudgeProcess(m_AlgoCfg, vecObjInfo))
    {
        LOGE("m_pEventJudge->eventJudgeProcess() Failed !!!\r\n");
    }
    for(int idx = 0; idx < (int)vecObjInfo.size(); idx++)
    {
		printf("vecObjInfo[%d].tRectBox.Left_TopX = %d\n", idx, vecObjInfo[idx].tRectBox.Left_TopX);
		printf("vecObjInfo[%d].tRectBox.Left_TopY = %d\n", idx, vecObjInfo[idx].tRectBox.Left_TopY);
		printf("vecObjInfo[%d].tRectBox.Right_BottomX = %d\n", idx, vecObjInfo[idx].tRectBox.Right_BottomX);
		printf("vecObjInfo[%d].tRectBox.Right_BottomY = %d\n", idx, vecObjInfo[idx].tRectBox.Right_BottomY);
		printf("vecObjInfo[%d].LabelName = %s\n", idx, vecObjInfo[idx].LabelName);
		printf("vecObjInfo[%d].Prop = %.2f\n\n", idx, vecObjInfo[idx].Prop);
	}
    printf("\n onDetect  vecObjInfo.size():%d !!!!\n",vecObjInfo.size());
    if (m_resultCallback) 
    {
        std::cout << "DataProcessor: Calling callback with " << vecObjInfo.size() << " results\n";
        m_resultCallback(vecObjInfo);
    }

ERR_EXIT:
    stopAlgo();
    return 0;
}



int AlgoFramework::feedFrame(std::shared_ptr<FrameImg> sptrFrame)
{
	if(!m_InitFlag)
    {
        LOGE("Not Initialized !!!\n");
        return -1;
    }
	//printf("\n 2222222222222222222  m_AlgoType==%d   !!!!\n",m_AlgoProcType);
	std::lock_guard<std::mutex> lock(m_stdMutex);

    /* 空帧：结束信号 */
    if (!sptrFrame)
    {
        m_frameQueue.push_back(nullptr);
        m_cv.notify_one();
        return 0;
    }
    if(test_AlgoProcType == 2)
    /* 正常帧：队列缓冲，避免覆盖 */
    if (m_frameQueue.size() >= MAX_QUEUE_SIZE)
    {
        LOGI("AlgoFramework: Algo Frame Queue full, drop oldest frame %llu\n", m_frameQueue.front()->FrameId);
        m_frameQueue.pop_front();
    }

    m_frameQueue.push_back(std::move(sptrFrame));
    m_cv.notify_one();

	return 0;
}

/* 设置数据回调，用于算法结果图像显示 */
int AlgoFramework::setAlgoDataCallback(AlgoDataCallback *callback)
{
    LOGI("setAlgoDataCallback!!! \n");

    if(callback && (nullptr == m_algoDataCallback))
    {
        m_algoDataCallback = callback;
		LOGI("setAlgoDataCallback Success !!!\n");
    }
    else
    {
        LOGE("setAlgoDataCallback Failed !!!\n");
        return -1;
    }
    
    return 0;
}

/* 停止算法 */
int AlgoFramework::stopAlgo()
{
    int Ret = 0;
    LOGI("stopAlgo !!!\n");

    m_InitFlag = false;

	/* 唤醒等待的线程 */
	m_cv.notify_all();   
	printf("\nstep 1\n");
    if(m_pthreadAlgoProc)
    {
        printf("\nstep 2\n");
        if(m_pthreadAlgoProc->joinable())
        {
			m_ExitThread.store(true, std::memory_order_release);
			printf("\nstep 3\n");
            /* 等待线程执行完毕 */
			m_pthreadAlgoProc->join();
            printf("\nstep 4\n");
        }
        printf("\nstep 5\n");
        delete m_pthreadAlgoProc;
        m_pthreadAlgoProc = nullptr;
    }

	/* 清理队列 */
    {
        std::lock_guard<std::mutex> lock(m_stdMutex);
        m_frameQueue.clear();
        m_sptrFrame.reset();
    }

    m_uniptrDetectModel.reset(nullptr);
    m_uniptrClassifyModel.reset(nullptr);

    if (nullptr != m_pEventJudge)
    {
        delete m_pEventJudge;
        m_pEventJudge = nullptr;
    }

    LOGI("algoProcThread Finish, StopAlgo Success !!!\n");
    return Ret;
}

/* 析构，释放资源 */
AlgoFramework::~AlgoFramework()
{
	stopAlgo();
	
	LOGI("~AlgoFramework !!!\n");
}

/* 创建算法接口实例对象 */
int CreateAlgoInterfaceInstance(std::unique_ptr<AlgoInterface> &algoInterface)
{
    std::unique_ptr<AlgoFramework> instance_tmp(new AlgoFramework);
    if(nullptr == instance_tmp.get())
    {
        LOGE("new AlgoFramework Failed !!!\n");
        return -1;
    }

	algoInterface = std::move(instance_tmp);
	LOGI("Create AlgoInterfaceInstance Success !!!\n");
    return 0;
}

/* 获取算法版本信息 */
int GetAlgoVersion(std::string &strVersion)
{
    char Version[256] = {0};
    snprintf(Version, sizeof(Version), "AlgoFramework V1.0 %s %s", __DATE__, __TIME__);
    strVersion = std::string(Version);

    return 0;
}
