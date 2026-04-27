#ifndef __UTIL_IMAGE_SHOW_H__
#define __UTIL_IMAGE_SHOW_H__

#include <stdint.h>
#include <memory>
#include <vector>
#include <string>
#include <thread>
#include <mutex>
#include <deque>
#include <condition_variable> 

#include "algo_interface.h"
#include "util_frame.h"
#include "json.hpp"


using json = nlohmann::json;

//------------------------------------------------------------------------------
extern bool g_bExit;

typedef struct
{
    unsigned long long FrameId;
    bool bFrameExit;
    std::vector<DetectInfo> vecDetectInfo;

	// 绑定帧数据
	std::shared_ptr<FrameImg> sptrFrame;
}OnDetectInfo;


class ImageShow : public AlgoDataCallback
{
public:
	ImageShow()=default;
	~ImageShow();

	/* 目标检测信息回调 */
    inline int onDetect(unsigned long long FrameId, std::vector<DetectInfo> &vecDetectInfo, std::shared_ptr<FrameImg> sptrFrame) override
	{
        /* 需要保存或推流展示，则记录目标检测信息 */
        if (m_ImgShow || m_ImgSave)
        {
			//std::lock_guard<std::mutex> lock(m_ObjInfoMutex);
			std::lock_guard<std::mutex> lock(m_queueMutex);
			
			// 队列最大长度：3帧
    		if (m_resultQueue.size() > 3)
    		{
        		LOGI("onDetect: Queue full, drop oldest frame %llu\n", m_resultQueue.front().FrameId);
        		m_resultQueue.pop();
    		}

            /* 绑定检测结果和帧数据 */
			OnDetectInfo result;
			result.FrameId = FrameId;
            result.vecDetectInfo = vecDetectInfo;  
            result.sptrFrame = std::move(sptrFrame);  
            result.bFrameExit = false;
			m_resultQueue.push(std::move(result));
			// 通知显示线程有新数据
			m_queueCondVar.notify_one();
        }

        return 0;
    }			
    /* 事件判断回调 */
    int onEvent(const std::string &strEventType, const std::string &strEventData) override;

public:

    int setNeedType(bool ImgShow,bool ImgSave,int AlgoType,int ChannelId,const std::string &strCfg);
	int initImageShow();
	int stopImageshow();
	
	/* 创建算法接口实例对象*/
	int createAlgoInst();
	
	/* 添加图像帧 */
	void addFrame(const SubscribeData &SubData);
	
	/* 启动算法 */
	int startAlgo(const std::string &strCfg); 
	int m_AlgoType{0};     					/* 算法类型 */
	
private:
	/* 事件结果OSD显示 */
	void putEventResultOSD(cv::Mat &Frame_BGR, const std::string text_osd);
	
	/* 推送算法结果 */
    void pushAlgoResult(const std::vector<ObjInfo> &vecObjInfo);
	
	/* 图像显示线程 */
	void imageShowThread(); 
	
	/* 转换为BGR格式 */
	cv::Mat convertToBGR(FrameImg *pFrame);

private:
	
	int m_ChannelId{0};
	
	std::mutex m_ObjInfoMutex;
	OnDetectInfo m_OnDetectInfo{0};         /* 检测结果回调结构体 */

	std::mutex m_queueMutex;
	std::condition_variable m_queueCondVar;
	std::queue<OnDetectInfo> m_resultQueue; /* 结果队列 */
	
	
	std::string m_strCfg;
	unsigned int m_ImgW{0};         		/* 输出图像宽 */
    unsigned int m_ImgH{0};         		/* 输出图像高 */
    bool m_ImgShow{false};     			    /* 显示标志 */
    bool m_ImgSave{false};     				/* 保存标志 */
	unsigned int m_ResizeScale{1};          /* 显示缩放比例 */
	std::string m_VideoSavePath;    		/* 视频保存路径 */
	cv::VideoWriter m_VideoWriter;  		/* 写视频 */
	int m_Fps{10};                  		/* 视频帧率 */
	
	std::thread *m_pthreadImgShow{nullptr};
	std::unique_ptr<AlgoInterface> m_uniptrAlgoInstance{nullptr}; /* 回调算法结果显示 */  
	
	bool m_PutBoardTypeOSD{false};            /* 打印板类型检测OSD */
	bool m_PutForeignMatterOSD{false};     /* 异物检测OSD */
	bool m_PutLiveNoodlesOSD{false};       /* 实况炒面检测OSD */
	bool m_PutNozzleWrapOSD{false};        /* 喷嘴裹头检测OSD */
	bool m_PutNozzleNoodlesOSD{false};     /* 喷嘴炒面检测OSD */

	ForeignMatterEvent_Result m_ForeignMatterEventResult{0}; /* 异物检测事件结果 */
	NoodlesEvent_Result m_LiveNoodlesEventResult{0}; /* 实况炒面事件结果 */
	WrapEvent_Result m_NozzleWrapEventResult{0};     /* 喷嘴裹头事件结果 */

	bool wrong_send_switch{false};
	std::string wrong_send;
};


#endif
