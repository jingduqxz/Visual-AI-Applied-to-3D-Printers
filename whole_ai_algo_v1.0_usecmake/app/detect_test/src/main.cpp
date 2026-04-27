#include <iostream>
#include <stdio.h>
#include <memory>
#include <thread>
#include <chrono>
#include <unistd.h>
#include <cstdlib>

#include "json.hpp"
#include "util_parser.h"
#include "util_frame.h"
#include "util_image_show.h"
#include "algo_interface.h"
#include "http_streamer.h"

#include"util_usbvideo.h"

#include "util_preprint.h"

#include "util_websocket.h"

#include <nlohmann/json.hpp>
using json = nlohmann::json;

/* 主进程退出标志 */
bool g_bExit = false;

bool test_stop_case = false;

int collect_speed = 1;

int puase_or_continue = 0;
//创建客户端实例
WebSocketClient client("127.0.0.1", 8080, "/");
//----------------------------------------------------------------------

int main(int argc, char *argv[])
{
    std::string strCfg[3];
    std::string strCfg_pre[2];
    int AlgoType[3] = {3,2,4};
    int AlgoType_pre[2] = {1,2};
    bool start_print = false;
    bool hit_onprint = false;
    int print_algo_type[3] = {0};
    int Ret = 0;
	if (1 == argc)
    {
        printf("usage:\n  detect_test config.ini\n");
		return 0;
    }

	ParamParser parser = ParamParser();
	Ret = parser.initFromFile(argv[1]);
	if (0 != Ret)
    {
        printf("Parser Init Failed\r\n");
        return -1;
    }
    const char *pVideoPath = PARSER_GET_VIDEO_PATH();
	const char *pVideoPath_1 = PARSER_GET_VIDEO_1_PATH();
	const char *pVideoPath_2 = PARSER_GET_VIDEO_2_PATH();

	int ImgShow = PARSER_GET_IMAGE_SHOW();
    int ImgSave = PARSER_GET_IMAGE_SAVE();
	int ImgType = PARSER_GET_IMAGE_TYPE();
	int VideoChange = PARSER_GET_VIDEO_CHANGE();
    collect_speed = PARSER_GET_COLLECT_SPEED();
	printf("pVideoPath = %s pVideoPath_1 = %s pVideoPath_2 = %s VideoChange = %d \n", pVideoPath,pVideoPath_1,pVideoPath_2,VideoChange);

	/* 创建HTTP推流服务 */
    if (1 == ImgShow)
    {
        if (0 != start_http_streamer(8081, (char *)"./www/", 3))
        {
            printf("start_output_http Failed !!!\n");
            return -1;
        }
        else
        {
            printf("!!!!!!!!!!!!!!!!!! start_output_http succeed !!!!!!!!!!!!!!!!!!!!\n");
        }

    }

    for(int i = 0; i < 2; i++)
	{
		char ModelDir[PATH_MAX_SIZE] = {0};
		nlohmann::json jsRoot;
		if (AlgoType_pre[i] == ALGO_TYPE_BOARD_TYPE)
		{
			snprintf(ModelDir, sizeof(ModelDir), "/opt/model/board_type");
		}
		else if (AlgoType_pre[i] == ALGO_TYPE_FOREIGN_MATTER)
		{
			snprintf(ModelDir, sizeof(ModelDir), "/opt/model/foreign_matter");
		}
		jsRoot["algoType"] = AlgoType_pre[i];
		jsRoot["modelDir"] = ModelDir;
		jsRoot["imgW"] = 1920;
		jsRoot["imgH"] = 1080;
		strCfg_pre[i]= jsRoot.dump();
		printf("\n!!!!!!  strCfg_pre %d= %s\n",i,strCfg_pre[i].c_str());
    }
    for(int i = 0; i < 3; i++)
	{
		char ModelDir[PATH_MAX_SIZE] = {0};
		nlohmann::json jsRoot;
		if (AlgoType[i] == ALGO_TYPE_LIVE_NOODLES)
		{
			snprintf(ModelDir, sizeof(ModelDir), "/opt/model/noodles");
		}
		else if (AlgoType[i] == ALGO_TYPE_FOREIGN_MATTER)
		{
			snprintf(ModelDir, sizeof(ModelDir), "/opt/model/foreign_matter");
		}
		else if(AlgoType[i] == ALGO_TYPE_NOZZLE_WRAP)
		{
			snprintf(ModelDir, sizeof(ModelDir), "/opt/model/nozzle_wrap");
		}
		jsRoot["algoType"] = AlgoType[i];
		jsRoot["modelDir"] = ModelDir;
		jsRoot["imgW"] = 1920;
		jsRoot["imgH"] = 1080;
		strCfg[i]= jsRoot.dump();
		printf("\n!!!!!!  strCfg %d= %s\n",i,strCfg[i].c_str());
    }
    //创建打印前实例
    PrePrint *pPrePrint = new PrePrint();
    
    FrameManager *pFrameManager;
    ImageShow *pImageShow[3];
    USBVideo cameras1("/dev/video56", 1920, 1080, 0, [pFrameManager](const std::vector<uint8_t> data) { pFrameManager->Add_USB_Data(data,0); });
    USBVideo cameras2("/dev/video54", 1920, 1080, 1, [pFrameManager](const std::vector<uint8_t> data) { pFrameManager->Add_USB_Data(data,1); });
    USBVideo cameras3("/dev/video52", 1920, 1080, 2, [pFrameManager](const std::vector<uint8_t> data) { pFrameManager->Add_USB_Data(data,2); });
    
    //设置回调函数
    client.setMessageCallback([&pPrePrint, &pImageShow, &strCfg,&strCfg_pre,&hit_onprint,
                           VideoChange, &start_print,&print_algo_type,
                           &cameras1, &cameras2, &cameras3,
                           &pFrameManager](const std::string& msg)
    {
        try 
        {
            json j = json::parse(msg);
            std::string request_id = j.value("request_id", "");
            std::string task_status = j.value("task_status", "");
            std::cout << "request_id: " << request_id << std::endl;
            std::cout << "task_status: " << task_status << std::endl;
            int message_id = std::stoi(request_id);
            printf("\nmessage_id:%d  \n",message_id);
            switch(message_id)
            {
                case 1:
                {
                    printf("\nenter main 1111111111111 \n");
                    if(hit_onprint)
                    {
                        printf("\nhit_onprint case 3 is running\n");
                        break;
                    }
                    test_stop_case = false;
                    if (j.contains("board_type")) 
                    {
                        
                        std::string board_type = j["board_type"];
                        std::cout << "enter board board_type: " << board_type << std::endl;
                        pPrePrint->Check_PrePrint(strCfg_pre[0], VideoChange, 0, board_type);
                        
                    }                 
                    break;
                }
                case 2:
                {         
                    printf("\nenter main 2222222222 \n");  
                    if(hit_onprint)
                    {
                        printf("\nhit_onprint case 3 is running\n");
                        break;
                    }
                    test_stop_case = false;         
                    pPrePrint->Check_PrePrint(strCfg_pre[1], VideoChange, 1, "no board");
                    break;
                }
                case 3:
                {
                    printf("\nenter main 3333333333333 \n");
                    bool trigger_set = j.value("trigger_set", false); 
                    if (trigger_set == false)
                    {
                        if(hit_onprint)
                        {
                            printf("\nhit_onprint case 3 is running\n");
                            break;
                        }
                        test_stop_case = false;
                        hit_onprint = true;
                        if (j.contains("task_type") && j["task_type"].is_object()) 
                        {
                            auto& task_type = j["task_type"];
                            bool live_noodles_detect = task_type.value("live_noodles_detect", false);
                            bool nozzle_wrap_detect = task_type.value("nozzle_wrap_detect", false);
                            bool nozzle_noodles_detect = task_type.value("nozzle_noodles_detect", false);
                            memset(print_algo_type, 0, sizeof(print_algo_type));
                            if(true == live_noodles_detect)
                            {
                                print_algo_type[0] = 1;
                                printf("\nenter live_noodles_detect:%d \n",print_algo_type[0]);
                                pImageShow[0] = new ImageShow();
                            }
                            if(true == nozzle_wrap_detect)
                            {
                                print_algo_type[1] = 1;
                                printf("\nenter nozzle_wrap_detect:%d \n",print_algo_type[1]);
                                pImageShow[1] = new ImageShow();
                            }
                            if(true == nozzle_noodles_detect)
                            {
                                print_algo_type[2] = 1;
                                printf("\nenter nozzle_noodles_detect:%d \n",print_algo_type[2]);
                                pImageShow[2] = new ImageShow();
                            }
                        }
                        pFrameManager = new FrameManager();
                        start_print = true;
                    }
                    else
                    {
                        printf("\nenter else\n");
                        std::string print_status = j.value("print_status", "");
                        if (pFrameManager == nullptr) {
                            break;
                        }
                        if("pause" == print_status)
                        {
                            printf("\nenter pause\n");
                            hit_onprint = true;
                            puase_or_continue = 1;
                        }
                        if("continue" == print_status)
                        {
                            printf("\nenter continue\n");
                            hit_onprint = true;
                            puase_or_continue = 2;
                        }
                        else if("stop" == print_status)
                        {
                            goto cleanup;
                        }
                    }
                    break;
                }
                case 4:
                {
                cleanup:
                    puase_or_continue = 0;
                    test_stop_case = true;
                    start_print = false;
                    if(1 == VideoChange)
                    {
                        cameras1.stop();
                        cameras2.stop();
                        cameras3.stop();
                    }
                    pFrameManager->stopGetFrame();
                    for(int i = 0;i<3;i++)
                    {
                        printf("\nprint_algo_type[%d] :%d\n",i,print_algo_type[i]);
                        if ((1 == print_algo_type[i]) && (nullptr != pImageShow[i]))
                        //if (nullptr != pImageShow[i])
                        {
                        printf("\nenter delete pImageShow[%d] print_algo_type:%d\n",i,print_algo_type[i]);
                        delete pImageShow[i];
                        pImageShow[i] = nullptr;
                    }
                    }
                    if (nullptr != pFrameManager)
                    {
                        printf("\nenter delete pFrameManager\n");
                        pFrameManager->unInit();
                        delete pFrameManager;
                        pFrameManager = nullptr;
                    }
                    sleep(1);
                    hit_onprint = false;
                    printf("\nenter VideoChange:%d\n",VideoChange);
                    break;
                }
                default:
                {
                    std::cout<<"no message_id:"<<message_id<<std::endl;
                    break;
                }
            }     
        } catch (const json::parse_error& e) 
        {
            std::cerr << "json parse error " << e.what() << std::endl;
        }
    });
    
    //连接服务器
    if (!client.connect()) {
        std::cerr << "connect error!" << std::endl;
        return -1;
    }
    
    //在独立线程中运行事件循环
    std::thread event_loop_thread([&client]() {
        client.runEventLoop();
    });
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    if (!client.isConnected()) {
        std::cerr << "connnet outtime!" << std::endl;
    }else
    {
        std::cout << "connect succeed" << std::endl;
    }
    
    //std::cout << "connect succeed" << std::endl;
    
    // 发送消息
    // std::string message = R"({"command":"ping"})";
    // std::cout << "send message:" << message << std::endl;
    // if (!client.sendText(message)) {
    //     std::cerr << "send error !" << std::endl;
    // }
    while(1)
    {
        if(true == start_print)
        {
            /* 图像帧信息  */
            FrameReaderParam frameReaderParam = {0};
            frameReaderParam.videochange = VideoChange;
            snprintf(frameReaderParam.VideoPath, sizeof(frameReaderParam.VideoPath), "%s", pVideoPath);
            snprintf(frameReaderParam.VideoPath_1, sizeof(frameReaderParam.VideoPath), "%s", pVideoPath_1);
            snprintf(frameReaderParam.VideoPath_2, sizeof(frameReaderParam.VideoPath), "%s", pVideoPath_2);

            frameReaderParam.ImgType = ConvertImgType(ImgType);
            Ret = pFrameManager->init(frameReaderParam);
            if (0 != Ret)
            {
                printf("FrameManager Init Failed !!!\n");
                return -1;
            }
            // /* 获取源图像宽高 */
            unsigned int ImgW = 0;
            unsigned int ImgH = 0;
            pFrameManager->getSrcResolution(ImgW, ImgH);

            SubscribeParam SubParam[3]={0};
            SubParam[0].SubscribeId = 1;
            SubParam[1].SubscribeId = 2;
            SubParam[2].SubscribeId = 3;
            //SubParam[2].SubscribeId = 3;
            for(int i = 0; i < 3; i++)
            {
                if(0 == print_algo_type[i])
                {
                    continue;
                }
                if (pImageShow[i] == nullptr)
                {
                    printf("New ImageShow Fail !!!\n");
                    return -1;		
                }
                pImageShow[i]->setNeedType(ImgShow,ImgSave,AlgoType[i],i,strCfg[i]);
                /* 初始化显示 */
                if (1 == ImgShow || 1 == ImgSave)
                {
                    if(0 != pImageShow[i]->initImageShow())
                    {
                        printf("Init ImageShow Fail !!!\n");
                        return -1;		
                    }
                }
                /* 创建算法接口实例对象 */
                if (0 != pImageShow[i]->createAlgoInst())
                {
                    printf("pImageShow->createAlgoInst() Failed !!!\n");
                    return -1;
                }
                /* 启动算法 */
                if (0 != pImageShow[i]->startAlgo(strCfg[i]))
                {
                    printf("AlgoType startAlgo Failed !!!\n");
                    return -1;
                }
                SubParam[i].pfSubCallback = std::bind(&ImageShow::addFrame, pImageShow[i], std::placeholders::_1);
                if (0 != pFrameManager->subscribe(SubParam[i]))
                {
                    printf("pFrameManager->subscribe Failed !!!\n");
                    return -1;
                }
            }
            /* 从USB获取图像帧 */
            printf("\nusb start\n");
            if(1 == VideoChange)
            {
                cameras1.start();
                // sleep(1);
                cameras2.start();
                // sleep(2);
                cameras3.start();
            }
            if (0 != pFrameManager->startGetFrame(VideoChange))
            {
                printf("pFrameManager->startGetFrame Failed !!!\n");
                return -1;
            }	
            start_print = false;
        }
        else
        {
            sleep(1);
            continue;
        }
    }



	// while(!g_bExit)
    // {
	// 	std::this_thread::sleep_for(std::chrono::milliseconds(10));
	// }

	// /* 停止图像获取 */
    // if(true == start_print)
    // {
    //     if(1 == VideoChange)
    //     {
    //         cameras1.stop();
    //         cameras2.stop();
    //         cameras3.stop();
    //     }
    //     pFrameManager->stopGetFrame();
    // }
	// /* 取消所有订阅 */ 
	// if (0 != pFrameManager->unSubscribe(SubParam[0].SubscribeId) || 0 != pFrameManager->unSubscribe(SubParam[1].SubscribeId)) 
	// {
    //     printf("Failed to unSubscribe for SubId[%u] [%u]!!!\n", SubParam[0].SubscribeId,SubParam[1].SubscribeId);
	// 	return -1;
    // }
	
	// /* 删除显示回调实例 */
	// if (nullptr != pImageShow[0])
	// {
	// 	delete pImageShow[0];
	// 	pImageShow[0] = nullptr;
	// }
	// if (nullptr != pImageShow[1])
	// {
	// 	delete pImageShow[1];
	// 	pImageShow[1] = nullptr;
	// }
	
	// /* 删除图像管理实例 */
	// if (nullptr != pFrameManager)
	// {
	// 	pFrameManager->unInit();
	// 	delete pFrameManager;
	// 	pFrameManager = nullptr;
	// }
	// if (nullptr != pPrePrint)
	// {
	// 	delete pPrePrint;
	// 	pPrePrint = nullptr;
	// }
	std::cout << "close connnect ing" << std::endl;
    client.stop();
    if (event_loop_thread.joinable()) {
        event_loop_thread.join();
    }
	/* 算法结束 */
	LOGI("****************************************************************\n");
    LOGI("************************detect_test end***********************\n");
    LOGI("****************************************************************\n");
	
	return 0;
}
