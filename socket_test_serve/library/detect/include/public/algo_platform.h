/****************************************************************************
 *文 件 名 称 : algo_platform.h
 *功 能 描 述 : 和硬件平台相关算法接口头文件
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_PLATFORM_H__
#define __ALGO_PLATFORM_H__

#include <memory>
#include <string>
#include <vector>

#include "algo_common.h"



//----------------------------------------------------------------------------
/* 模型初始化参数 */
typedef struct ModelInitParam
{
    char ModelPath[PATH_MAX_SIZE];              /* 检测模型文件路径 */
    char LabelPath[PATH_MAX_SIZE];              /* 检测标签文件路径 */

	char ClassModelPath[PATH_MAX_SIZE];         /* 分类模型文件路径 */
    char ClassLabelPath[PATH_MAX_SIZE];         /* 分类标签文件路径 */

    AlgoType_EN AlgoType;                       /* 算法枚举类型 */
    char ModelType[PATH_MAX_SIZE];              /* 检测模型类型*/
	int DetectMaxNum;                           /* 单帧最大检测目标数 */
    unsigned int LabelNum;                      /* 检测标签数目 */
	unsigned int ClassLabelNum;                 /* 分类标签数目 */

    float ConfThreshold;                        /* 置信度阈值 */
    float NmsThreshold;                         /* 非极大值抑制阈值 */
	unsigned int ImgW;                          /* 输入图像宽度 */
    unsigned int ImgH;                          /* 输入图像高度 */

    char (*LabelName)[OBJ_NAME_MAX_SIZE]{nullptr};  /* 类别标签数据 */
}ModelInitParam;

/* 检测、分类推理输出目标信息 */
typedef struct
{
    /* 检测 */
    int Cls;                                   /* 类别索引 */
    float Prop;                                /* 置信度 */
    char LabelName[OBJ_NAME_MAX_SIZE];         /* 检测标签 */
    RectBox tRectBox;                          /* 矩形框 */
	
	/* 分类 */
    int ObjCls;                                /* 类别索引 */
    float ObjProp;                             /* 置信度 */
    char ObjLabelName[OBJ_NAME_MAX_SIZE];      /* 分类标签 */	
}ObjInfo;


/* 硬件平台相关模型推理接口 */
class AlgoModelBase
{
public:
    AlgoModelBase() = default;
	virtual ~AlgoModelBase() = default;

    /* 初始化 */
    virtual int modelInit(ModelInitParam &ModelInit) = 0;

    /* 推理 */
    virtual int inference(FrameImg *pFrame, std::vector<ObjInfo> &vecObjInfo) = 0;
	
    /* 去初始化 */
    virtual int unInit() = 0;	
};

/* 创建检测模型实例化对象 */
int CreateModelDetectInstance(std::unique_ptr<AlgoModelBase> &algoModelBase);

/* 创建分类模型实例化对象 */
int CreateModelClassifyInstance(std::unique_ptr<AlgoModelBase> &algoModelBase);


#endif  /* #ifndef __ALGO_PLATFORM_H__ */
