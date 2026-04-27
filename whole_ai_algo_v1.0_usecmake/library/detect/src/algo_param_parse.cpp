/****************************************************************************
 *文 件 名 称 : algo_param_parse.cpp
 *功 能 描 述 : 算法参数解析接口实现
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#include <fstream>
#include <string>

#include "algo_param_parse.h"
#include "json.hpp"

using json = nlohmann::json;


//---------------------------------------------------------------------------
/* 解析算法初始化参数 */
int parseStartCfg(const std::string &strCfg, ALGO_CNF_INFO_ST &AlgoCfg)
{
    try
    {
		json jsRoot = json::parse(strCfg, nullptr, false);
	    AlgoCfg.AlgoType = jsRoot["algoType"].get<int>();
		AlgoCfg.ImgW = jsRoot["imgW"].get<int>();
		AlgoCfg.ImgH = jsRoot["imgH"].get<int>();
		
		snprintf(AlgoCfg.ModelDir, sizeof(AlgoCfg.ModelDir), "%s", jsRoot["modelDir"].get<std::string>().c_str());
    }
    catch(std::exception &e)
    {
        LOGE("exception: %s\n", e.what());
        return -1;
    }

    return 0;
}

/* 获取算法处理类型 */
int getAlgoProcType(const ALGO_CNF_INFO_ST &AlgoCfg, unsigned int &AlgoProcType)
{
	switch(AlgoCfg.AlgoType)
    {
        case ALGO_TYPE_BOARD_TYPE:
		case ALGO_TYPE_FOREIGN_MATTER:		
		case ALGO_TYPE_LIVE_NOODLES:
		case ALGO_TYPE_NOZZLE_WRAP:
		case ALGO_TYPE_NOZZLE_NOODLES:
        {
            /* 算法处理类型：检测 */
            AlgoProcType |= ALGO_PROC_TYPE_DET;
            break;
        }
		
#if 0
		/* 预留接口 */
		case ALGO_TYPE_XXX_1:
        {
            /* 算法处理类型：检测 + 分类 */
            AlgoProcType |= ALGO_PROC_TYPE_DET;
            AlgoProcType |= ALGO_PROC_TYPE_CLS;
            break;
        }
		
		case ALGO_TYPE_XXX_2:
        {
            /* 算法处理类型：分类 */
            AlgoProcType |= ALGO_PROC_TYPE_CLS;
            break;
        }		
#endif
		default:
        {
            LOGE("AlgoType[%d] Not Support !!!\n", AlgoCfg.AlgoType);
            return -1;
        }
	}

	return 0;
}

/* 获取模型初始化参数 */
int getModelInitParam(const ALGO_CNF_INFO_ST &AlgoCfg, ModelInitParam &modelInitParam)
{
    LOGI("get Model Init Param\n");
    char ModelJsonPath[PATH_MAX_SIZE] = {0};
	
    modelInitParam.AlgoType = (AlgoType_EN)AlgoCfg.AlgoType;      /* 算法类型 */
	modelInitParam.ImgW = AlgoCfg.ImgW;                           /* 输入图像宽度 */
    modelInitParam.ImgH = AlgoCfg.ImgH;                           /* 输入图像高度 */

    /* 模型参数文件路径 */
    snprintf(ModelJsonPath, sizeof(ModelJsonPath), "%s/model.json", AlgoCfg.ModelDir);

    std::string strLabel;
    std::string strModel;
    std::string strModelType; 

    try
    {
        /* 解析 model.json */
        std::ifstream ifs;
        ifs.open(ModelJsonPath);
        if(!ifs.is_open())
        {
            LOGE("Open file %s failed !!!\n", ModelJsonPath);
            return -1;
        }

        json jsRoot = json::parse(ifs, nullptr, false);
        if(jsRoot.is_discarded())
        {
            LOGE("json::parse %s failed !!!\n", ModelJsonPath);
            ifs.close();
            return -1;
        }
        ifs.close();

        LOGI("model.json: %s\n", jsRoot.dump().c_str());
		
		if(!JSON_IS_NULL(jsRoot, "model"))
        {
            strModel = jsRoot["model"].get<std::string>();
        }
        else
        {
            LOGI("[%s] model is null !!!\n", ModelJsonPath);
        }

        if(!JSON_IS_NULL(jsRoot, "label"))
        {
            strLabel = jsRoot["label"].get<std::string>();
        }
        else
        {
            LOGI("[%s] label is null !!!\n", ModelJsonPath);
        }

        if(!JSON_IS_NULL(jsRoot, "model_type"))
        {
            strModelType = jsRoot["model_type"].get<std::string>();
        }
        else
        {
            LOGI("strModelType is null\n");
        }
    }
    catch(std::exception &e)
    {
        LOGE("exception:%s\n", e.what());
        return -1;
    }

    //设置检测算法类型(yolov8 or yolov11)
    snprintf(modelInitParam.ModelType, sizeof(modelInitParam.ModelType), "%s", strModelType.c_str());

    switch(modelInitParam.AlgoType)
    {
        /* 打印板类型检测 */
        case ALGO_TYPE_BOARD_TYPE:
        {
            /* 最大检测目标数目 */
            modelInitParam.DetectMaxNum = 8;
			
			/* 标签数目 */
            modelInitParam.LabelNum = 4;

            /* 非极大值抑制阈值*/
            modelInitParam.NmsThreshold  = 0.5;

            /* 置信度阈值 */
            modelInitParam.ConfThreshold = 0.6;

            /* 标签文件路径 */
            snprintf(modelInitParam.LabelPath, sizeof(modelInitParam.LabelPath), "%s/%s", AlgoCfg.ModelDir, strLabel.c_str());

            /* 模型文件路径 */
            snprintf(modelInitParam.ModelPath, sizeof(modelInitParam.ModelPath), "%s/%s", AlgoCfg.ModelDir, strModel.c_str());

            break;
        }		
		
        /* 异物检测 */
        case ALGO_TYPE_FOREIGN_MATTER:
        {
            /* 最大检测目标数目 */
            modelInitParam.DetectMaxNum = 64;

		   /* 标签数目 */
            modelInitParam.LabelNum = 5;

            /* 非极大值抑制阈值*/
			modelInitParam.NmsThreshold  = 0.5;

            /* 置信度阈值 */
            modelInitParam.ConfThreshold = 0.3;

            /* 标签文件路径 */
            snprintf(modelInitParam.LabelPath, sizeof(modelInitParam.LabelPath), "%s/%s", AlgoCfg.ModelDir, strLabel.c_str());

            /* 模型文件路径 */
            {
                snprintf(modelInitParam.ModelPath, sizeof(modelInitParam.ModelPath), "%s/%s", AlgoCfg.ModelDir, strModel.c_str());
            }

            break;
        }		

		/* 实况炒面检测 */
        case ALGO_TYPE_LIVE_NOODLES:
        {
			/* 最大检测目标数目 */
            modelInitParam.DetectMaxNum = 64;
			
			/* 标签数目 */
            modelInitParam.LabelNum = 2;

            /* 非极大值抑制阈值*/
            modelInitParam.NmsThreshold  = 0.5;

            /* 置信度阈值 */
            modelInitParam.ConfThreshold = 0.3;

            /* 标签文件路径 */
            snprintf(modelInitParam.LabelPath, sizeof(modelInitParam.LabelPath), "%s/%s", AlgoCfg.ModelDir, strLabel.c_str());

            /* 模型文件路径 */
            snprintf(modelInitParam.ModelPath, sizeof(modelInitParam.ModelPath), "%s/%s", AlgoCfg.ModelDir, strModel.c_str());

            break;
        }

		/* 喷嘴裹头检测 */
        case ALGO_TYPE_NOZZLE_WRAP:
        {
            /* 最大检测目标数目 */
            modelInitParam.DetectMaxNum = 8;
			
			/* 标签数目 */
            modelInitParam.LabelNum = 1;

            /* 非极大值抑制阈值*/
            modelInitParam.NmsThreshold  = 0.5;

            /* 置信度阈值 */
            modelInitParam.ConfThreshold = 0.6;

            /* 标签文件路径 */
            snprintf(modelInitParam.LabelPath, sizeof(modelInitParam.LabelPath), "%s/%s", AlgoCfg.ModelDir, strLabel.c_str());

            /* 模型文件路径 */
            snprintf(modelInitParam.ModelPath, sizeof(modelInitParam.ModelPath), "%s/%s", AlgoCfg.ModelDir, strModel.c_str());

            break;
        }

		/* 喷嘴炒面检测 */
        case ALGO_TYPE_NOZZLE_NOODLES:
        {
            /* 最大检测目标数目 */
            modelInitParam.DetectMaxNum = 64;
			
			/* 标签数目 */
            modelInitParam.LabelNum = 2;

            /* 非极大值抑制阈值*/
            modelInitParam.NmsThreshold  = 0.5;

            /* 置信度阈值 */
            modelInitParam.ConfThreshold = 0.6;

            /* 标签文件路径 */
            snprintf(modelInitParam.LabelPath, sizeof(modelInitParam.LabelPath), "%s/%s", AlgoCfg.ModelDir, strLabel.c_str());

            /* 模型文件路径 */
            snprintf(modelInitParam.ModelPath, sizeof(modelInitParam.ModelPath), "%s/%s", AlgoCfg.ModelDir, strModel.c_str());

            break;
        }

        default:
        {
            LOGE("AlgoType[%d] Not Support !!!\n", modelInitParam.AlgoType);
            return -1;
        }
    }
    
    LOGI("getModelInitParam Success !!!\n");
    return 0;
}
