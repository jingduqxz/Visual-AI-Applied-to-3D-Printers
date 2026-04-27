/****************************************************************************
 *文 件 名 称 : algo_platform_rockchip.h
 *功 能 描 述 : rockchip平台公共接口头文件
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_PLATFORM_ROCKCHIP_H__
#define __ALGO_PLATFORM_ROCKCHIP_H__

#include <memory>
#include <string>
#include <vector>

#include "algo_platform.h"
#include "RgaApi.h"


//---------------------------------------------------------------------------
/* RGA 图像信息 */
typedef struct RgaContext
{
    int Width; 
    int Height;
	int BufSize;
	int rgaFormat;
	
    unsigned char *pBuf; 
    int Fd;
}RGA_CONTEXT_ST;


/* RGA相关接口 */
int _RgaInit(RGA_CONTEXT_ST *pRgaContext);
int _RgaDeInit(RGA_CONTEXT_ST *pRgaContext);
int FrameLetterBox(RGA_CONTEXT_ST *pSrcRgaContext, RGA_CONTEXT_ST *pDstRgaContext);
RgaSURF_FORMAT ConvertImageType(ImageType eImgType);


/* post process */
int GetDetOutput_int8(int8_t *box_tensor, int32_t box_zp, float box_scale,
                      int8_t *score_tensor, int32_t score_zp, float score_scale,
                      int8_t *score_sum_tensor, int32_t score_sum_zp, float score_sum_scale,
                      int grid_h, int grid_w, int stride, int dfl_len,
                      std::vector<float> &boxes, std::vector<float> &objProbs, 
                      std::vector<int> &classId, float threshold, unsigned int LabelNum);
					  
					  
/* yolov8 检测后处理 */
int DetPostProcess_yolov8(std::vector<float> &vecFilterBox, std::vector<ObjInfo> &vecObjInfo, 
				std::vector<float> &vecObjProbs, std::vector<int> &vecClassId, int validCount,
				int ImgW, int ImgH, int ModelW, int ModelH, int DetectMaxNum, float NmsThreshold);
						  

/* yolov11 检测后处理 */
int DetPostProcess_yolov11(std::vector<ObjInfo> &vecObjInfoIn, 
			std::vector<ObjInfo> &vecObjInfoOut,
            int ImgW, int ImgH, int ModelW, int ModelH, int DetectMaxNum, float NmsThreshold);


#if defined(_PLATFORM_rv1126b)
int CreateModelDetectInstance_rv1126b(std::unique_ptr<AlgoModelBase> &algoModelBase);
//int CreateModelClassifyInstance_rv1126b(std::unique_ptr<AlgoModelBase> &algoModelBase);
#endif

#endif  /* #ifndef __ALGO_PLATFORM_ROCKCHIP_H__ */
