/****************************************************************************
 *文 件 名 称 : algo_platform_rockchip.cpp
 *功 能 描 述 : 硬件平台相关接口实现
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <sys/ioctl.h>

#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <set>

#include "im2d.hpp"
#include "algo_utils.h"
#include "algo_platform.h"
#include "algo_platform_rockchip.h"


//----------------------------------------------------------------------------
int _RgaInit(RGA_CONTEXT_ST *pRgaContext)
{
    c_RkRgaInit();

    if(pRgaContext->BufSize > 0)
    {
        pRgaContext->pBuf = (unsigned char *)malloc(pRgaContext->BufSize);
        if(nullptr == pRgaContext->pBuf)
        {
            LOGE("ResizeBuf malloc failed\n");
            return -1;
        }
    }

    return 0;
}

int _RgaDeInit(RGA_CONTEXT_ST *pRgaContext)
{
    c_RkRgaDeInit();

    if(pRgaContext->BufSize > 0 && pRgaContext->pBuf)
    {
        pRgaContext->BufSize = 0;
        free(pRgaContext->pBuf);
        pRgaContext->pBuf = nullptr;
    }

    return 0;
}

/* RGA 图像缩放 */
int FrameLetterBox(RGA_CONTEXT_ST *pSrcRgaContext, RGA_CONTEXT_ST *pDstRgaContext)
{
    float src_w = (float)pSrcRgaContext->Width;
    float src_h = (float)pSrcRgaContext->Height;
    float dst_w = (float)pDstRgaContext->Width;
    float dst_h = (float)pDstRgaContext->Height;

    float r_w = dst_w / src_w;
    float r_h = dst_h / src_h;
    float r = std::min(r_w, r_h);          //scale
    float unpad_w = std::round(src_w * r); 
    float unpad_h = std::round(src_h * r); 
    float dw = (dst_w - unpad_w) / 2;      // x_pad
    float dh = (dst_h - unpad_h) / 2;      // y_pad
    int xoff = (int)(std::round(dw - 0.1));
    int yoff = (int)(std::round(dh - 0.1));

    int up_w, up_h;
    up_w = (int)unpad_w;
    up_h = (int)unpad_h;

    //printf("Letter result: (ratio[%.3f], xoff[%d], yoff[%d], up_w[%d], up_h[%d])\n", r, xoff, yoff, up_w, up_h);

    int ret = 0;
	
    rga_info_t RgaSrc;
    memset(&RgaSrc, 0, sizeof(rga_info_t));
    RgaSrc.mmuFlag = 1;
    if(pSrcRgaContext->Fd > 0)
    {
        RgaSrc.fd = pSrcRgaContext->Fd;
    }
    else
    {
        RgaSrc.fd = -1;
        RgaSrc.virAddr = pSrcRgaContext->pBuf;
    }
	
    rga_info_t RgaDst;
    memset(&RgaDst, 0, sizeof(rga_info_t));
    RgaDst.mmuFlag = 1;
    if(pDstRgaContext->Fd > 0)
    {
        RgaDst.fd = pDstRgaContext->Fd;
    }
    else
    {
        RgaDst.fd = -1;
        RgaDst.virAddr = pDstRgaContext->pBuf;
    }

    rga_set_rect(&(RgaSrc.rect), 0, 0, pSrcRgaContext->Width, pSrcRgaContext->Height,
                 pSrcRgaContext->Width, pSrcRgaContext->Height, pSrcRgaContext->rgaFormat);
				 
    rga_set_rect(&(RgaDst.rect), xoff, yoff, up_w, up_h,
                 pDstRgaContext->Width, pDstRgaContext->Height, pDstRgaContext->rgaFormat);

    ret = c_RkRgaBlit(&RgaSrc, &RgaDst, nullptr);
    if(ret)
    {
        LOGE("Resize Letter c_RkRgaBlit error:%s\n", strerror(errno));
        return -1;
    }

    return 0;
}

/* 自定义图像格式映射为RK图像格式 */
RgaSURF_FORMAT ConvertImageType(ImageType eImgType)
{
    RgaSURF_FORMAT eFormat = RK_FORMAT_UNKNOWN;
    
    switch(eImgType)
    {
        case IMAGE_RGB24:
            eFormat = RK_FORMAT_RGB_888;
            break;
        case IMAGE_GRAY:
            eFormat = RK_FORMAT_YCbCr_400;
            break;
        case IMAGE_BGR24:
            eFormat = RK_FORMAT_BGR_888;
            break;
        case IMAGE_I420:
            eFormat = RK_FORMAT_YCbCr_420_P;
            break;
        case IMAGE_NV12:
            eFormat = RK_FORMAT_YCbCr_420_SP;
            break;
        case IMAGE_NV21:
            eFormat = RK_FORMAT_YCrCb_420_SP;
            break;
        default:
        {
            LOGE("eImgType[%d] Not Support !!!\n", eImgType);
            break;
        }
    }
    
    return eFormat;
}

//-------------------------------------------------------------------------
inline static int clamp(float val, int min, int max)
{
    return val > min ? (val < max ? val : max) : min;
}

inline static int32_t __clip(float val, float min, float max)
{
    float f = val <= min ? min : (val >= max ? max : val);
    return f;
}

static int8_t qnt_f32_to_affine_int8(float f32, int32_t zp, float scale)
{
    float dst_val = (f32 / scale) + zp;
    int8_t res = (int8_t)__clip(dst_val, -128, 127);
    return res;
}

static float deqnt_affine_to_f32_int8(int8_t qnt, int32_t zp, float scale) 
{ 
	return ((float)qnt - (float)zp) * scale; 
}

static void compute_dfl(float *tensor, int dfl_len, float *box)
{
    for (int b=0; b<4; b++)
    {
        float exp_t[dfl_len];
        float exp_sum = 0;
        float acc_sum = 0;
        for (int i = 0; i < dfl_len; i++)
		{
            exp_t[i] = exp(tensor[i + b * dfl_len]);
            exp_sum += exp_t[i];
        }
        
        for (int i = 0; i< dfl_len; i++)
        {
            acc_sum += exp_t[i]/exp_sum * i;
        }
        box[b] = acc_sum;
    }
}

/* IOU */
static float calculate_overlap(float xmin0, float ymin0, float xmax0, float ymax0, float xmin1, float ymin1, float xmax1, float ymax1)
{
    float w = fmax(0.f, fmin(xmax0, xmax1) - fmax(xmin0, xmin1) + 1.0);
    float h = fmax(0.f, fmin(ymax0, ymax1) - fmax(ymin0, ymin1) + 1.0);
    float i = w * h;
    float u = (xmax0 - xmin0 + 1.0) * (ymax0 - ymin0 + 1.0) + (xmax1 - xmin1 + 1.0) * (ymax1 - ymin1 + 1.0) - i;
    return u <= 0.f ? 0.f : (i / u);
}

/* 快速排序：降序 */
static int quick_sort_indice_inverse(std::vector<float> &input, int left, int right, std::vector<int> &indices)
{
    if (left >= right) 
	{
		return left;
	}

    if (input.empty() || indices.empty()) 
	{
        throw std::invalid_argument("Input vectors must not be empty.");
    }

    int n = static_cast<int>(input.size());
    if (left < 0 || right >= n || left >= n || right < 0) 
	{
        throw std::out_of_range("Invalid index range: [" + std::to_string(left) + ", " + std::to_string(right) + "]");
    }

    float key = input[left];
    int key_index = indices[left];
    int low = left, high = right;

    while (low < high) 
	{
        while ((low < high) && (input[high] <= key)) 
		{
			high--;
		}
		
        input[low] = input[high];
        indices[low] = indices[high];

        while ((low < high) && (input[low] >= key))
		{			
			low++;
		}
		
        input[high] = input[low];
        indices[high] = indices[low];
    }

    input[low] = key;
    indices[low] = key_index;

    quick_sort_indice_inverse(input, left, low - 1, indices);
    quick_sort_indice_inverse(input, low + 1, right, indices);

    return low;
}

/* NMS */
static int nms(int validCount, std::vector<float> &outputLocations, std::vector<int> classIds, std::vector<int> &order, int filterId, float threshold)
{
    /* 标记 order 数组中的索引为 -1 */
    for (int i = 0; i < validCount; ++i)
    {
        int n = order[i];
        if (n == -1 || classIds[n] != filterId)
        {
            continue;
        }
		
        for (int j = i + 1; j < validCount; ++j)
        {
            int m = order[j];
            if (m == -1 || classIds[m] != filterId)
            {
                continue;
            }
            float xmin0 = outputLocations[n * 4 + 0];
            float ymin0 = outputLocations[n * 4 + 1];
            float xmax0 = outputLocations[n * 4 + 0] + outputLocations[n * 4 + 2];
            float ymax0 = outputLocations[n * 4 + 1] + outputLocations[n * 4 + 3];

            float xmin1 = outputLocations[m * 4 + 0];
            float ymin1 = outputLocations[m * 4 + 1];
            float xmax1 = outputLocations[m * 4 + 0] + outputLocations[m * 4 + 2];
            float ymax1 = outputLocations[m * 4 + 1] + outputLocations[m * 4 + 3];

            float iou = calculate_overlap(xmin0, ymin0, xmax0, ymax0, xmin1, ymin1, xmax1, ymax1);

            if (iou > threshold)
            {
                order[j] = -1;
            }
        }
    }
    return 0;
}

/* 推理输出 */
int GetDetOutput_int8(int8_t *box_tensor, int32_t box_zp, float box_scale,
                      int8_t *score_tensor, int32_t score_zp, float score_scale,
                      int8_t *score_sum_tensor, int32_t score_sum_zp, float score_sum_scale,
                      int grid_h, int grid_w, int stride, int dfl_len,
                      std::vector<float> &boxes, std::vector<float> &objProbs, 
                      std::vector<int> &classId, float threshold, unsigned int LabelNum)
{
    int validCount = 0;
    int grid_len = grid_h * grid_w;
	
    int8_t score_thres_i8 = qnt_f32_to_affine_int8(threshold, score_zp, score_scale);
    int8_t score_sum_thres_i8 = qnt_f32_to_affine_int8(threshold, score_sum_zp, score_sum_scale);

    for (int i = 0; i < grid_h; i++)
    {
        for (int j = 0; j < grid_w; j++)
        {
            int offset = i * grid_w + j;
            int max_class_id = -1;

            // score sum 快速过滤
            if (score_sum_tensor != nullptr)
			{
                if (score_sum_tensor[offset] < score_sum_thres_i8)
                {
                    continue;
                }
            }

            /* 提取目标最大置信度、对应的类别Id */
			int8_t max_score = -score_zp;
            for (unsigned int clsId = 0; clsId < LabelNum; clsId++)
			{
				if ((score_tensor[offset] > score_thres_i8) && (score_tensor[offset] > max_score))
                {
                    max_score = score_tensor[offset];
                    max_class_id = clsId;
                }
				offset += grid_len;
            }

            // compute box
            if (max_score > score_thres_i8)
            {
                offset = i * grid_w + j;
                float box[4];
                float before_dfl[dfl_len * 4];
                for (int k = 0; k < dfl_len * 4; k++)
                {
					before_dfl[k] = deqnt_affine_to_f32_int8(box_tensor[offset], box_zp, box_scale);
                    offset += grid_len;
                }
				
				/* dfl loss */
                compute_dfl(before_dfl, dfl_len, box);

                float x1 = 0, y1 = 0, x2 = 0, y2 = 0, w = 0, h = 0;
                x1 = (-box[0] + j + 0.5) * stride;
                y1 = (-box[1] + i + 0.5) * stride;
                x2 = (box[2] + j + 0.5) * stride;
                y2 = (box[3] + i + 0.5) * stride;
                w = x2 - x1;
                h = y2 - y1;
				
				/* 坐标、 置信度、 类别id */
                boxes.push_back(x1);
                boxes.push_back(y1);
                boxes.push_back(w);
                boxes.push_back(h);
                objProbs.push_back(deqnt_affine_to_f32_int8(max_score, score_zp, score_scale));
                classId.push_back(max_class_id);
                validCount ++;
            }
        }
    }
	
    return validCount;
}

/* yolov8 检测后处理 */
int DetPostProcess_yolov8(std::vector<float> &vecFilterBox, std::vector<ObjInfo> &vecObjInfo, 
						  std::vector<float> &vecObjProbs, std::vector<int> &vecClassId, int validCount,
						  int ImgW, int ImgH, int ModelW, int ModelH, int DetectMaxNum, float NmsThreshold)
{
    float ScaleWidth = (float)ModelW / ImgW;
    float ScaleHeight = (float)ModelH / ImgH;
    float scale = std::min(ScaleWidth, ScaleHeight); // scale
	
	float unpad_w = std::round(ImgW * scale); 
    float unpad_h = std::round(ImgH * scale);
    float pad_w = ((float)ModelW - unpad_w) / 2;    // x_pad
    float pad_h = ((float)ModelH - unpad_h) / 2;    // y_pad	
	
	/* sort */
	std::vector<int> vecIndex;
    for (int i = 0; i < validCount; i++)
    {
        vecIndex.push_back(i);
    }
	quick_sort_indice_inverse(vecObjProbs, 0, validCount - 1, vecIndex);
	
	/* nms */
	std::set<int> class_set(std::begin(vecClassId), std::end(vecClassId));
    for (auto cls : class_set)
    {
        nms(validCount, vecFilterBox, vecClassId, vecIndex, cls, NmsThreshold);
    }	
	
    /* 过滤无效检测结果 */
	int valid_cnt = 0;
	ObjInfo tObjInfo = {0};
    for(int Idx = 0; Idx < validCount; Idx++)
    {
        if (vecIndex[Idx] == -1 || valid_cnt >= DetectMaxNum)
        {
            continue;
        }
        int n = vecIndex[Idx];
		
		float x1 = vecFilterBox[n * 4 + 0] - pad_w;
		float y1 = vecFilterBox[n * 4 + 1] - pad_h;
		float x2 = x1 + vecFilterBox[n * 4 + 2];
		float y2 = y1 + vecFilterBox[n * 4 + 3];
		int id = vecClassId[n];
		float prop = vecObjProbs[Idx];
		
		tObjInfo.tRectBox.Left_TopX = (int)(clamp(x1, 0, ModelW) / scale);
		tObjInfo.tRectBox.Left_TopY = (int)(clamp(y1, 0, ModelH) / scale);
		tObjInfo.tRectBox.Right_BottomX = (int)(clamp(x2, 0, ModelW) / scale);
		tObjInfo.tRectBox.Right_BottomY = (int)(clamp(y2, 0, ModelH) / scale);
		tObjInfo.Prop = prop;
		tObjInfo.Cls = id;
		
        /* 确保目标宽高不为0 */
        if(tObjInfo.tRectBox.Left_TopX == tObjInfo.tRectBox.Right_BottomX 
            || tObjInfo.tRectBox.Left_TopY == tObjInfo.tRectBox.Right_BottomY)
        {
            continue;
        }

		vecObjInfo.push_back(tObjInfo);
		valid_cnt++ ;
    }

    return 0;
}

/* yolov11 检测后处理 */
int DetPostProcess_yolov11(std::vector<ObjInfo> &vecObjInfoIn, std::vector<ObjInfo> &vecObjInfoOut,
             int ImgW, int ImgH, int ModelW, int ModelH, int DetectMaxNum, float NmsThreshold)
{
	return 0;
}

//-------------------------------------------------------------------------------------
/* 创建检测模型实例化对象 */
int CreateModelDetectInstance(std::unique_ptr<AlgoModelBase> &algoModelBase)
{
    int Ret = 0;
#if defined(_PLATFORM_rv1126b)
    Ret = CreateModelDetectInstance_rv1126b(algoModelBase);
#endif
    return Ret;
}


/****************************************************************************************/
/************************************** 预留分类接口 **************************************/
/****************************************************************************************/
#if 0
/* 创建分类模型实例化对象 */
int CreateModelClassifyInstance(std::unique_ptr<AlgoModelBase> &algoModelBase)
{
    int Ret = 0;
#if defined(_PLATFORM_rv1126b)
    Ret = CreateModelClassifyInstance_rv1126b(algoModelBase);
#endif
    return Ret;
}

#endif


