/****************************************************************************
 *文 件 名 称 : algo_param_parse.h
 *功 能 描 述 : 算法参数解析定义
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_PARAM_PARSE_H__
#define __ALGO_PARAM_PARSE_H__

#include "algo_define.h"
#include "algo_platform.h"


/* 解析算法初始化参数 */
int parseStartCfg(const std::string &strCfg, ALGO_CNF_INFO_ST &AlgoCfg);

/* 获取算法处理类型 */
int getAlgoProcType(const ALGO_CNF_INFO_ST &AlgoCfg, unsigned int &AlgoProcType);

/* 获取模型初始化参数 */
int getModelInitParam(const ALGO_CNF_INFO_ST &AlgoCfg, ModelInitParam &modelInitParam);


#endif
