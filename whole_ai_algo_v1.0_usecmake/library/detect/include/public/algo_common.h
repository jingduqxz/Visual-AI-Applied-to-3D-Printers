/****************************************************************************
 *文 件 名 称 : algo_common.h
 *功 能 描 述 : 算法相关公共类型定义
 *版       本 : V1.0
 *日       期 : 2025-10-31
 *作       者 : sunchengjian 
 *修 改 历 史 :
*****************************************************************************/
#ifndef __ALGO_COMMON_H__
#define __ALGO_COMMON_H__

#include <cstdint>    // uint8_t, uint64_t
#include <cstddef>    // NULL
#include <cstdio>     // printf (你在用LOGE/LOGI宏)
#include <cstdlib>    // malloc, free
#include <cstring>    // strcpy, memcpy



#ifndef __LOGE__
#define __LOGE__
#define LOGE(format, ...) printf("[%s:%d]: " format, __FUNCTION__, __LINE__, ##__VA_ARGS__)
#endif

#ifndef __LOGI__
#define __LOGI__
#define LOGI(format, ...) printf("[%s:%d]: " format, __FUNCTION__, __LINE__, ##__VA_ARGS__)
#endif

#define JSON_IS_NULL(json_obj, field_name) ( !((json_obj).contains(field_name)) || ((json_obj)[field_name].is_null()) )

/* 路径最大字符数 */
#define PATH_MAX_SIZE         (512)

/* 单个类别最大字符长度 */
#define OBJ_NAME_MAX_SIZE     (64)


//-------------------------------------------------------------------------
/* 算法处理类型 */
#define ALGO_PROC_TYPE_DET            (1 << 0)        /* 检测 */
#define ALGO_PROC_TYPE_CLS            (1 << 1)        /* 分类 */

/* 算法类型 */
typedef enum
{
	ALGO_TYPE_BOARD_TYPE = 1,         /* 打印板类型检测 */
    ALGO_TYPE_FOREIGN_MATTER = 2,     /* 异物检测 */
	ALGO_TYPE_LIVE_NOODLES = 3,       /* 实况炒面检测 */
	ALGO_TYPE_NOZZLE_WRAP = 4,        /* 喷嘴裹头检测 */
	ALGO_TYPE_NOZZLE_NOODLES = 5,     /* 喷嘴炒面检测 */

    ALGO_TYPE_MAX
}AlgoType_EN;

/* (旋转)矩形框坐标 */
typedef struct
{
    int Flag;              /* 0表示矩形框，1表示旋转框 */
    int Left_TopX;         /* 矩形框表示左上角横坐标，旋转框表示中心点横坐标 */
    int Right_BottomX;     /* 矩形框表示右下角横坐标，旋转框表示长边 */
    int Left_TopY;         /* 矩形框表示左上角纵坐标，旋转框表示中心点纵坐标 */
    int Right_BottomY;     /* 矩形框表示右下角纵坐标，旋转框表示短边 */
    float RotAngle;        /* 旋转框角度 */
}RectBox;

/* 目标检测信息*/
typedef struct
{
    unsigned long long FrameId;
	
    float Prop;                                /* 置信度 */
    char LabelName[OBJ_NAME_MAX_SIZE];         /* 检测标签 */
    RectBox tRectBox;                          /* 矩形框 */
}DetectInfo;

/* DRM 相关参数 */
typedef struct DrmContext
{
    int drmFd;
    int drmHandle;
    int drmBufFd;
    int drmSize;
    unsigned char *pDrmBuf;
}DRM_CONTEXT;


/* 输入到算法的图像类型（自定义） */
typedef enum 
{
    IMAGE_UNKNOWN = 0,
	
    IMAGE_RGB24,     /* RGB888 */
	IMAGE_BGR24,     /* BGR888 */
    IMAGE_RGBA32,    /* RGBA8888 */	
	
    IMAGE_I420,
	IMAGE_NV21, 
    IMAGE_NV12,
	IMAGE_YUYV,	
	IMAGE_GRAY,
	
	IMAGE_TYPE_MAX  
}ImageType;


/* 图像数据 */
typedef struct
{
    unsigned int Width;         /* 图像宽度 */
    unsigned int Height;        /* 图像高度 */
	
    unsigned int WStride;       /* 图像行跨度 */
    unsigned int HStride;       /* 图像列跨度 */
	
    void *pVirBuffer;    /* 虚拟地址 */
    void *pPhyBuffer;    /* 物理地址 */
}Plane;

/* 封装图像(输入到算法的图像格式) */
typedef struct
{
    ImageType ImgType;     /* 图像类型 */
	
    //如果为YUV交织模式：
    //      atPlane[0]:存放交织数据
    //      atPlane[1,2,3]为0,无效
    
    //如果为YUV Plane模式：
    //      atPlane[0]:存放Y数据
    //      atPlane[1]:存放U数据
    //      atPlane[2]:存放V数据
    //      atPlane[3]为0,无效
    
    //如果为Y Plane UV交织存放模式：
    //      atPlane[0]:存放Y数据
    //      atPlane[1]:存放交织的UV数据
    //      atPlane[2,3]为0,无效
	
    //如果为RGB + 阿尔法通道模式：
    //      atPlane[0]:存放R数据
    //      atPlane[1]:存放G数据
    //      atPlane[2]:存放B数据
    //      atPlane[3]:存放阿尔法通道数据
    
    //如果为RGB通道模式：
    //      atPlane[0]:存放RGB数据
    //      atPlane[1,2,3]为0,无效
	
    Plane atPlane[4];    /* 图像数据 */	
    void *pImgBuffer;   /* 图像缓冲区 */
    int ImgFd;          /* 图像缓冲区文件描述符 */
}WrapImage;


/* 带时间戳与帧Id的图像 */
typedef struct
{
    unsigned long long TimeStamp;       /* 时间戳 */
	unsigned long long FrameId;         /* 帧Id */
    uint8_t VideoId;                    /*图像源Id*/
    WrapImage WrapImg;                  /* 图像 */
}FrameImg;


#endif
