/****************************************************************************
 *文 件 名 称 : algo_utils.cpp
 *功 能 描 述 : 算法相关工具函数实现
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>

#include <iostream>
#include <fstream>
#include <exception>

#include "algo_utils.h"


//------------------------------------------------------------------------------
/* 获取毫秒时间戳 */
long long GetMillisecondTimeStamp()
{
    struct timeval curTv;
    int ret = gettimeofday(&curTv, NULL);
	if (0 != ret)
	{
		return -1;
	}

    //return ((long long)curTv.tv_sec * 1000) + ((long long)curTv.tv_usec / 1000);
	return static_cast<long long>(curTv.tv_sec) * 1000LL + static_cast<long long>(curTv.tv_usec) / 1000;
}

/* 检查文件是否存在 */
bool IsFileExist(const char *pFile)
{
    if(0 != access(pFile, 0))
    {
        return false;
    }
    return true;
}

/* 加载检测标签数据 */
int LoadLabelName(char *pLablePath, char (*pLables)[OBJ_NAME_MAX_SIZE], int LabMaxNum, int LabMaxSize)
{
    FILE *pFile = nullptr;
    int ch = 0;
    int LabNum = 0;
    int LabLen = 0;

    pFile = fopen(pLablePath, "r");
    if(nullptr == pFile)
    {
        LOGE("Open file %s failed !!!\n", pLablePath);
        return -1;
    }

    memset(pLables, 0, LabMaxNum * LabMaxSize);
    while(LabNum < LabMaxNum)
    {
        while((ch = fgetc(pFile)) != '\n' && ch != EOF)
        {
            if(ch == '\r')
            {
                continue;
            }
            pLables[LabNum][LabLen] = (char)ch;
            LabLen ++;
            if(LabMaxSize == LabLen)
            {
                printf("Lable exceed max len failed.\n");
                break;
            }
        }
        pLables[LabNum][LabLen] = '\0';

        printf("Read label name: %s\n", pLables[LabNum]);
        LabLen = 0;
        LabNum++;
    }

    if(pFile)
    {
        fclose(pFile);
        pFile = nullptr;
    }
    return 0;
}

/* 加载模型数据 */
unsigned char *LoadModel(const char *pModelPath, int *pModelSize)
{
    int Ret = 0;
    int Size = 0;
    FILE *fp = nullptr;
    unsigned char *pModelData = nullptr;

    fp = fopen(pModelPath, "rb");
    if(nullptr == fp)
    {
        LOGE("Open file %s failed !!!\n", pModelPath);
        return nullptr;
    }

    /* 获取模型大小 */
    fseek(fp, 0, SEEK_END);
    Size = ftell(fp);

    Ret = fseek(fp, 0, SEEK_SET);
    if(Ret != 0)
    {
        LOGE("fseek SEEK_SET failed !!!\n");
        fclose(fp);
        return nullptr;
    }

    pModelData = (unsigned char *)malloc(Size);
    if(nullptr == pModelData)
    {
        LOGE("Model data buffer malloc failed !!!\n");
        fclose(fp);
        return nullptr;
    }

    Ret = (int)fread(pModelData, 1, Size, fp);
    if(Ret != Size)
    {
        LOGE("Model data fread failed !!!\n");
        fclose(fp);
        free(pModelData);
        return nullptr;
    }

    fclose(fp);

    *pModelSize = Size;
    return pModelData;
}

/* 获取分类标签数目 */
int GetClassObjLabelNum(const char *pClassObjLabelPath, int &pClassObjLabelNum)
{
    try
    {
        FILE* pFile = nullptr;
        pFile = fopen(pClassObjLabelPath, "r");
        if (pFile == nullptr) {
            LOGE("Open file %s failed !!!\n", pClassObjLabelPath);
            return -1;
        }

        int lines = 0;
        int ch;
        while ((ch = fgetc(pFile)) != EOF) {
            if (ch == '\n') {
                lines++;
            }
        }

        if (lines > 0) {
            fseek(pFile, -1, SEEK_END);
            if (fgetc(pFile) != '\n') {
                lines++;
            }
        }

        fclose(pFile);
        pClassObjLabelNum = lines;


    }
    catch(std::exception &e)
    {
        LOGE("exception:%s\n", e.what());
        return -1;
    }

    return 0;
}
