/****************************************************************************
 *文 件 名 称 : algo_interface.h
 *功 能 描 述 : 算法接口头文件
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_INTERFACE_H__
#define __ALGO_INTERFACE_H__

#include <memory>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <deque>
#include <condition_variable>
#include <functional>
#include <atomic>

#include "algo_platform.h"
#include "algo_event_judge.h"



//---------------------------------------------------------------------------
/* 算法结果回调 */
class AlgoDataCallback
{
public:
    AlgoDataCallback() = default;
	virtual ~AlgoDataCallback() = default;

    /* 目标检测信息回调 */
    virtual int onDetect(unsigned long long FrameId, std::vector<DetectInfo> &vecObjInfo, 
						 std::shared_ptr<FrameImg> sptrFrame) = 0;

    /* 事件判断回调 */
    virtual int onEvent(const std::string &EventType, const std::string &EventData) = 0;
};

/* 算法接口 */
class AlgoInterface
{
public:
    AlgoInterface() = default;
	virtual ~AlgoInterface() = default;
	
    /* 启动算法 */ 
    virtual int startAlgo(const std::string &strCfg)  = 0;

    virtual int startAlgoSingle(const std::string &strCfg,FrameImg * pFrame,std::string boardtype) = 0;

    /* 停止算法 */
    virtual int stopAlgo() = 0;
	
	/* 输入图像数据 */ 
	virtual int feedFrame(std::shared_ptr<FrameImg> sptrFrame) = 0;
	
	/* 设置算法结果回调 */
    virtual int setAlgoDataCallback(AlgoDataCallback *callback) = 0;

    using ObjInfoCallback = std::function<void(const std::vector<ObjInfo>&)>;
    
    virtual void SetResultCallback(ObjInfoCallback callback) = 0;
};

/* 算法框架 */
class AlgoFramework : public AlgoInterface
{
public:
    AlgoFramework() = default;
	~AlgoFramework();

    /* 启动算法 */
	int startAlgo(const std::string &strCfg)  override;

    int startAlgoSingle(const std::string &strCfg,FrameImg * pFrame,std::string boardtype) override;

    /* 停止算法 */
    int stopAlgo() override;
	
	/* 输入图像数据 */ 
	int feedFrame(std::shared_ptr<FrameImg> sptrFrame) override;
	
	/* 设置算法结果回调 */
    int setAlgoDataCallback(AlgoDataCallback *callback) override;

    void SetResultCallback(ObjInfoCallback callback) override
    {
        m_resultCallback = callback;
    }

private:	
	/* 算法处理线程 */
	void algoProcThread();
	
private:
    std::condition_variable m_cv;          
    std::deque<std::shared_ptr<FrameImg>> m_frameQueue; /* 帧队列 */
    const size_t MAX_QUEUE_SIZE = 2;  					/* 帧队列最大长度 */


	bool m_InitFlag{false};
	std::atomic<bool> m_ExitThread{false};
	std::shared_ptr<FrameImg> m_sptrFrame{nullptr};
	
	std::mutex m_stdMutex;   
	std::thread *m_pthreadAlgoProc{nullptr};
	AlgoDataCallback *m_algoDataCallback{nullptr}; /* 算法结果回调接口 */	

    unsigned int m_AlgoProcType{0};                /* 算法处理类型 */
    int test_AlgoProcType;
    ModelInitParam m_ModelInitParam{0};            /* 模型初始化参数 */
	ALGO_CNF_INFO_ST m_AlgoCfg{0};                 /* 算法参数配置 */

    std::unique_ptr<AlgoModelBase> m_uniptrDetectModel{nullptr};     /* 检测模型入口 */
    std::unique_ptr<AlgoModelBase> m_uniptrClassifyModel{nullptr};   /* 分类模型接口 */
    EventJudge *m_pEventJudge{nullptr};  /* 事件判断 */
    ObjInfoCallback m_resultCallback;
};

/* 创建算法接口实例对象 */
int CreateAlgoInterfaceInstance(std::unique_ptr<AlgoInterface> &algoInterface);

/* 获取算法版本信息 */
int GetAlgoVersion(std::string &strVersion);

#endif  /* #ifndef __ALGO_INTERFACE_H__ */
