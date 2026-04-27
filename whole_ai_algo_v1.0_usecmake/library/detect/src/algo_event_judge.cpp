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

/* 打印板类型检测事件 */
void EventJudge::boardTypeJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
	if (vecObjInfoIn.size() <= 0)
	{		
		// 触发事件：未检测到打印板
		LOGI("no board detect\n");
		
		return;
	}
	
	int	matchId = -1;
	float maxProb = 0;
	for (unsigned int idx = 0; idx < vecObjInfoIn.size(); idx++)
	{		
		// 获取置最大信度（理论上应该只有一个检测框），实际有可能误检导致多个检测框
		if (maxProb < vecObjInfoIn[idx].Prop)
		{
			maxProb = vecObjInfoIn[idx].Prop;
			matchId = idx;
		}		
	}	
	
	//snprintf(AlgoCfg.BoardType, sizeof(AlgoCfg.BoardType), "board_A");
	if (0 == strcmp(AlgoCfg.BoardType, vecObjInfoIn[matchId].LabelName))
	{
		LOGI("board type: match\n");
		
		//当前帧检测框标签修改为 match
		snprintf(vecObjInfoIn[matchId].LabelName, sizeof(vecObjInfoIn[matchId].LabelName), "match");
	}
	else
	{
		LOGI("board type: mismatch\n");
		
		//当前帧检测框标签修改为 mismatch
		snprintf(vecObjInfoIn[matchId].LabelName, sizeof(vecObjInfoIn[matchId].LabelName), "mismatch");
	}	
}

/* 异物检测事件 */
void EventJudge::foreignMatterJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
	int widthRectBox = 0, heightRectBox = 0;

	// 当前帧检测框最大置信度
	float maxProb = 0;
	int matchId = -1;

	if (vecObjInfoIn.size() <= 0)
	{
		// 触发事件：无异物
		LOGI("######: normal\n");

		if (true == m_uniptrForeignMatterEvent->isFirstTimeDetect)
		{
			m_uniptrForeignMatterEvent->isFirstTimeDetect = false;
		}
		else
		{
			m_uniptrForeignMatterEvent->isFirstTimeDetect = true;
		}

		return;
	}

	for (unsigned int idx = 0; idx < vecObjInfoIn.size(); idx++)
	{
		if (maxProb <= vecObjInfoIn[idx].Prop)
		{
			maxProb = vecObjInfoIn[idx].Prop;
			matchId = idx;
		}
	}

	//可能有异物检出
	if (maxProb >= 0.3 && maxProb < 0.5)
	{
		// 触发事件：可能有异物
		LOGI("######: Possible_ForeignMatter\n");

		for (unsigned int idx1 = 0; idx1 < vecObjInfoIn.size(); idx1++)
		{
			//当前帧检测框标签修改为 Possible_ForeignMatter
			snprintf(vecObjInfoIn[idx1].LabelName, sizeof(vecObjInfoIn[idx1].LabelName), "Possible_ForeignMatter");
		}

		if (true == m_uniptrForeignMatterEvent->isFirstTimeDetect)
		{
			m_uniptrForeignMatterEvent->isFirstTimeDetect = false;
		}
		else
		{
			m_uniptrForeignMatterEvent->isFirstTimeDetect = true;
		}
	}
	else if (maxProb >= 0.5 && matchId >= 0)
	{
		// 异物为非螺丝
		if (0 != strcmp(vecObjInfoIn[matchId].LabelName, "screw"))
		{
			widthRectBox = vecObjInfoIn[matchId].tRectBox.Right_BottomX - vecObjInfoIn[matchId].tRectBox.Left_TopX;
			heightRectBox = vecObjInfoIn[matchId].tRectBox.Right_BottomY - vecObjInfoIn[matchId].tRectBox.Left_TopY;

			//最多检测两次, 当且仅当第一次检测到异物时，不进行第二次检测
			if (true == m_uniptrForeignMatterEvent->isFirstTimeDetect)
			{
				//第一次检测：热床抬升前
				if (widthRectBox >= 30 && heightRectBox >= 30)
				{
					//触发事件：有异物
					LOGI("######: ForeignMatter\n");

					for (unsigned int idx2 = 0; idx2 < vecObjInfoIn.size(); idx2++)
					{
						//当前帧检测框标签修改为 ForeignMatter
						snprintf(vecObjInfoIn[idx2].LabelName, sizeof(vecObjInfoIn[idx2].LabelName), "ForeignMatter");
					}

					//检测到有异物后，复位标志
					m_uniptrForeignMatterEvent->isFirstTimeDetect = true;
				}
				else
				{
					// 触发事件：无异物
					LOGI("######: normal\n");

					std::vector<ObjInfo>().swap(vecObjInfoIn);
					m_uniptrForeignMatterEvent->isFirstTimeDetect = false;
				}
			}
			else
			{
				//第二次检测：热床抬升后（如果热床抬升前没检测到异物 或 可能有异物）
				if (widthRectBox >= 25 && heightRectBox >= 25)
				{
					//触发事件：有异物
					LOGI("######: ForeignMatter");

					for (unsigned int idx3 = 0; idx3 < vecObjInfoIn.size(); idx3++)
					{
						//当前帧检测框标签修改为 ForeignMatter
						snprintf(vecObjInfoIn[idx3].LabelName, sizeof(vecObjInfoIn[idx3].LabelName), "ForeignMatter");
					}
				}
				else
				{
					// 触发事件：无异物
					LOGI("######: normal\n");
					std::vector<ObjInfo>().swap(vecObjInfoIn);
				}

				//第二次检测后，无论是否有异物皆复位标志
				m_uniptrForeignMatterEvent->isFirstTimeDetect = true;
			}
		}
		else
		{
			//触发事件：有异物（螺丝）
			LOGI("######: ForeignMatter\n");

			for (unsigned int idx4 = 0; idx4 < vecObjInfoIn.size(); idx4++)
			{
				//当前帧检测框标签修改为 ForeignMatter
				snprintf(vecObjInfoIn[idx4].LabelName, sizeof(vecObjInfoIn[idx4].LabelName), "ForeignMatter");
			}

			//复位标志
			m_uniptrForeignMatterEvent->isFirstTimeDetect = true;
		}
	}
}

/* 实况炒面检测事件 */
void EventJudge::liveNoodlesJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
	int maxSizeRectBox = 0, widthRectBox = 0, heightRectBox = 0, matchId = -1; 
	
	//当前帧炒面检测框数量
	int numberRectBox = 0;
	
	//当前帧检出炒面标志
	int hasLiveNoodlesFlag = 0;
	
	//当前帧检测框面积约束
	int area_condition = -1;
	
	//当前帧检测框数量约束	
	int number_condition = -1;
	
	//检出炒面的每一帧：面积连续满足标志
	bool areaFlag_middleNoodles = false;
	bool areaFlag_heavyNoodles = false;	
	
	//检出炒面的每一帧：数量连续满足标志
	bool numberFlag_middleNoodles = false;
	bool numberFlag_heavyNoodles = false;	

	 
	for (unsigned int idx = 0; idx < vecObjInfoIn.size(); idx++)
	{
		if (0 != strcmp(vecObjInfoIn[idx].LabelName, "fried_noodles"))
        {
            continue;
        }
		else
		{
			numberRectBox++;
		}
		
		if (0 == hasLiveNoodlesFlag)
		{
			m_uniptrLiveNoodlesEvent->NoodlesFrameCnt++;
			hasLiveNoodlesFlag = 1;
		}
#if 0		
		if(m_uniptrLiveNoodlesEvent->NoodlesFrameCnt < 5)
		{
            /* 用于画框展示标签变化 */
			snprintf(vecObjInfoIn[idx].LabelName, sizeof(vecObjInfoIn[idx].LabelName), "noodles_draw");
		}
#endif
		
		// 获取面积最大的炒面检测框
		widthRectBox = vecObjInfoIn[idx].tRectBox.Right_BottomX - vecObjInfoIn[idx].tRectBox.Left_TopX;
		heightRectBox = vecObjInfoIn[idx].tRectBox.Right_BottomY - vecObjInfoIn[idx].tRectBox.Left_TopY;
		if (maxSizeRectBox <= widthRectBox * heightRectBox)
		{
			//记录最大检测框面积与对应的Id
			maxSizeRectBox = widthRectBox * heightRectBox;
			matchId = idx;
		}		
	}
	
	// 当前帧检出炒面
	if (1 == hasLiveNoodlesFlag && matchId >= 0)
	{
		//检出炒面的每一帧皆需满足宽高与数量约束
		widthRectBox = vecObjInfoIn[matchId].tRectBox.Right_BottomX - vecObjInfoIn[matchId].tRectBox.Left_TopX;
		heightRectBox = vecObjInfoIn[matchId].tRectBox.Right_BottomY - vecObjInfoIn[matchId].tRectBox.Left_TopY;
		
		// 宽高条件1：50 <= widthRectBox < 100, 且50 <= heightRectBox < 100 或 50 <= heightRectBox < 100, 且50 <= widthRectBox < 100;
		if ((50 <= widthRectBox && widthRectBox < 100 && 50 <= heightRectBox && heightRectBox < 100)
			|| (50 <= heightRectBox && heightRectBox < 100 && 50 <= widthRectBox && widthRectBox < 100))
		{
			area_condition = AREA_RECTBOX_SMALL;			
			if (1 <= numberRectBox && numberRectBox < 3)
			{
				number_condition = NUM_RECTBOX_A; 
			}
			else if(numberRectBox >= 3)
			{
				//检测框面积小，但数量多
				number_condition = NUM_RECTBOX_B;
			}
		}
		
		// 宽高条件2：widthRectBox >= 50, 且100 <= heightRectBox < 200; 或 heightRectBox >= 50, 100 <= widthRectBox < 200
		else if ((widthRectBox >= 50 && 100 <= heightRectBox && heightRectBox < 200)
				  || (50 <= heightRectBox && 100 <= widthRectBox && widthRectBox < 200))
		{
			area_condition = AREA_RECTBOX_MIDDLE;
			if (numberRectBox >= 2)
			{
				//检测框数量和面积皆适中
				number_condition = NUM_RECTBOX_C;
			}
		}
		
		//宽高条件3：widthRectBox >= 50, 且heightRectBox >= 200; 或 heightRectBox >= 50, widthRectBox >= 200
		else if ((widthRectBox >= 50 && heightRectBox >= 200)
				  || (heightRectBox >= 50 && widthRectBox >= 200))
		{
			area_condition = AREA_RECTBOX_LARGE;  
			if (numberRectBox >= 1)
			{
				//检测框数量少，但面积大
				number_condition = NUM_RECTBOX_D;
			}
		}
	}


	if (area_condition == AREA_RECTBOX_SMALL)
	{
		//面积相同的情况下，通过数量判断是中度还是重度炒面
		if (number_condition == NUM_RECTBOX_A)
		{
			areaFlag_middleNoodles = true;
		}
		else if (number_condition == NUM_RECTBOX_B)
		{
			areaFlag_heavyNoodles = true;
		}
	}
	else if(area_condition == AREA_RECTBOX_MIDDLE || area_condition == AREA_RECTBOX_LARGE)
	{
		//当前帧检出的炒面面积符合重度炒面标准
		areaFlag_heavyNoodles = true;
	}
	
	
	if (number_condition == NUM_RECTBOX_A)
	{
		//当前帧检出的炒面数量符合中度炒面标准
		numberFlag_middleNoodles = true;
	}
	else if (number_condition == NUM_RECTBOX_B || number_condition == NUM_RECTBOX_C || number_condition == NUM_RECTBOX_D)
	{
		//当前帧检出的炒面数量符合重度炒面标准
		numberFlag_heavyNoodles = true;
	}
			
	if (m_uniptrLiveNoodlesEvent->NoodlesFrameCnt >= 1)
	{
		// 第一次检出实况炒面至当前帧之间的累计帧数
		m_uniptrLiveNoodlesEvent->TotalFrameCnt++;
	}
		
	//检出炒面的图像帧需同时满足以下条件：检测框的面积与数量必须同时满足约束条件
	if (1 == hasLiveNoodlesFlag)
	{
		if ((true == areaFlag_middleNoodles) && (true == numberFlag_middleNoodles))
		{
			//中度炒面帧计数 +1
			m_uniptrLiveNoodlesEvent->MiddleNoodlesFrameCnt++;
		}
		else if ((true == areaFlag_heavyNoodles) && (true ==  numberFlag_heavyNoodles))
		{
			//重度炒面帧计数 +1
			m_uniptrLiveNoodlesEvent->HeavyNoodlesFrameCnt++;
		}
		else
		{
			//当前帧既不符合中度炒面,也不符合重度炒面，清零计数
			m_uniptrLiveNoodlesEvent->MiddleNoodlesFrameCnt = 0;
			m_uniptrLiveNoodlesEvent->HeavyNoodlesFrameCnt = 0;
		}
	}
	printf("\nMiddleNoodlesFrameCnt:%d\n",m_uniptrLiveNoodlesEvent->MiddleNoodlesFrameCnt);
	printf("\nHeavyNoodlesFrameCnt:%d\n",m_uniptrLiveNoodlesEvent->HeavyNoodlesFrameCnt);
	//每10帧做一次判断
	if (10 ==  m_uniptrLiveNoodlesEvent->TotalFrameCnt)
	{
		//出现炒面帧占比
		float ratio = (float)m_uniptrLiveNoodlesEvent->NoodlesFrameCnt/m_uniptrLiveNoodlesEvent->TotalFrameCnt;	
		if (ratio >= 0.5)
		{
			//每一帧的判断标准都一致(如果10帧里有5帧检出炒面，则这5帧要么必须都满足中度炒面标准，要么都满足重度炒面标准)			
			if (m_uniptrLiveNoodlesEvent->MiddleNoodlesFrameCnt == m_uniptrLiveNoodlesEvent->NoodlesFrameCnt)
			{
				//触发中度炒面事件
				LOGI("######: Middle_Noodles!\n");
				for (unsigned int idx1 = 0; idx1 < vecObjInfoIn.size(); idx1++)
				{
					//当前帧检测框标签修改为 Middle_Noodles
					if (0 != strcmp(vecObjInfoIn[idx1].LabelName, "fried_noodles"))
					{
						continue;
					}
					snprintf(vecObjInfoIn[idx1].LabelName, sizeof(vecObjInfoIn[idx1].LabelName), "Middle_Noodles");
				}
			}
			else if (m_uniptrLiveNoodlesEvent->HeavyNoodlesFrameCnt == m_uniptrLiveNoodlesEvent->NoodlesFrameCnt)
			{
				//触发重度炒面事件
				LOGI("######: Heavy_Noodles!\n");
				for (unsigned int idx2 = 0; idx2 < vecObjInfoIn.size(); idx2++)
				{
					//当前帧检测框标签修改为 Heavy_Noodles
					if (0 != strcmp(vecObjInfoIn[idx2].LabelName, "fried_noodles"))
					{
						continue;
					}
					snprintf(vecObjInfoIn[idx2].LabelName, sizeof(vecObjInfoIn[idx2].LabelName), "Heavy_Noodles");
				}
			}
		}
	}	
	
	//重置帧计数器
	if (m_uniptrLiveNoodlesEvent->TotalFrameCnt >= 10)
	{
		m_uniptrLiveNoodlesEvent->NoodlesFrameCnt = 0;
		m_uniptrLiveNoodlesEvent->MiddleNoodlesFrameCnt = 0;
		m_uniptrLiveNoodlesEvent->HeavyNoodlesFrameCnt = 0;
		m_uniptrLiveNoodlesEvent->TotalFrameCnt = 0;
	}	
}


/* 喷嘴裹头检测事件 */
void EventJudge::nozzleWrapJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
	int maxSizeRectBox = 0, widthRectBox = 0, heightRectBox = 0, matchId = -1; 
	// 0: 左喷嘴摄像头  1: 右喷嘴摄像头
	int cameraId = AlgoCfg.CameraId-1;
	
	//当前帧裹头检测框数量
	int numberRectBox = 0;
	
	//当前帧检出裹头标志
	int hasNozzleWrapFlag = 0;
	
	//当前帧检测框面积约束
	int area_condition = 0;
	
	//当前帧检测框宽高比
	float ratio_RectBox = 0;
	
	//检出裹头的每一帧：面积连续满足标志
	bool areaFlag_middleWrap = false;
	bool areaFlag_heavyWrap = false;		

	 
	for (unsigned int idx = 0; idx < vecObjInfoIn.size(); idx++)
	{
		if (0 != strcmp(vecObjInfoIn[idx].LabelName, "nozzle_wrap"))
        {
            continue;
        }
		else
		{
			numberRectBox++;
		}
		
		if (0 == hasNozzleWrapFlag)
		{
			if (0 == cameraId)
			{
				m_uniptrNozzleWrapEvent->LeftNozzle_WrapFrameCnt++;
			}
			else if (1 == cameraId)
			{
				m_uniptrNozzleWrapEvent->RightNozzle_WrapFrameCnt++;
			}
			
			hasNozzleWrapFlag = 1;
		}
		
		// 获取面积最大的裹头检测框
		widthRectBox = vecObjInfoIn[idx].tRectBox.Right_BottomX - vecObjInfoIn[idx].tRectBox.Left_TopX;
		heightRectBox = vecObjInfoIn[idx].tRectBox.Right_BottomY - vecObjInfoIn[idx].tRectBox.Left_TopY;
		if (maxSizeRectBox <= widthRectBox * heightRectBox)
		{
			maxSizeRectBox = widthRectBox * heightRectBox;
			matchId = idx;
		}		
	}
	
	// 当前帧检出裹头
	if (1 == hasNozzleWrapFlag && matchId >= 0)
	{
		//检出裹头的每一帧皆需满足宽高与数量约束
		widthRectBox = vecObjInfoIn[matchId].tRectBox.Right_BottomX - vecObjInfoIn[matchId].tRectBox.Left_TopX;
		heightRectBox = vecObjInfoIn[matchId].tRectBox.Right_BottomY - vecObjInfoIn[matchId].tRectBox.Left_TopY;
		
		// 宽高条件1：40 <= widthRectBox < 100, 且40 <= heightRectBox < 100 或 40 <= heightRectBox < 100, 且40 <= widthRectBox < 100;
		if ((40 <= widthRectBox && widthRectBox < 100 && 40 <= heightRectBox && heightRectBox < 100)
			|| (40 <= heightRectBox && heightRectBox < 100 && 40 <= widthRectBox && widthRectBox < 100))
		{
			area_condition = AREA_RECTBOX_SMALL;
			//检测框宽高比例
			ratio_RectBox = (float)std::max(widthRectBox , heightRectBox) / std::min(widthRectBox, heightRectBox );
		}
		
		//宽高条件2：widthRectBox >= 40, 且heightRectBox >= 100; 或 heightRectBox >= 40, widthRectBox >= 100
		else if ((widthRectBox >= 40 && heightRectBox >= 100)
				  || (heightRectBox >= 40 && widthRectBox >= 100))
		{
			area_condition = AREA_RECTBOX_LARGE;  
			//检测框宽高比例
			ratio_RectBox = (float)std::max(widthRectBox , heightRectBox) / std::min(widthRectBox, heightRectBox );
		}
	}


	if (area_condition == AREA_RECTBOX_SMALL)
	{
		//当前帧检出的裹头面积符合中度裹头标准
		areaFlag_middleWrap = true;
	}
	else if(area_condition == AREA_RECTBOX_LARGE)
	{
		//当前帧检出的裹头面积符合重度裹头标准
		areaFlag_heavyWrap = true;
	}
			
	// 左、右喷嘴第一次检出喷嘴裹头至当前帧之间的累计帧数
	if ((m_uniptrNozzleWrapEvent->LeftNozzle_WrapFrameCnt >= 1) && (0 == cameraId))
	{
		m_uniptrNozzleWrapEvent->LeftNozzle_TotalFrameCnt++;
	}
	else if ((m_uniptrNozzleWrapEvent->RightNozzle_WrapFrameCnt >= 1) && (1 == cameraId))
	{
		m_uniptrNozzleWrapEvent->RightNozzle_TotalFrameCnt++;
	}
		
	//检出裹头的图像帧需同时满足以下条件：检测框的面积与长宽比必须同时满足约束条件
	if ((1 == hasNozzleWrapFlag) && (1 <= ratio_RectBox && ratio_RectBox < 3))
	{
		if (0 == cameraId)
		{
			if (true == areaFlag_middleWrap)
			{
				//左喷嘴中度裹头帧计数 +1
				m_uniptrNozzleWrapEvent->LeftNozzle_MiddleWrapFrameCnt++;
			}
			else if (true == areaFlag_heavyWrap)
			{
				//左喷嘴重度裹头帧计数 +1
				m_uniptrNozzleWrapEvent->LeftNozzle_HeavyWrapFrameCnt++;
			}
			else
			{
				//当前帧既不符合中度裹头,也不符合重度裹头，清零计数
				m_uniptrNozzleWrapEvent->LeftNozzle_MiddleWrapFrameCnt = 0;
				m_uniptrNozzleWrapEvent->LeftNozzle_HeavyWrapFrameCnt = 0;
			}
		}
		else if (1 == cameraId)
		{
			if (true == areaFlag_middleWrap)
			{
				//右喷嘴中度裹头帧计数 +1
				m_uniptrNozzleWrapEvent->RightNozzle_MiddleWrapFrameCnt++;
			}
			else if (true == areaFlag_heavyWrap)
			{
				//右喷嘴重度裹头帧计数 +1
				m_uniptrNozzleWrapEvent->RightNozzle_HeavyWrapFrameCnt++;
			}		
			else
			{
				//当前帧既不符合中度裹头,也不符合重度裹头，清零计数
				m_uniptrNozzleWrapEvent->RightNozzle_MiddleWrapFrameCnt = 0;
				m_uniptrNozzleWrapEvent->RightNozzle_HeavyWrapFrameCnt = 0;
			}

		}
	}
	
	//每10帧做一次判断
	if (10 == m_uniptrNozzleWrapEvent->LeftNozzle_TotalFrameCnt)
	{
		//左喷嘴出现裹头帧占比
		float ratio = (float)m_uniptrNozzleWrapEvent->LeftNozzle_WrapFrameCnt/m_uniptrNozzleWrapEvent->LeftNozzle_TotalFrameCnt;	
		if (ratio >= 0.5)
		{
			//每一帧的判断标准都一致(如果10帧里有5帧检出裹头，则这5帧要么必须都满足中度裹头标准，要么都满足重度裹头标准)			
			if (m_uniptrNozzleWrapEvent->LeftNozzle_MiddleWrapFrameCnt == m_uniptrNozzleWrapEvent->LeftNozzle_WrapFrameCnt)
			{
				//触发中度裹头事件
				LOGI("######: Middle_NozzleWrap!\n\n");
				for (unsigned int idx1 = 0; idx1 < vecObjInfoIn.size(); idx1++)
				{
					//当前帧检测框标签修改为 Middle_NozzleWrap
					snprintf(vecObjInfoIn[idx1].LabelName, sizeof(vecObjInfoIn[idx1].LabelName), "Middle_NozzleWrap");
				}
			}
			else if (m_uniptrNozzleWrapEvent->LeftNozzle_HeavyWrapFrameCnt == m_uniptrNozzleWrapEvent->LeftNozzle_WrapFrameCnt)
			{
				//触发重度炒面事件
				LOGI("######: L Heavy_NozzleWrap!\n\n");
				for (unsigned int idx2 = 0; idx2 < vecObjInfoIn.size(); idx2++)
				{
					//当前帧检测框标签修改为 Heavy_NozzleWrap
					snprintf(vecObjInfoIn[idx2].LabelName, sizeof(vecObjInfoIn[idx2].LabelName), "Heavy_NozzleWrap");
				}
			}
		}
	}
	else if(10 ==  m_uniptrNozzleWrapEvent->RightNozzle_TotalFrameCnt)
	{
		//右喷嘴出现裹头帧占比
		float ratio = (float)m_uniptrNozzleWrapEvent->RightNozzle_WrapFrameCnt/m_uniptrNozzleWrapEvent->RightNozzle_TotalFrameCnt;
		if (ratio >= 0.5)
		{
			//每一帧的判断标准都一致(如果10帧里有5帧检出裹头，则这5帧要么必须都满足中度裹头标准，要么都满足重度裹头标准)			
			if (m_uniptrNozzleWrapEvent-> RightNozzle_MiddleWrapFrameCnt == m_uniptrNozzleWrapEvent->RightNozzle_WrapFrameCnt)
			{
				//触发中度裹头事件
				LOGI("######: R Middle_NozzleWrap!\n\n");
				for (unsigned int idx1 = 0; idx1 < vecObjInfoIn.size(); idx1++)
				{
					//当前帧检测框标签修改为 Middle_NozzleWrap
					snprintf(vecObjInfoIn[idx1].LabelName, sizeof(vecObjInfoIn[idx1].LabelName), "Middle_NozzleWrap");
				}
			}
			else if (m_uniptrNozzleWrapEvent->RightNozzle_HeavyWrapFrameCnt == m_uniptrNozzleWrapEvent->RightNozzle_WrapFrameCnt)
			{
				//触发重度裹头事件
				LOGI("######: R Heavy_NozzleWrap!\n\n");
				for (unsigned int idx2 = 0; idx2 < vecObjInfoIn.size(); idx2++)
				{
					//当前帧检测框标签修改为 Heavy_NozzleWrap
					snprintf(vecObjInfoIn[idx2].LabelName, sizeof(vecObjInfoIn[idx2].LabelName), "Heavy_NozzleWrap");
				}
			}
		}		
	}		
	
	//重置左喷嘴摄像头帧计数器
	if (m_uniptrNozzleWrapEvent->LeftNozzle_TotalFrameCnt >= 10)
	{
		m_uniptrNozzleWrapEvent->LeftNozzle_WrapFrameCnt = 0;
		m_uniptrNozzleWrapEvent->LeftNozzle_MiddleWrapFrameCnt = 0;
		m_uniptrNozzleWrapEvent->LeftNozzle_HeavyWrapFrameCnt = 0;		
		m_uniptrNozzleWrapEvent->LeftNozzle_TotalFrameCnt = 0;
	}
	
	//重置右喷嘴摄像头帧计数器
	if (m_uniptrNozzleWrapEvent->RightNozzle_TotalFrameCnt >= 10)
	{
		m_uniptrNozzleWrapEvent->RightNozzle_WrapFrameCnt = 0;
		m_uniptrNozzleWrapEvent->RightNozzle_MiddleWrapFrameCnt = 0;
		m_uniptrNozzleWrapEvent->RightNozzle_HeavyWrapFrameCnt = 0;
		m_uniptrNozzleWrapEvent->RightNozzle_TotalFrameCnt = 0;
	}
}

/* 喷嘴炒面检测事件 */
void EventJudge::nozzleNoodlesJudge(const ALGO_CNF_INFO_ST &AlgoCfg, std::vector<ObjInfo> &vecObjInfoIn)
{
	int maxSizeRectBox = 0, widthRectBox = 0, heightRectBox = 0, matchId = -1; 
	
	// 0: 左喷嘴摄像头  1: 右喷嘴摄像头
	int cameraId = 0;
	
	//当前帧炒面检测框数量
	int numberRectBox = 0;
	
	//当前帧检出炒面标志
	int hasNozzleNoodlesFlag = 0;
	
	//当前帧检测框面积约束
	int area_condition = -1;
	
	//当前帧检测框数量约束	
	int number_condition = -1;
	
	//检出炒面的每一帧：面积连续满足标志
	bool areaFlag_middleNoodles = false;
	bool areaFlag_heavyNoodles = false;		

	//检出炒面的每一帧：数量连续满足标志
	bool numberFlag_middleNoodles = false;
	bool numberFlag_heavyNoodles = false;
	 
	for (unsigned int idx = 0; idx < vecObjInfoIn.size(); idx++)
	{
		if (0 != strcmp(vecObjInfoIn[idx].LabelName, "fried_noodles"))
        {
            continue;
        }
		else
		{
			numberRectBox++;
		}
		
		if (0 == hasNozzleNoodlesFlag)
		{
			if (0 == cameraId)
			{
				m_uniptrNozzleNoodlesEvent->LeftNozzle_NoodlesFrameCnt++;
			}
			else if (1 == cameraId)
			{
				m_uniptrNozzleNoodlesEvent->RightNozzle_NoodlesFrameCnt++;
			}
			
			hasNozzleNoodlesFlag = 1;
		}
		
		// 获取面积最大的裹头检测框
		widthRectBox = vecObjInfoIn[idx].tRectBox.Right_BottomX - vecObjInfoIn[idx].tRectBox.Left_TopX;
		heightRectBox = vecObjInfoIn[idx].tRectBox.Right_BottomY - vecObjInfoIn[idx].tRectBox.Left_TopY;
		if (maxSizeRectBox <= widthRectBox * heightRectBox)
		{
			//记录最大检测框面积与对应的Id
			maxSizeRectBox = widthRectBox * heightRectBox;
			matchId = idx;
		}		
	}
	
	// 当前帧检出炒面
	if (1 == hasNozzleNoodlesFlag && matchId >= 0)
	{
		//检出炒面的每一帧皆需满足宽高与面积约束
		widthRectBox = vecObjInfoIn[matchId].tRectBox.Right_BottomX - vecObjInfoIn[matchId].tRectBox.Left_TopX;
		heightRectBox = vecObjInfoIn[matchId].tRectBox.Right_BottomY - vecObjInfoIn[matchId].tRectBox.Left_TopY;
		
		// 宽高条件1：50 <= widthRectBox < 100, 且50 <= heightRectBox < 100 或 50 <= heightRectBox < 100, 且50 <= widthRectBox < 100;
		if ((50 <= widthRectBox && widthRectBox < 100 && 50 <= heightRectBox && heightRectBox < 100)
			|| (50 <= heightRectBox && heightRectBox < 100 && 50 <= widthRectBox && widthRectBox < 100))
		{
			area_condition = AREA_RECTBOX_SMALL;
			if (1 <= numberRectBox && numberRectBox < 2)
			{
				number_condition = NUM_RECTBOX_A; 
			}
			else if(numberRectBox >= 2)
			{
				//检测框面积小，但数量多
				number_condition = NUM_RECTBOX_B;
			}
		}
		
		//宽高条件2：widthRectBox >= 50, 且heightRectBox >= 100; 或 heightRectBox >= 50, widthRectBox >= 100
		else if ((widthRectBox >= 50 && heightRectBox >= 100)
				  || (heightRectBox >= 100 && widthRectBox >= 50))
		{
			area_condition = AREA_RECTBOX_LARGE;
			//检测框数量少，但面积大
			if (numberRectBox >= 1)
			{
				number_condition = NUM_RECTBOX_C; 
			}
		}
	}
	
	if (area_condition == AREA_RECTBOX_SMALL)
	{
		//面积相同的情况下，通过数量判断是中度还是重度炒面
		if (number_condition == NUM_RECTBOX_A)
		{
			areaFlag_middleNoodles = true;
		}
		else if (number_condition == NUM_RECTBOX_B)
		{
			areaFlag_heavyNoodles = true;
		}
	}
	else if(area_condition == AREA_RECTBOX_LARGE)
	{
		//当前帧检出的炒面面积符合重度炒面标准
		areaFlag_heavyNoodles = true;
	}
	
	
	if (number_condition == NUM_RECTBOX_A)
	{
		//当前帧检出的炒面数量符合中度炒面标准
		numberFlag_middleNoodles = true;
	}
	else if (number_condition == NUM_RECTBOX_B || number_condition == NUM_RECTBOX_C)
	{
		//当前帧检出的炒面数量符合重度炒面标准
		numberFlag_heavyNoodles = true;
	}
			
	// 左、右喷嘴第一次检出喷嘴炒面至当前帧之间的累计帧数
	if ((m_uniptrNozzleNoodlesEvent->LeftNozzle_NoodlesFrameCnt >= 1) && (0 == cameraId))
	{
		m_uniptrNozzleNoodlesEvent->LeftNozzle_TotalFrameCnt++;
	}
	else if ((m_uniptrNozzleNoodlesEvent->RightNozzle_NoodlesFrameCnt >= 1) && (1 == cameraId))
	{
		m_uniptrNozzleNoodlesEvent->RightNozzle_TotalFrameCnt++;
	}
		
	//检出炒面的图像帧需同时满足以下条件：检测框的面积与数量必须同时满足约束条件
	if (1 == hasNozzleNoodlesFlag)
	{
		if (0 == cameraId)
		{
			if ((true == areaFlag_middleNoodles) && (true == numberFlag_middleNoodles))
			{
				//左喷嘴中度炒面帧计数 +1
				m_uniptrNozzleNoodlesEvent->LeftNozzle_MiddleNoodlesFrameCnt++;
			}
			else if ((true == areaFlag_heavyNoodles) && (true == numberFlag_heavyNoodles))
			{
				//左喷嘴重度炒面帧计数 +1
				m_uniptrNozzleNoodlesEvent->LeftNozzle_HeavyNoodlesFrameCnt++;
			}
			else
			{
				//当前帧既不符合中度炒面,也不符合重度炒面，清零计数
				m_uniptrNozzleNoodlesEvent->LeftNozzle_MiddleNoodlesFrameCnt = 0;
				m_uniptrNozzleNoodlesEvent->LeftNozzle_HeavyNoodlesFrameCnt = 0;
			}
		}
		else if (1 == cameraId)
		{
			if ((true == areaFlag_middleNoodles) && (true == numberFlag_middleNoodles))
			{
				//右喷嘴中度炒面帧计数 +1
				m_uniptrNozzleNoodlesEvent->RightNozzle_MiddleNoodlesFrameCnt++;
			}
			else if ((true == areaFlag_heavyNoodles) && (true == numberFlag_heavyNoodles))
			{
				//右喷嘴重度炒面帧计数 +1
				m_uniptrNozzleNoodlesEvent->RightNozzle_HeavyNoodlesFrameCnt++;
			}		
			else
			{
				//当前帧既不符合中度炒面,也不符合重度炒面，清零计数
				m_uniptrNozzleNoodlesEvent->RightNozzle_MiddleNoodlesFrameCnt = 0;
				m_uniptrNozzleNoodlesEvent->RightNozzle_HeavyNoodlesFrameCnt = 0;
			}

		}
	}
	
	//每10帧做一次判断
	if (10 ==  m_uniptrNozzleNoodlesEvent->LeftNozzle_TotalFrameCnt)
	{
		//左喷嘴出现炒面帧占比
		float ratio = (float)m_uniptrNozzleNoodlesEvent->LeftNozzle_NoodlesFrameCnt/m_uniptrNozzleNoodlesEvent->LeftNozzle_TotalFrameCnt;	
		if (ratio >= 0.5)
		{
			//每一帧的判断标准都一致(如果10帧里有5帧检出炒面，则这5帧要么必须都满足中度炒面标准，要么都满足重度裹头炒面)			
			if (m_uniptrNozzleNoodlesEvent->LeftNozzle_MiddleNoodlesFrameCnt == m_uniptrNozzleNoodlesEvent->LeftNozzle_NoodlesFrameCnt)
			{
				//触发中度炒面事件
				LOGI("######: Middle_NozzleNoodles!\n");
				for (unsigned int idx1 = 0; idx1 < vecObjInfoIn.size(); idx1++)
				{
					//当前帧检测框标签修改为 Middle_NozzleNoodles
					snprintf(vecObjInfoIn[idx1].LabelName, sizeof(vecObjInfoIn[idx1].LabelName), "Middle_NozzleNoodles");
				}
			}
			else if (m_uniptrNozzleNoodlesEvent->LeftNozzle_HeavyNoodlesFrameCnt == m_uniptrNozzleNoodlesEvent->LeftNozzle_NoodlesFrameCnt)
			{
				//触发重度炒面事件
				LOGI("######: Heavy_NozzleNoodles!\n");
				for (unsigned int idx2 = 0; idx2 < vecObjInfoIn.size(); idx2++)
				{
					//当前帧检测框标签修改为 Heavy_NozzleNoodles
					snprintf(vecObjInfoIn[idx2].LabelName, sizeof(vecObjInfoIn[idx2].LabelName), "Heavy_NozzleNoodles");
				}
			}
		}
	}
	else if(10 ==  m_uniptrNozzleNoodlesEvent->RightNozzle_TotalFrameCnt)
	{
		//右喷嘴出现炒面帧占比
		float ratio = (float)m_uniptrNozzleNoodlesEvent->RightNozzle_NoodlesFrameCnt/m_uniptrNozzleNoodlesEvent->RightNozzle_TotalFrameCnt;	
		if (ratio >= 0.5)
		{
			//每一帧的判断标准都一致(如果10帧里有5帧检出炒面，则这5帧要么必须都满足中度炒面标准，要么都满足重度炒面标准)			
			if (m_uniptrNozzleNoodlesEvent->RightNozzle_MiddleNoodlesFrameCnt == m_uniptrNozzleNoodlesEvent->RightNozzle_NoodlesFrameCnt)
			{
				//触发中度炒面事件
				LOGI("######: Middle_NozzleNoodles!\n");
				for (unsigned int idx1 = 0; idx1 < vecObjInfoIn.size(); idx1++)
				{
					//当前帧检测框标签修改为 Middle_NozzleNoodles
					snprintf(vecObjInfoIn[idx1].LabelName, sizeof(vecObjInfoIn[idx1].LabelName), "Middle_NozzleNoodles");
				}
			}
			else if (m_uniptrNozzleNoodlesEvent->RightNozzle_HeavyNoodlesFrameCnt == m_uniptrNozzleNoodlesEvent->RightNozzle_NoodlesFrameCnt)
			{
				//触发重度炒面事件
				LOGI("######: Heavy_NozzleNoodles!\n");
				for (unsigned int idx2 = 0; idx2 < vecObjInfoIn.size(); idx2++)
				{
					//当前帧检测框标签修改为 Heavy_NozzleNoodles
					snprintf(vecObjInfoIn[idx2].LabelName, sizeof(vecObjInfoIn[idx2].LabelName), "Heavy_NozzleNoodles");
				}
			}
		}		
	}		
	
	//重置左喷嘴摄像头帧计数器
	if (m_uniptrNozzleNoodlesEvent->LeftNozzle_TotalFrameCnt >= 10)
	{
		m_uniptrNozzleNoodlesEvent->LeftNozzle_NoodlesFrameCnt = 0;
		m_uniptrNozzleNoodlesEvent->LeftNozzle_MiddleNoodlesFrameCnt = 0;
		m_uniptrNozzleNoodlesEvent->LeftNozzle_HeavyNoodlesFrameCnt = 0;		
		m_uniptrNozzleNoodlesEvent->LeftNozzle_TotalFrameCnt = 0;
	}
	
	//重置右喷嘴摄像头帧计数器
	if (m_uniptrNozzleNoodlesEvent->RightNozzle_TotalFrameCnt >= 10)
	{
		m_uniptrNozzleNoodlesEvent->RightNozzle_NoodlesFrameCnt = 0;
		m_uniptrNozzleNoodlesEvent->RightNozzle_MiddleNoodlesFrameCnt = 0;
		m_uniptrNozzleNoodlesEvent->RightNozzle_HeavyNoodlesFrameCnt = 0;
		m_uniptrNozzleNoodlesEvent->RightNozzle_TotalFrameCnt = 0;
	}
}


//--------------------------------------------------------------------------------
/* 析构 */
EventJudge::~EventJudge()
{
    m_uniptrBoardTypeEvent.reset(nullptr);
	m_uniptrForeignMatterEvent.reset(nullptr);
	
	m_uniptrLiveNoodlesEvent.reset(nullptr);
    m_uniptrNozzleWrapEvent.reset(nullptr);
	m_uniptrNozzleNoodlesEvent.reset(nullptr);
}

/* 初始化 */
int EventJudge::init(int AlgoType)
{
    int Ret = 0;
	switch(AlgoType)
    {
        case ALGO_TYPE_BOARD_TYPE:
		{
			/* 打印板类型检测 */
			m_uniptrBoardTypeEvent.reset(new BoardTypeEvent());
		}
		
		case ALGO_TYPE_FOREIGN_MATTER:
        {
            /* 异物检测事件 */
            m_uniptrForeignMatterEvent.reset(new ForeignMatterEvent());
            break;
        }
		
		case ALGO_TYPE_LIVE_NOODLES:
        {
            /* 实况炒面检测事件 */
            m_uniptrLiveNoodlesEvent.reset(new LiveNoodlesEvent());
            break;
        }

		case ALGO_TYPE_NOZZLE_WRAP:
		{
			/*喷嘴裹头事件*/
			m_uniptrNozzleWrapEvent.reset(new NozzleWrapEvent());
			break;
		}
		
		case ALGO_TYPE_NOZZLE_NOODLES:
		{
			/*喷嘴炒面事件*/
			m_uniptrNozzleNoodlesEvent.reset(new NozzleNoodlesEvent());
			break;
		}		
		
        default:
        {
			LOGE("AlgoType Not Support!\n");
			Ret = -1;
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
        case ALGO_TYPE_BOARD_TYPE:
		{
			/* 打印板类型检测事件 */
			boardTypeJudge(AlgoCfg, vecObjInfoIn);
			break;
		}
		
        case ALGO_TYPE_FOREIGN_MATTER:
        {
            /* 异物检测事件 */
            foreignMatterJudge(AlgoCfg, vecObjInfoIn);
            break;
        }		
		
		case ALGO_TYPE_LIVE_NOODLES:
        {
            /* 实况炒面检测事件 */
            liveNoodlesJudge(AlgoCfg, vecObjInfoIn);
            break;
        }
			
		case ALGO_TYPE_NOZZLE_WRAP:
		{
			/*喷嘴裹头事件*/
			nozzleWrapJudge(AlgoCfg, vecObjInfoIn);
			break;
		}

		case ALGO_TYPE_NOZZLE_NOODLES:
		{
			/* 喷嘴炒面事件 */
			nozzleNoodlesJudge(AlgoCfg, vecObjInfoIn);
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

