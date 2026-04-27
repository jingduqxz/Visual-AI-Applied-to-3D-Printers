/****************************************************************************
 *文 件 名 称 : algo_event_judge.h
 *功 能 描 述 : 算法事件判断接口
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_EVENT_JUDGE_H__
#define __ALGO_EVENT_JUDGE_H__

#include <memory>
#include <string>
#include <vector>
#include <chrono>

#include "algo_define.h"
#include "algo_common.h"
#include "algo_platform.h"


// 3个level检测框面积
typedef enum
{
	AREA_RECTBOX_SMALL = 1,
	AREA_RECTBOX_MIDDLE = 2,
	AREA_RECTBOX_LARGE = 3
	
}RectBoxSize;

// 4个level检测框数量
typedef enum
{
	NUM_RECTBOX_A = 1,
	NUM_RECTBOX_B = 2,
	NUM_RECTBOX_C = 3,
	NUM_RECTBOX_D = 4
	
}NumRectBox;

/* 打印板类型事件参数 */
typedef struct BoardTypeEventTag
{
	//打印板类型帧计数器
	int BoardTypeFrameCnt;
	
	//帧计数器
	int TotalFrameCnt;
	
	BoardTypeEventTag()
	{
		BoardTypeFrameCnt = 0;
		TotalFrameCnt = 0;
	}

}BoardTypeEvent;

/* 异物检测事件参数 */
typedef struct ForeignMatterEventTag
{
	// 是否第一次检测
	bool isFirstTimeDetect;	
	
	ForeignMatterEventTag()
	{
		isFirstTimeDetect = true;
	}	
	
}ForeignMatterEvent;

/* 实况炒面事件参数 */
typedef struct LiveNoodlesEventTag
{
    // 检出炒面帧计数器
	int NoodlesFrameCnt;
	
	// 中度炒面帧计数器
	int MiddleNoodlesFrameCnt;
	
	// 重度炒面帧计数器
	int HeavyNoodlesFrameCnt;
	
	// 一个周期内首次检出炒面至当前帧计数器
	int TotalFrameCnt;

    LiveNoodlesEventTag()
    {
        NoodlesFrameCnt = 0;
		MiddleNoodlesFrameCnt = 0;
		HeavyNoodlesFrameCnt = 0;
		TotalFrameCnt = 0;
    }
	
}LiveNoodlesEvent;

/* 喷嘴炒面事件参数 */
typedef struct NozzleNoodlesEventTag
{
	// 左喷嘴炒面帧计数器
	int LeftNozzle_NoodlesFrameCnt;	
	// 右喷嘴炒面帧计数器
	int RightNozzle_NoodlesFrameCnt;
	
	// 左喷嘴中度炒面帧计数器
	int LeftNozzle_MiddleNoodlesFrameCnt;	
	// 左喷嘴重度炒面帧计数器
	int LeftNozzle_HeavyNoodlesFrameCnt;
	
	// 右喷嘴中度炒面帧计数器
	int RightNozzle_MiddleNoodlesFrameCnt;
	// 右喷嘴重度炒面帧计数器
	int RightNozzle_HeavyNoodlesFrameCnt;
	
	// 左喷嘴帧计数器
	int LeftNozzle_TotalFrameCnt;
	// 右喷嘴帧计数器
	int RightNozzle_TotalFrameCnt;
	
	NozzleNoodlesEventTag()
	{
		LeftNozzle_NoodlesFrameCnt = 0;
		RightNozzle_NoodlesFrameCnt = 0;
		
		LeftNozzle_MiddleNoodlesFrameCnt = 0;
		LeftNozzle_HeavyNoodlesFrameCnt = 0;
		
		RightNozzle_MiddleNoodlesFrameCnt = 0;
		RightNozzle_HeavyNoodlesFrameCnt = 0;
		
		LeftNozzle_TotalFrameCnt = 0;
		RightNozzle_TotalFrameCnt = 0;
	}
}NozzleNoodlesEvent;


/* 喷嘴裹头检测事件参数 */
typedef struct NozzleWrapEventTag
{
	// 左喷嘴裹头帧计数器
	int LeftNozzle_WrapFrameCnt;	
	// 右喷嘴裹头帧计数器
	int RightNozzle_WrapFrameCnt;
	
	// 左喷嘴中度裹头帧计数器
	int LeftNozzle_MiddleWrapFrameCnt;	
	// 左喷嘴重度裹头帧计数器
	int LeftNozzle_HeavyWrapFrameCnt;
	
	// 右喷嘴中度裹头帧计数器
	int RightNozzle_MiddleWrapFrameCnt;
	// 右喷嘴重度裹头帧计数器
	int RightNozzle_HeavyWrapFrameCnt;
	
	// 左喷嘴帧计数器
	int LeftNozzle_TotalFrameCnt;
	// 右喷嘴帧计数器
	int RightNozzle_TotalFrameCnt;
	
	NozzleWrapEventTag()
	{
		LeftNozzle_WrapFrameCnt = 0;
		RightNozzle_WrapFrameCnt = 0;
		
		LeftNozzle_MiddleWrapFrameCnt = 0;
		LeftNozzle_HeavyWrapFrameCnt = 0;
		
		RightNozzle_MiddleWrapFrameCnt = 0;
		RightNozzle_HeavyWrapFrameCnt = 0;
		
		LeftNozzle_TotalFrameCnt = 0;
		RightNozzle_TotalFrameCnt = 0;
	}	
}NozzleWrapEvent;


/* 事件判断接口 */
class EventJudge
{
public:
    EventJudge() = default;
    ~EventJudge();
	
	/* 初始化 */
    int init(int AlgoType);

    /* 事件判断处理 */
    int eventJudgeProcess(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);

private: 
	
	/* 打印板类型检测事件 */
	void boardTypeJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);
	
    /* 异物检测事件 */
    void foreignMatterJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);	
	
	/* 实况炒面检测事件 */
    void liveNoodlesJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);	
	
    /* 喷嘴裹头检测事件 */
    void nozzleWrapJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);	
	
	/* 喷嘴炒面检测事件 */
    void nozzleNoodlesJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);


private:
    bool m_InitFlag{false};
    int m_AlgoType{0};
	
    std::unique_ptr<BoardTypeEvent> m_uniptrBoardTypeEvent{nullptr};           /* 打印板类型事件*/
	std::unique_ptr<ForeignMatterEvent> m_uniptrForeignMatterEvent{nullptr};   /* 异物事件 */
	std::unique_ptr<LiveNoodlesEvent> m_uniptrLiveNoodlesEvent{nullptr};       /* 实况炒面事件 */
    std::unique_ptr<NozzleWrapEvent> m_uniptrNozzleWrapEvent{nullptr};	       /* 喷嘴裹头事件 */
	std::unique_ptr<NozzleNoodlesEvent> m_uniptrNozzleNoodlesEvent{nullptr};   /* 喷嘴炒面事件 */
};


#endif  /* #ifndef __ALGO_EVENT_JUDGE_H__ */

