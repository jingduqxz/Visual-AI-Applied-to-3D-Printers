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


/* 炒面事件参数 */
typedef struct NoodlesEventTag
{
    int NoodlesFrameCnt;

    NoodlesEventTag()
    {
        NoodlesFrameCnt = 0;
    }
	
}NoodlesEvent;

/* 异物检测事件参数 */
typedef struct ForeignMatterEventTag
{
	int ForeignMatterFrameCnt;
	
	ForeignMatterEventTag()
	{
		ForeignMatterFrameCnt = 0;
	}	
	
}ForeignMatterEvent;

/* 喷嘴裹头检测事件参数 */
typedef struct NozzleWrapEventTag
{
	int NozzleWrapFrameCnt;
	
	NozzleWrapEventTag()
	{
		NozzleWrapFrameCnt = 0;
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
    /* 炒面检测事件 */
    void noodlesJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);

    /* 异物检测事件 */
    void foreignMatterJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);

    /* 喷嘴裹头检测事件 */
    void nozzleWrapJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn);

private:
    bool m_InitFlag{false};
    int m_AlgoType{0};
	
    std::unique_ptr<NoodlesEvent> m_uniptrNoodlesEvent{nullptr};             /* 炒面检测 */
    std::unique_ptr<ForeignMatterEvent> m_uniptrForeignMatterEvent{nullptr}; /* 异物检测 */
	std::unique_ptr<NozzleWrapEvent> m_uniptrNozzleWrapEvent{nullptr};	     /* 喷嘴裹头 */
};


#endif  /* #ifndef __ALGO_EVENT_JUDGE_H__ */
