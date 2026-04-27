#ifndef __UTIL_FRAME_H__
#define __UTIL_FRAME_H__

#include <stdint.h>
#include <memory>
#include <string>
#include <string.h>
#include <mutex>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <queue>
#include "opencv2/opencv.hpp"
#include "algo_common.h"
#include "util_tools.h"


#define FRAME_END_EXIT    (10000)     /* 帧结束退出 */

//----------------------------------------------------------------

/* 回调数据 */
typedef struct
{
    uint32_t SubscribeId;                      /* 订阅ID */
    uint8_t VideoId;                           /* 图像输入ID*/
    bool bFrameEnd;                            /* 结束标志 */
    std::shared_ptr<FrameImg> sptrFrame;       /* 图像帧数据 */
}SubscribeData;


/* 数据订阅参数 */
typedef struct
{
    uint32_t SubscribeId;              /* 订阅ID */
    std::vector<int> targetVideoIds;   /*订阅者关心的视频源Id*/
    std::function<void(const SubscribeData &SubData)> pfSubCallback;   /* 回调 */
}SubscribeParam;


/* 帧初始化参数 */
typedef struct
{
    int32_t VideoSrc;          //in: 0 - 拉流或视频文件；
    char VideoPath[256];       //in: 源视频路径
    char VideoPath_1[256];       //in: 源视频路径2
    char VideoPath_2[256];       //in: 源视频路径3
    ImageType ImgType;         //in: 输出图像格式
    int AlgoName;              //in: 算法名称
    int videochange;           //in:图像源

    uint32_t SrcImgWidth;      //out: 源图像宽
    uint32_t SrcImgHeight;     //out: 源图像高
	uint32_t Fps;              //out: 源图像帧率
    uint32_t SrcFrameCnt;      //out: 源图像总帧数
}FrameReaderParam;


/* 根据读入的图像信息, 生成算法支持的图像格式 */
typedef struct
{
    ImageType ImgType;       //输出图像格式
    uint32_t ImgW;           //输出图像宽
    uint32_t ImgH;           //输出图像高
}FrameReaderIn;

/* 图像帧数据获取接口 */
class FrameReader
{
public:
    FrameReader() = default;
	virtual ~FrameReader() = default;
	
	virtual int32_t getFrame(const FrameReaderIn &ParamReaderIn, FrameImg *pFrameImg, int& Frame_choose, int& is_continue) = 0;	
    virtual int32_t getFrame_usb(const FrameReaderIn &ParamReaderIn, std::vector<std::shared_ptr<FrameImg>>& frameVector) = 0;
};

/* 图像帧数据管理接口 */
class FrameManager
{
public:
    FrameManager() = default;
	~FrameManager();
	
    int32_t init(FrameReaderParam &Param);
    int32_t unInit();
	
	/* 获取图像帧 */
	int32_t startGetFrame(int video_set);
	
	/* 停止图像帧获取	*/
	int32_t stopGetFrame();
	
	int32_t subscribe(SubscribeParam &SubParam);
    int32_t unSubscribe(unsigned int SubId);	
	
	/* 解除图像帧引用 */
	int32_t ReleaseRef(FrameImg *pFrame);
	
	/* 获取源图像宽高 */
	uint32_t getSrcResolution(uint32_t &SrcW, uint32_t &SrcH);
	
	/* 获取图像类型 */
	int getImgType();
	/* 从USB获取图像 */
	void Add_USB_Data(const std::vector<uint8_t>& frame,int id);
	
private:
    /* 获取图像帧数据处理线程 */
    void getFrameThread(int arg_video);
    void usbgetFrameThread(int arg_video);
			
private:
    bool m_InitFlag{false};          /* 初始化标志 */
	uint32_t m_SubscribeId{0};       /* 订阅ID */
    uint32_t m_SubscribeCount{0};    /* 订阅计数 */
    std::mutex m_stdMutex;           /* 订阅操作锁 */
    std::map<uint32_t, SubscribeParam> m_mapSubParam;  /* 订阅信息 */

	
    uint32_t m_ChannelId{0};         /* 通道ID */
    int32_t m_VideoSrc{0};           /* 视频源 */
    uint32_t m_SrcW{0};              /* 源图像宽 */
    uint32_t m_SrcH{0};              /* 源图像高 */
    uint32_t m_Fps{0};               /* 视频帧率 */
	uint32_t m_FrameCount {0};       /* 视频总帧数 */
    ImageType m_ImgType;             /* 根据读入的图像格式，转换成算法需要的格式 */ 	
	
	std::unique_ptr<FrameReader> m_uniptrFrameReader{nullptr};    /* 图像帧数据获取接口 */	
	
	bool m_ExitThread{false};        /* 线程退出标志 */
	std::thread *m_pthreadGetFrame{nullptr};        /* 获取图像帧数据处理线程 */
};

/* 基于OpenCV拉流或读取视频文件解码获取图像 */
class FrameReader_OpenCV : public FrameReader
{
public:
    FrameReader_OpenCV() = default;
	~FrameReader_OpenCV();
	
    int32_t init(FrameReaderParam &Param);
    int32_t unInit();
	
	int32_t getFrame(const FrameReaderIn &ParamReaderIn, FrameImg *pFrameImg, int& Frame_choose, int& is_continue) override;  
    int32_t getFrame_usb(const FrameReaderIn &ParamReaderIn, std::vector<std::shared_ptr<FrameImg>>& frameVector) override;

private:
    bool m_InitFlag{false};
	cv::VideoCapture m_Cap;
    cv::VideoCapture m_Cap_1;
    cv::VideoCapture m_Cap_2;
    //std::string m_VideoSrcPath;  /* 视频文件路径*/
	int32_t m_VideoSrc{0};       /* 视频来源 */
	std::atomic<uint64_t> m_FrameId{0};       /* 帧Id */
    uint32_t m_SrcImgW{0};       /* 源图像宽 */
    uint32_t m_SrcImgH{0};       /* 源图像高 */
	uint32_t m_FrameCount {0};   /* 视频总帧数 */
	uint32_t m_Fps{0};           /* 输出帧率 */ 
};


/* 创建图像帧数据接口 */
int32_t CreateFrameReader(FrameReaderParam &Param, std::unique_ptr<FrameReader> &frameReader);

/* 创建空闲图像缓存 */
int CreateImage(const FrameReaderIn &ParamReaderIn ,WrapImage *pWrapImg);

/* 释放图像缓存资源 */
int ReleaseImage(WrapImage *pWrapImg);

/* 图像类型映射转换 */
ImageType ConvertImgType(int ImgType);

#endif //#ifndef __UTIL_FRAME_H__
