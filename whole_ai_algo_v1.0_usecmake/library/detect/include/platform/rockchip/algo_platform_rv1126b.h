/****************************************************************************
 *文 件 名 称 : algo_platform_rv1126b.h
 *功 能 描 述 : rv1126b平台和硬件相关模型推理接口实现
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_PLATFORM_RV1126B_H__
#define __ALGO_PLATFORM_RV1126B_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fstream>

#include "algo_platform_rockchip.h"
#include "rknn_api.h"

//---------------------------------------------------------------------------
/* rv1126b和硬件平台相关 检测模型 接口 */
class AlgoModelDetect_rv1126b : public AlgoModelBase
{
public:
    AlgoModelDetect_rv1126b() = default;
	~AlgoModelDetect_rv1126b();

    /* 初始化 */
    int modelInit(ModelInitParam &modelInitParam) override;

    /* 推理 */
    int inference(FrameImg *pFrame, std::vector<ObjInfo> &vecObjInfo) override;

    /* 去初始化 */
    int unInit() override;

private:
    bool m_InitFlag{false};
    ModelInitParam m_ModelInitParam{0};                     /* 模型初始化参数 */
    char (*m_pLabelName)[OBJ_NAME_MAX_SIZE]{nullptr};       /* 标签数据 */
    unsigned char *m_pModelData{nullptr};                   /* 模型数据 */

	RGA_CONTEXT_ST m_SrcRgaContext{0};
	RGA_CONTEXT_ST m_DstRgaContext{0};

    rknn_context m_rknnContext{0};
    rknn_input_output_num m_RknnIONum{0};
    rknn_tensor_attr *m_pInputAttrs{nullptr};  //输入属性
    rknn_tensor_attr *m_pOutputAttrs{nullptr}; //输出属性
    unsigned int m_InputWidth{0};
    unsigned int m_InputHeight{0};
    unsigned int m_InputChannel{0};

	/* 检测模型后处理函数 */
    int postProcess_yolov8(rknn_output *pInputs, std::vector<ObjInfo> &vecObjInfo);
    int postProcess_yolov11(rknn_output *pInputs, std::vector<ObjInfo> &vecObjInfo);
};


#if 0
/* rv1126b和硬件平台相关 分类模型 接口 */
class AlgoModelClassify_rv1126b : public AlgoModelBase
{
public:
    AlgoModelClassify_rv1126b()=default;
	~AlgoModelClassify_rv1126b();

    /* 初始化 */
    int modelInit(ModelInitParam &modelInitParam) override;

    /* 推理 */
    int inference(FrameImg *pFrame, std::vector<ObjInfo> &vecObjInfo) override;
    
	/* 去初始化 */
    int unInit() override;


private:
    bool m_bInitFlag{false};
    ModelInitParam m_ModelInitParam{0};                   /* 模型初始化参数 */
    char (*m_pLabelName)[OBJ_NAME_MAX_SIZE]{nullptr};     /* 标签数据 */
    unsigned char *m_pModelData{nullptr};                 /* 模型数据 */

	RGA_CONTEXT_ST m_tRgaContext{0};

    rknn_context m_rknnContext{0};
    rknn_input_output_num m_RknnIONum{0};
    rknn_tensor_attr *m_pInputAttrs{nullptr};
    rknn_tensor_attr *m_pOutputAttrs{nullptr};
    unsigned int m_InputWidth{0};
    unsigned int m_InputHeight{0};
    unsigned int m_InputChannel{0};

	/* 分类模型后处理函数 */
    int postProcess(rknn_output *pInputs, ObjInfo *pObjInfo);
};
#endif

#endif
