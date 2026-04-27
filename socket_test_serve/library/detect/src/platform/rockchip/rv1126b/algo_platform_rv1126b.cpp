/****************************************************************************
 *文 件 名 称 : algo_platform_rv1126b.cpp
 *功 能 描 述 : rv1126b平台和硬件相关模型推理接口实现
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fstream>

#include "algo_utils.h"
#include "algo_platform_rv1126b.h"


//------------------------------------------------------------------------------
static void rknnTensorPrintf(rknn_tensor_attr *pAttr)
{
    LOGI("index=%d name=%s n_dims=%d dims=[%d %d %d %d] n_elems=%d size=%d "
           "fmt=%s type=%s qnt_type=%s fl=%d zp=%d scale=%f\n",
           pAttr->index, pAttr->name, pAttr->n_dims, pAttr->dims[3], pAttr->dims[2], pAttr->dims[1], pAttr->dims[0],
           pAttr->n_elems, pAttr->size, get_format_string(pAttr->fmt), get_type_string(pAttr->type),
           get_qnt_type_string(pAttr->qnt_type), pAttr->fl, pAttr->zp, pAttr->scale);
}

/* 模型初始化 */
int AlgoModelDetect_rv1126b::modelInit(ModelInitParam &modelInitParam)
{
    LOGI("start modelInit!!!\n");
	int Ret = 0;
    int ModelSize = 0;
    rknn_sdk_version RknnVersion = {0};

    /* 算法类型检查 */
    if(modelInitParam.AlgoType <= 0 || modelInitParam.AlgoType >= ALGO_TYPE_MAX)
    {
        LOGE("AlgoType[%d] is Error !!!\n", modelInitParam.AlgoType);
        return -1;
    }

    /* 检查模型、标签文件是否存在 */
    if(!IsFileExist(modelInitParam.ModelPath))
    {
        LOGE("ModelPath[%s] not Exist !!!\n", modelInitParam.ModelPath);
        return -1;
    }

    if(!IsFileExist(modelInitParam.LabelPath))
    {
        LOGE("LabelPath[%s] not Exist !!!\n", modelInitParam.LabelPath);
        return -1;
    }

    m_pLabelName = (char(*)[OBJ_NAME_MAX_SIZE])malloc(modelInitParam.LabelNum * OBJ_NAME_MAX_SIZE);
    if(nullptr == m_pLabelName)
    {
        LOGE("malloc m_pLabelName Failed !!!\n");
        goto ERR_EXIT;
    }
    memset(m_pLabelName, 0, modelInitParam.LabelNum * OBJ_NAME_MAX_SIZE);

    /* 加载标签数据 */
    if(0 != LoadLabelName(modelInitParam.LabelPath, m_pLabelName, modelInitParam.LabelNum, OBJ_NAME_MAX_SIZE))
    {
        LOGE("malloc m_pLabelName Failed !!!\n");
        goto ERR_EXIT;
    }

    /* 加载模型数据 */
    m_pModelData = LoadModel(modelInitParam.ModelPath, &ModelSize);
    if(nullptr == m_pModelData || ModelSize <= 0)
    {
        LOGE("LoadModel Failed !!!\n");
        goto ERR_EXIT;
    }

    /* 初始化RKNN */
    Ret = rknn_init(&m_rknnContext, m_pModelData, ModelSize, 0, nullptr);
    if(Ret < 0)
    {
        LOGE("rknn_init Failed, ModelPath[%s] Ret[%d] !!!\n", modelInitParam.ModelPath, Ret);
        goto ERR_EXIT;
    }

    if(m_pModelData)
    {
        free(m_pModelData);
        m_pModelData = nullptr;
    }

    /* 获取RKNN SDK版本信息 */
    Ret = rknn_query(m_rknnContext, RKNN_QUERY_SDK_VERSION, &RknnVersion, sizeof(RknnVersion));
    if(Ret < 0)
    {
        LOGE("rknn_query RKNN_QUERY_SDK_VERSION Failed !!!\n");
        goto ERR_EXIT;
    }
    printf("Rknn sdk version:%s driverVersion:%s\n", RknnVersion.api_version, RknnVersion.drv_version);

    /* 获取RKNN输入、输出数量 */
    Ret = rknn_query(m_rknnContext, RKNN_QUERY_IN_OUT_NUM, &m_RknnIONum, sizeof(rknn_input_output_num));
    if(Ret < 0)
    {
        LOGE("rknn_query RKNN_QUERY_IN_OUT_NUM Failed !!!\n");
        goto ERR_EXIT;
    }
    printf("Rknn model inputNum:%d, outputNum:%d\n", m_RknnIONum.n_input, m_RknnIONum.n_output);

    /* 获取RKNN输入张量属性 */
    m_pInputAttrs = (rknn_tensor_attr *)malloc(sizeof(rknn_tensor_attr) * m_RknnIONum.n_input);
    if(nullptr == m_pInputAttrs)
    {
        LOGE("malloc m_pInputAttrs Failed !!!\n");
        goto ERR_EXIT;
    }
    memset(m_pInputAttrs, 0, sizeof(rknn_tensor_attr) * m_RknnIONum.n_input);
    for(int Idx = 0; Idx < (int)(m_RknnIONum.n_input); Idx++)
    {
        rknn_tensor_attr *pInputAttr = m_pInputAttrs + Idx;
        pInputAttr->index = Idx;
        Ret = rknn_query(m_rknnContext, RKNN_QUERY_INPUT_ATTR, pInputAttr, sizeof(rknn_tensor_attr));
        if(Ret < 0)
        {
            LOGE("rknn_query RKNN_QUERY_INPUT_ATTR Failed !!!\n");
            goto ERR_EXIT;
        }
        rknnTensorPrintf(pInputAttr);
    }

    if(RKNN_TENSOR_NCHW == m_pInputAttrs[0].fmt)
    {
        printf("Rknn model input fmt is NCHW\n");
        m_InputWidth = m_pInputAttrs[0].dims[3];
        m_InputHeight = m_pInputAttrs[0].dims[2];
        m_InputChannel = m_pInputAttrs[0].dims[1];
    }
    else
    {
        printf("Rknn model input fmt is NHWC\n");
        m_InputWidth = m_pInputAttrs[0].dims[2];
        m_InputHeight = m_pInputAttrs[0].dims[1];
        m_InputChannel = m_pInputAttrs[0].dims[3];
    }
    printf("Rknn model input width=%d height=%d channel=%d\n", m_InputWidth, m_InputHeight, m_InputChannel);

    /* 获取RKNN输出张量属性 */
    m_pOutputAttrs = (rknn_tensor_attr *)malloc(sizeof(rknn_tensor_attr) * m_RknnIONum.n_output);
    if(nullptr == m_pOutputAttrs)
    {
        LOGE("malloc m_pOutputAttrs Failed !!!\n");
        goto ERR_EXIT;
    }
    memset(m_pOutputAttrs, 0, sizeof(rknn_tensor_attr) *m_RknnIONum.n_output);
    for(int Idx = 0; Idx < (int)(m_RknnIONum.n_output); Idx++)
    {
        rknn_tensor_attr *pOutputAttr = m_pOutputAttrs + Idx;
        pOutputAttr->index = Idx;
        Ret = rknn_query(m_rknnContext, RKNN_QUERY_OUTPUT_ATTR, pOutputAttr, sizeof(rknn_tensor_attr));
        if(Ret < 0)
        {
            LOGE("rknn_query RKNN_QUERY_OUTPUT_ATTR Failed !!!\n");
            goto ERR_EXIT;
        }
        rknnTensorPrintf(pOutputAttr);
    }
	
	/* 初始化rga */
    m_DstRgaContext.BufSize = m_InputWidth * m_InputHeight * 3;
    if(0 != _RgaInit(&m_DstRgaContext))
    {
        LOGE("RgaInit Failed !!!\n");
        goto ERR_EXIT;
    }

    memcpy(&m_ModelInitParam, &modelInitParam, sizeof(modelInitParam));
    m_InitFlag = true;

    return Ret;

ERR_EXIT:
    unInit();
    return -1;
}

/* 去初始化 */
int AlgoModelDetect_rv1126b::unInit()
{
    int Ret = 0;
    m_InitFlag = false;

    if(m_pLabelName)
    {
        free(m_pLabelName);
        m_pLabelName = nullptr;
    }

    if(m_pModelData)
    {
        free(m_pModelData);
        m_pModelData = nullptr;
    }

    if(m_rknnContext)
    {
        rknn_destroy(m_rknnContext);
        m_rknnContext = 0;
    }

    if(m_pInputAttrs)
    {
        free(m_pInputAttrs);
        m_pInputAttrs = nullptr;
    }

    if(m_pOutputAttrs)
    {
        free(m_pOutputAttrs);
        m_pOutputAttrs = nullptr;
    }
	
	if(0 != _RgaDeInit(&m_DstRgaContext))
    {
        LOGE("RgaDeInit Failed !!!\n");
    }

    return Ret;
}

AlgoModelDetect_rv1126b::~AlgoModelDetect_rv1126b()
{
    unInit();
}

/* 检测推理接口 */
int AlgoModelDetect_rv1126b::inference(FrameImg *pFrame, std::vector<ObjInfo> &vecObjInfo)
{
    int Ret = 0;

    if(!m_InitFlag)
    {
        LOGE("Not Initialized !!!\n");
        return -1;
    }

    if(nullptr == pFrame)
    {
        LOGE("pFrame is nullptr !!!\n");
        return -1;
    }

    /* 输入图像参数检查 */
    unsigned int ImgW = pFrame->WrapImg.atPlane[0].Width;
    unsigned int ImgH = pFrame->WrapImg.atPlane[0].Height;
    if(ImgW == 0 || ImgH == 0)
    {
        LOGE("Image Width[%u] or Height[%u] Error !!!\n", ImgW, ImgH);
        return -1;
    }

    if (nullptr == pFrame->WrapImg.atPlane[0].pVirBuffer
	    && nullptr == pFrame->WrapImg.pImgBuffer)
    {
        LOGE("Image pVirBuffer and pImgBuffer is nullptr !!!\n");
        return -1;
    }
	
	/* 获取时间戳 */
	long long StartTime = 0, EndTime = 0, TmpTime = 0;
	unsigned int DiffTime1 = 0, DiffTime2 = 0,  DiffTime3 = 0;
	StartTime = GetMillisecondTimeStamp();

    /* 源图像 */
    m_SrcRgaContext.Width = ImgW;
    m_SrcRgaContext.Height = ImgH;
    m_SrcRgaContext.pBuf = (unsigned char*)pFrame->WrapImg.atPlane[0].pVirBuffer;
	m_SrcRgaContext.rgaFormat = (int)ConvertImageType(pFrame->WrapImg.ImgType);
    if(pFrame->WrapImg.ImgFd > 0)
    {
        m_SrcRgaContext.Fd = pFrame->WrapImg.ImgFd;
    }
    else
    {
        m_SrcRgaContext.Fd = -1;
    }

    /* 目的图像 */
    m_DstRgaContext.Width = m_InputWidth;
    m_DstRgaContext.Height = m_InputHeight;
    m_DstRgaContext.rgaFormat = RK_FORMAT_RGB_888;

    /* 颜色空间转换、缩放图像 */
    Ret = FrameLetterBox(&m_SrcRgaContext, &m_DstRgaContext);
    if(0 != Ret)
    {
        LOGE("FrameLetterBox failed.\n");
        return -1;
    }
	
	/* 图像预处理耗时 */	
	EndTime = GetMillisecondTimeStamp();
	DiffTime1 = (unsigned int)(EndTime - StartTime); 
	TmpTime = EndTime;

    /* 初始化输入 */
    rknn_input inputs[1];
    memset(inputs, 0, sizeof(inputs));
    inputs[0].index = 0;
    inputs[0].type = RKNN_TENSOR_UINT8;
    inputs[0].size = m_InputWidth * m_InputHeight * m_InputChannel;
    inputs[0].fmt = RKNN_TENSOR_NHWC;
	inputs[0].pass_through = 0;
    inputs[0].buf = m_DstRgaContext.pBuf;
	
    if(RKNN_SUCC != rknn_inputs_set(m_rknnContext, m_RknnIONum.n_input, inputs))
    {
        LOGE("rknn_inputs_set failed.\n");
        return -1;
    }

    /* 初始化输出 */
    rknn_output outputs[m_RknnIONum.n_output];
    memset(outputs, 0, sizeof(outputs));
    for(int Idx = 0; Idx < (int)m_RknnIONum.n_output; Idx++)
    {
        outputs[Idx].index = Idx;
		outputs[Idx].want_float = 0;
    }

    /* 推理 */
    if(RKNN_SUCC != rknn_run(m_rknnContext, nullptr))
    {
        LOGE("Call rknn_run failed.\n");
        return -1;
    }
	/* 获取输出 */
    if(RKNN_SUCC != rknn_outputs_get(m_rknnContext, m_RknnIONum.n_output, outputs, nullptr))
    {
        LOGE("Call rknn_outputs_get failed.\n");
        Ret = -1;
        goto RKNN_RELEASE;
    }
	
	/* 推理耗时 */	
	EndTime = GetMillisecondTimeStamp();
	DiffTime2 = (unsigned int)(EndTime - TmpTime);
	TmpTime = EndTime;

    /* 后处理 */
	if(strcmp(m_ModelInitParam.ModelType, "yolov8") == 0)
    {
        Ret = postProcess_yolov8(outputs, vecObjInfo);
        if(0 != Ret)
        {
            LOGE("postProcess_yolov8 failed.\n");
            goto RKNN_RELEASE;
        }
    }
    else if (strcmp(m_ModelInitParam.ModelType, "yolov11") == 0)
    {
        Ret = postProcess_yolov11(outputs, vecObjInfo);
        if (0 != Ret)
        {
            {
                LOGE("postProcess_yolov11 failed.\n");
                goto RKNN_RELEASE;
            }
        }
    }
	
	/* 算法后处理耗时 */
	EndTime = GetMillisecondTimeStamp();
	DiffTime3 = (unsigned int)(EndTime - TmpTime);

#if PRINT_COUNT_TIME	
	/* 打印算法耗时 */
	//LOGI("AlgoModelDetect Process Cost Time: pre = [%d ms], inference = [%d ms], post = [%d ms]\n", DiffTime1, DiffTime2, DiffTime3);
#endif

RKNN_RELEASE:
    if(RKNN_SUCC != rknn_outputs_release(m_rknnContext, m_RknnIONum.n_output, outputs))
    {
        LOGE("Call rknn_outputs_release failed.\n");
        return -1;
    }
    return Ret;	
}

/* yolov8 检测后处理 */
int AlgoModelDetect_rv1126b::postProcess_yolov8(rknn_output *pInputs, std::vector<ObjInfo> &vecObjInfo)
{
    std::vector<float> filterBoxes;
    std::vector<float> objProbs;
    std::vector<int> classId;
	
    int validCount = 0;
    int grid_h = 0, grid_w = 0;
	int stride = 0;
	
	if(nullptr == pInputs)
	{
		LOGE("ptInputs is nullptr\n");
        return -1;
	}
	
   // default 3 branch
    int dfl_len = m_pOutputAttrs[0].dims[1] / 4;
    int output_per_branch = m_RknnIONum.n_output / 3;
    for (int i = 0; i < 3; i++)
    {
        void *score_sum = nullptr;
        int32_t score_sum_zp = 0;
        float score_sum_scale = 1.0;
        int box_idx = i * output_per_branch;         // box
        int score_idx = i * output_per_branch + 1;	 // score
		
        if (output_per_branch == 3)
        {
            score_sum = pInputs[i * output_per_branch + 2].buf;
            score_sum_zp = m_pOutputAttrs[i * output_per_branch + 2].zp;
            score_sum_scale = m_pOutputAttrs[i*output_per_branch + 2].scale;
        }

        grid_h = m_pOutputAttrs[box_idx].dims[2];
        grid_w = m_pOutputAttrs[box_idx].dims[3];
        stride = m_InputHeight / grid_h;

        validCount += GetDetOutput_int8((int8_t *)pInputs[box_idx].buf, m_pOutputAttrs[box_idx].zp, m_pOutputAttrs[box_idx].scale,
                                 (int8_t *)pInputs[score_idx].buf, m_pOutputAttrs[score_idx].zp, m_pOutputAttrs[score_idx].scale,
                                 (int8_t *)score_sum, score_sum_zp, score_sum_scale,
                                 grid_h, grid_w, stride, dfl_len, 
                                 filterBoxes, objProbs, classId, m_ModelInitParam.ConfThreshold, m_ModelInitParam.LabelNum);
    }

    if (validCount <= 0)
    {
        return 0;
    }
	
	/* 获取检测结果，坐标转换 */
	DetPostProcess_yolov8(filterBoxes, vecObjInfo, objProbs, classId, validCount,
						  m_ModelInitParam.ImgW, m_ModelInitParam.ImgH, m_InputWidth, m_InputHeight, 
						  m_ModelInitParam.DetectMaxNum, m_ModelInitParam.NmsThreshold);
						  
	for(unsigned int Idx = 0; Idx < vecObjInfo.size(); Idx++)
	{
		snprintf(vecObjInfo[Idx].LabelName, sizeof(vecObjInfo[Idx].LabelName), "%s", m_pLabelName[vecObjInfo[Idx].Cls]);
	}
	
	return 0;
}



int AlgoModelDetect_rv1126b::postProcess_yolov11(rknn_output *pInputs, std::vector<ObjInfo> &vecObjInfo)
{
	return 0;	
}

/* 创建检测模型实例化对象 */
int CreateModelDetectInstance_rv1126b(std::unique_ptr<AlgoModelBase> &algoModelBase)
{
    std::unique_ptr<AlgoModelDetect_rv1126b> inst_tmp(new AlgoModelDetect_rv1126b);
    if(nullptr == inst_tmp.get())
    {
        LOGE("new AlgoModelDetect_rv1126b Failed !!!\n");
        return -1;
    }

    algoModelBase = std::move(inst_tmp);

    return 0;
}


/****************************************************************************************/
/************************************** 预留分类接口 **************************************/
/****************************************************************************************/
#if 0
/* 创建分类模型实例化对象 */
int CreateModelClassifyInstance_rv1126b(std::unique_ptr<AlgoModelBase> &algoModelBase)
{
    std::unique_ptr<AlgoModelClassify_rv1126b> inst_tmp(new AlgoModelClassify_rv1126b);
    if(nullptr == inst_tmp.get())
    {
        LOGE("new AlgoModelClassify_rv1126b Failed !!!\n");
        return -1;
    }

    algoModelBase = std::move(inst_tmp);

    return 0;
}
#endif


