/****************************************************************************
 *文 件 名 称 : algo_define.h
 *功 能 描 述 : 算法相关结构体定义
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian 
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_DEFINE_H__
#define __ALGO_DEFINE_H__

#include "algo_common.h"


//----------------------------------------------------------------
/* 算法输入配置 */
typedef struct AlgoCnfInfo
{
    int AlgoType;                      /* 算法类型 */
    unsigned int ImgW;                 /* 输入图像宽 */
    unsigned int ImgH;                 /* 输入图像高 */
    float ConfThreshold;               /* 置信度阈值 */
    float NmsThreshold;                /* 非极大值抑制阈值 */	
    char ModelDir[PATH_MAX_SIZE];      /* 模型文件目录 */
}ALGO_CNF_INFO_ST;

#endif
