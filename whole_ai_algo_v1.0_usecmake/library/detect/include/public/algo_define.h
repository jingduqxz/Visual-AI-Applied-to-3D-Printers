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
    unsigned char CameraId;            /*摄像头ID 1为左 2为右*/
    float ConfThreshold;               /* 置信度阈值 */
    float NmsThreshold;                /* 非极大值抑制阈值 */	
    char ModelDir[PATH_MAX_SIZE];      /* 模型文件目录 */

	char BoardType[OBJ_NAME_MAX_SIZE]; /* 业务端提供的打印板类型 */
}ALGO_CNF_INFO_ST;


/* 打印板类型检测事件结果 */
typedef struct BoardTypeEvent_Result
{
	char timeStamp[256];			/* 日期时间戳 */
	char eventType[32];    			/* 事件类型 */
	char eventResult[64];  			/* 事件结果 */
	char imgPath[PATH_MAX_SIZE];	/* 检测结果*/	
}BoardTypeEvent_Result;

/* 异物检测事件结果 */
typedef struct ForeignMatterEvent_Result
{
	char timeStamp[256];			/* 日期时间戳 */
	char eventType[32];    			/* 事件类型 */
	char eventResult[64];  			/* 事件结果 */
	char imgPath[PATH_MAX_SIZE];	/* 检测结果*/
}ForeignMatterEvent_Result;

/*炒面检测事件结果*/
typedef struct NoodlesEvent_Result
{
	char timeStamp[256];			/* 日期时间戳 */
	char eventType[32];    			/* 事件类型 */
	char eventResult[64];  			/* 事件结果 */
	char imgPath[PATH_MAX_SIZE];	/* 检测结果*/
}NoodlesEvent_Result;

/*喷嘴裹头检测事件结果*/
typedef struct WrapEvent_Result
{
	char timeStamp[256];			/* 日期时间戳 */
	char eventType[32];    			/* 事件类型 */
	char eventResult[64];  			/* 事件结果 */
	char imgPath[PATH_MAX_SIZE];	/* 检测结果*/
}WrapEvent_Result;


#endif
