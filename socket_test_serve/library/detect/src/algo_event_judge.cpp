/****************************************************************************
 *文 件 名 称 : algo_event_judge.cpp
 *功 能 描 述 : 算法公共接口实现
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>
#include <algorithm>
#include <iostream>
#include <chrono>

#include "algo_event_judge.h"


//---------------------------------------------------------------------------------
/* 炒面检测事件 */
void EventJudge::noodlesJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
	
}

/* 异物检测事件 */
void EventJudge::foreignMatterJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
	
}

/* 喷嘴裹头检测事件 */
void EventJudge::nozzleWrapJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
	
}

//--------------------------------------------------------------------------------
/* 析构 */
EventJudge::~EventJudge()
{
    m_uniptrNoodlesEvent.reset(nullptr);
    m_uniptrForeignMatterEvent.reset(nullptr);
    m_uniptrNozzleWrapEvent.reset(nullptr);
}

/* 初始化 */
int EventJudge::init(int AlgoType)
{
    int Ret = 0;
	switch(AlgoType)
    {
        case ALGO_TYPE_NOODLES:
        {
            /* 炒面检测事件 */
            m_uniptrNoodlesEvent.reset(new NoodlesEvent());
            break;
        }
        case ALGO_TYPE_FOREIGN_MATTER:
        {
            /* 收银事件 */
            m_uniptrForeignMatterEvent.reset(new ForeignMatterEvent());
            break;
        }
		case ALGO_TYPE_NOZZLE_WRAP:
		{
			/*喷嘴裹头事件*/
			m_uniptrNozzleWrapEvent.reset(new NozzleWrapEvent());
		}
        default:
        {
			Ret = -1;
			break;
        }
    }
	
    m_AlgoType = AlgoType;
    m_InitFlag = true;
	printf("EventJudge init success!\n");
	
    return Ret;
}

/* 事件判断处理 */
int EventJudge::eventJudgeProcess(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
    switch(AlgoCfg.AlgoType)
    {
        case ALGO_TYPE_NOODLES:
        {
            /* 炒面检测事件 */
            noodlesJudge(AlgoCfg, vecObjInfoIn);
            break;
        }
        case ALGO_TYPE_FOREIGN_MATTER:
        {
            /* 异物检测事件 */
            foreignMatterJudge(AlgoCfg, vecObjInfoIn);
            break;
        }
		
		case ALGO_TYPE_NOZZLE_WRAP:
		{
			/*喷嘴裹头事件*/
			nozzleWrapJudge(AlgoCfg, vecObjInfoIn);
			break;
		}

        default:
        {
            printf("EventType Not Match!!!\n");
			return -1;
        }
    }

    return 0;
}
