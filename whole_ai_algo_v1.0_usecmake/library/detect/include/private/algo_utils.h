/****************************************************************************
 *文 件 名 称 : algo_utils.h
 *功 能 描 述 : 算法相关工具函数接口
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_UTILS_H__
#define __ALGO_UTILS_H__

#include<sys/time.h>
#include <map>

#include "algo_common.h"

//----------------------------------------------------------------------------
#define PRINT_COUNT_TIME  1   /* 打印耗时统计信息 */


/* 获取毫秒时间戳 */
long long GetMillisecondTimeStamp();

/* 检查文件是否存在 */
bool IsFileExist(const char *pFile);

/* 加载检测标签数据 */
int LoadLabelName(char *pLablePath, char (*pLables)[OBJ_NAME_MAX_SIZE], int LabMaxNum, int LabMaxSize);

/* 加载模型数据 */
unsigned char *LoadModel(const char *pModelPath, int *pModelSize);

/* 获取分类标签数目 */
int GetClassObjLabelNum(const char *pClassObjLabelPath, int &pClassObjLabelNum);

#endif //#ifndef __ALGO_UTILS_H__
