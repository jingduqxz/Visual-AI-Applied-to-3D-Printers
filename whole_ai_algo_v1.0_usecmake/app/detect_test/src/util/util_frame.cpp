#include <stdio.h>   
#include <stdlib.h>
#include <unistd.h>                    
#include <memory>        
#include <exception>

#include <errno.h>
#include <fcntl.h>
#include <sys/ioctl.h>        
#include <sys/mman.h>

#if defined(_PLATFORM_rv1126b)
#include "xf86drm.h"
#include "RgaApi.h"
#endif
#include "util_frame.h"

extern int collect_speed;

extern int puase_or_continue;

//std::queue<cv::Mat> queue_usbvideo;  
std::vector<std::pair<uint32_t,cv::Mat>> buffers_usbvideo[2];         // 双缓冲区
std::atomic<int> current_write_usbvideo{0}; // 当前写入的缓冲区索引
std::atomic<int> current_read_usbvideo{0};  // 当前读取的缓冲区索引

extern bool test_stop_case;
//-------------------------------------------------------------------------------
/* 图像类型映射转换 */
ImageType ConvertImgType(int ImgType)
{
    /* 自定义枚举类型 */
	ImageType eImgType = IMAGE_UNKNOWN;

    switch (ImgType)
    {
        case 0:
        {
            eImgType = IMAGE_BGR24;
            break;
        }

        case 1:
        {
            eImgType = IMAGE_RGB24;
            break;
        }
		
		case 2:
        {
            eImgType = IMAGE_I420;
            break;
        }
		
        case 3:
        {
            eImgType = IMAGE_NV12;
            break;
        }

		case 4:
        {
            eImgType = IMAGE_NV21;
            break;
        }

        default:
        {
            LOGE("ImgType[%d] Not Support !!!\n", ImgType);
            break;
        }
    }

    return eImgType;
}

#if defined(_PLATFORM_rv1126b)
static int _DrmDeinit(DRM_CONTEXT *pDrmContext)
{	
	int ret = -1;
    struct drm_mode_destroy_dumb stDrmDestory = {0};

    if(nullptr == pDrmContext)
    {
        LOGE("Drm context is nullptr\n");
        return -1;
    }

    if((nullptr != pDrmContext->pDrmBuf) && (pDrmContext->drmSize > 0))
    {
        munmap(pDrmContext->pDrmBuf, pDrmContext->drmSize);
    }

    if(pDrmContext->drmFd > 0)
    {
        if(pDrmContext->drmHandle > 0)
        {
            stDrmDestory.handle = pDrmContext->drmHandle;
            ret = drmIoctl(pDrmContext->drmFd, DRM_IOCTL_MODE_DESTROY_DUMB, &stDrmDestory);
            if(0 != ret)
            {
                LOGE("Failed to destory drm ret:%d, error=%s\n", ret, strerror(errno));
            }
            pDrmContext->drmHandle = -1;

            if(pDrmContext->drmBufFd > 0)
            {
                close(pDrmContext->drmBufFd);
                pDrmContext->drmBufFd = -1;
            }
        }
        close(pDrmContext->drmFd);
        pDrmContext->drmFd = -1;
    }

    return 0;
}

static int _DrmInit(DRM_CONTEXT *pDrmContext, int width, int height, int bpp)
{
    int ret = -1;
    const char *pCard = "/dev/dri/card0";
    struct drm_mode_create_dumb stDrmCreate = {0};
    struct drm_prime_handle stDrmHandle = {0};
    struct drm_mode_map_dumb stDrmMap = {0};
	
	memset(pDrmContext, 0, sizeof(DRM_CONTEXT));
    pDrmContext->drmFd = -1;
    pDrmContext->drmBufFd = -1;
    pDrmContext->drmHandle = -1;
	pDrmContext->pDrmBuf = nullptr;

    pDrmContext->drmFd = open(pCard, O_RDWR);
    if(pDrmContext->drmFd < 0)
    {
        LOGE("failed to open %s\n", pCard);
        return -1;
    }

    /* 获取handle和size */
    stDrmCreate.width = width;
    stDrmCreate.height = height;
    stDrmCreate.bpp = bpp;
    ret = drmIoctl(pDrmContext->drmFd, DRM_IOCTL_MODE_CREATE_DUMB, &stDrmCreate);
    if(0 != ret)
    {
        LOGE("Failed to create dumb buffer: %s\n", strerror(errno));
        goto drmDestory;
    }
    pDrmContext->drmHandle = (int)stDrmCreate.handle;
    pDrmContext->drmSize = (int)stDrmCreate.size;
    //printf("DrmInit width=%d, height=%d, bpp=%d, handle=%d, dize=%llu\n",
    //       stDrmCreate.width, stDrmCreate.height, stDrmCreate.bpp, stDrmCreate.handle, stDrmCreate.size);

    /* 获取BufFd */
    stDrmHandle.handle = stDrmCreate.handle;
    stDrmHandle.flags = 0;
    ret = drmIoctl(pDrmContext->drmFd, DRM_IOCTL_PRIME_HANDLE_TO_FD, &stDrmHandle);
    if(0 != ret)
    {
        LOGE("Drm handle:%d to get drmBufFd failed ret=%d, err=%s\n", stDrmHandle.handle, ret, strerror(errno));
        goto drmDestory;
    }
    pDrmContext->drmBufFd = stDrmHandle.fd;

    /* 获取虚拟地址 */
    stDrmMap.handle = stDrmCreate.handle;
    ret = drmIoctl(pDrmContext->drmFd, DRM_IOCTL_MODE_MAP_DUMB, &stDrmMap);
    if(0 != ret)
    {
        LOGE("Failed to create map dumb:%s\n", strerror(errno));
        goto drmDestory;
    }

    pDrmContext->pDrmBuf = (unsigned char *)mmap(0, stDrmCreate.size, PROT_READ | PROT_WRITE, MAP_SHARED, pDrmContext->drmFd, stDrmMap.offset);
    if(MAP_FAILED == pDrmContext->pDrmBuf)
    {
        LOGE("Failed to mmap buffer: %s\n", strerror(errno));
        goto drmDestory;
    }
    return 0;

drmDestory:
    if(0 != _DrmDeinit(pDrmContext))
    {
        LOGE("_DrmDeinit drm Failed ret:%d\n", ret);
    }
    return -1;
}
#endif


/* 创建图像缓存 */
int CreateImage(const FrameReaderIn &ParamReaderIn, WrapImage *pWrapImg)
{	
	memset(pWrapImg, 0, sizeof(WrapImage));
	/* 是否通过物理地址预先分配图像缓存空间 */
	bool bNeedPhyAddr = false;  

    if(IMAGE_I420 == ParamReaderIn.ImgType || IMAGE_NV12 == ParamReaderIn.ImgType || IMAGE_NV21 == ParamReaderIn.ImgType)
    {
		unsigned int ImgSize = ParamReaderIn.ImgW * ParamReaderIn.ImgH * 3 / 2;
		
		size_t y_size = ParamReaderIn.ImgW * ParamReaderIn.ImgH;
		size_t u_size = y_size / 4;
		//size_t v_size = y_size / 4;
		
        if(bNeedPhyAddr)
        {
#if defined(_PLATFORM_rv1126b)
            DRM_CONTEXT *pDrmContext =(DRM_CONTEXT *)malloc(sizeof(DRM_CONTEXT));
            if(nullptr == pDrmContext)
            {
                LOGE("new DRM_CONTEXT Failed !!!\n");
                return -1;
            }

			if(0 != _DrmInit(pDrmContext, ParamReaderIn.ImgW, ParamReaderIn.ImgH, 8 * 3 / 2))
            {
                LOGE("_DrmInit Failed !!!\n");
				free(pDrmContext);
				pDrmContext = nullptr;				
                return -1;
            }

            void *pVirBuff = (void *)pDrmContext->pDrmBuf;

            pWrapImg->ImgType = ParamReaderIn.ImgType;
            pWrapImg->pImgBuffer = (void *)pDrmContext;
            pWrapImg->ImgFd = pDrmContext->drmBufFd;
            pWrapImg->atPlane[0].Width = ParamReaderIn.ImgW;
            pWrapImg->atPlane[0].Height = ParamReaderIn.ImgH;
            pWrapImg->atPlane[0].WStride = ParamReaderIn.ImgW;
            pWrapImg->atPlane[0].HStride = ParamReaderIn.ImgH;
            pWrapImg->atPlane[0].pVirBuffer = pVirBuff;
            pWrapImg->atPlane[0].pPhyBuffer = nullptr;

            if(IMAGE_I420 == ParamReaderIn.ImgType)
            {
                pWrapImg->atPlane[1].Width = ParamReaderIn.ImgW >> 1;
                pWrapImg->atPlane[1].Height = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[1].WStride = ParamReaderIn.ImgW >> 1;
                pWrapImg->atPlane[1].HStride = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[1].pVirBuffer = (void *)((unsigned char *)pVirBuff + y_size);
                pWrapImg->atPlane[1].pPhyBuffer = nullptr;

                pWrapImg->atPlane[2].Width = ParamReaderIn.ImgW >> 1;
                pWrapImg->atPlane[2].Height = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[2].WStride = ParamReaderIn.ImgW >> 1;
                pWrapImg->atPlane[2].HStride = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[2].pVirBuffer = (void *)((unsigned char *)pVirBuff +  y_size + u_size);
                pWrapImg->atPlane[2].pPhyBuffer = nullptr;
            }
            else
            {
                pWrapImg->atPlane[1].Width = ParamReaderIn.ImgW;
                pWrapImg->atPlane[1].Height = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[1].WStride = ParamReaderIn.ImgW;
                pWrapImg->atPlane[1].HStride = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[1].pVirBuffer = (void *)((unsigned char *)pVirBuff + y_size);
                pWrapImg->atPlane[1].pPhyBuffer = nullptr;
            }		   
#else
            LOGE("NeedPhyAddr not Support !!!\n");
            return -1;
#endif
        }
        else
        {
            // 通过用户自定义虚拟地址获取图像缓存
			void *pVirBuff = (void *)malloc(ImgSize);
            if(nullptr == pVirBuff)
            {
                LOGE("pVirBuff is nullptr !!!\n");
                return -1;
            }
            memset(pVirBuff, 0, ImgSize);

            pWrapImg->ImgType = ParamReaderIn.ImgType;
			pWrapImg->pImgBuffer = nullptr;    
			pWrapImg->ImgFd = -1;             
            pWrapImg->atPlane[0].Width = ParamReaderIn.ImgW;
            pWrapImg->atPlane[0].Height = ParamReaderIn.ImgH;
            pWrapImg->atPlane[0].WStride = ParamReaderIn.ImgW;
            pWrapImg->atPlane[0].HStride = ParamReaderIn.ImgH;
            pWrapImg->atPlane[0].pVirBuffer = pVirBuff;
            pWrapImg->atPlane[0].pPhyBuffer = nullptr;

            if(IMAGE_I420 == ParamReaderIn.ImgType)
            {
                pWrapImg->atPlane[1].Width = ParamReaderIn.ImgW >> 1;
                pWrapImg->atPlane[1].Height = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[1].WStride = ParamReaderIn.ImgW >> 1;
                pWrapImg->atPlane[1].HStride = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[1].pVirBuffer = (void *)((char *)pVirBuff + y_size);
                pWrapImg->atPlane[1].pPhyBuffer = nullptr;

                pWrapImg->atPlane[2].Width = ParamReaderIn.ImgW >> 1;
                pWrapImg->atPlane[2].Height = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[2].WStride = ParamReaderIn.ImgW >> 1;
                pWrapImg->atPlane[2].HStride = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[2].pVirBuffer = (void *)((char *)pVirBuff + y_size + u_size);
                pWrapImg->atPlane[2].pPhyBuffer = nullptr;
            }
            else
            {
                pWrapImg->atPlane[1].Width = ParamReaderIn.ImgW;
                pWrapImg->atPlane[1].Height = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[1].WStride = ParamReaderIn.ImgW;
                pWrapImg->atPlane[1].HStride = ParamReaderIn.ImgH >> 1;
                pWrapImg->atPlane[1].pVirBuffer = (void *)((char *)pVirBuff + y_size);
                pWrapImg->atPlane[1].pPhyBuffer = nullptr;
            }
        }
    }
    else if(IMAGE_RGB24 == ParamReaderIn.ImgType || IMAGE_BGR24 == ParamReaderIn.ImgType)
    {
		unsigned int ImgSize = ParamReaderIn.ImgW * ParamReaderIn.ImgH * 3;
		
        if(bNeedPhyAddr)
        {
#if defined(_PLATFORM_rv1126b)
			DRM_CONTEXT *pDrmContext =(DRM_CONTEXT *)malloc(sizeof(DRM_CONTEXT));
            if(nullptr == pDrmContext)
            {
                LOGE("new DRM_CONTEXT Failed !!!\n");
                return -1;
            }

			//按图像格式，直接从物理内存直接申请指定大小的空闲内存
			if(0 != _DrmInit(pDrmContext, ParamReaderIn.ImgW, ParamReaderIn.ImgH, 8 * 3))
            {
                LOGE("_DrmInit Failed !!!\n");
				free(pDrmContext);
				pDrmContext = nullptr;				
                return -1;
            }

            void *pVirBuff = (void *)pDrmContext->pDrmBuf;

            pWrapImg->ImgType = ParamReaderIn.ImgType;
            pWrapImg->pImgBuffer = (void *)pDrmContext;
            pWrapImg->ImgFd = pDrmContext->drmBufFd;
            pWrapImg->atPlane[0].Width = ParamReaderIn.ImgW;
            pWrapImg->atPlane[0].Height = ParamReaderIn.ImgH;
            pWrapImg->atPlane[0].WStride = ParamReaderIn.ImgW * 3;
            pWrapImg->atPlane[0].HStride = ParamReaderIn.ImgH;
            pWrapImg->atPlane[0].pVirBuffer = pVirBuff;
            pWrapImg->atPlane[0].pPhyBuffer = nullptr;		   
#else
            LOGE("NeedPhyAddr not Support !!!\n");
            return -1;
#endif
        }
        else
        {
            void *pVirBuff = (void *)malloc(ImgSize);
            if(nullptr == pVirBuff)
            {
                LOGE("pVirBuff is nullptr !!!\n");
                return -1;
            }
            memset(pVirBuff, 0, ImgSize);

            pWrapImg->ImgType = ParamReaderIn.ImgType;
			pWrapImg->pImgBuffer = nullptr;    
			pWrapImg->ImgFd = -1;
            pWrapImg->atPlane[0].Width = ParamReaderIn.ImgW;
            pWrapImg->atPlane[0].Height = ParamReaderIn.ImgH;
            pWrapImg->atPlane[0].WStride = ParamReaderIn.ImgW * 3;
            pWrapImg->atPlane[0].HStride = ParamReaderIn.ImgH;
            pWrapImg->atPlane[0].pVirBuffer = pVirBuff;
            pWrapImg->atPlane[0].pPhyBuffer = nullptr;
        }
    }
    else
    {
        LOGE("ImgType[%d] Not Support !!!\n", ParamReaderIn.ImgType);
        return -1;
    }
	
    return 0;
}

/* 释放图像缓存资源 */
int ReleaseImage(WrapImage *pWrapImg)
{
    if (nullptr == pWrapImg)
	{
		LOGE("pWrapImg is nullptr!\n");
		return -1;
	}

	if (pWrapImg->pImgBuffer == nullptr &&
        pWrapImg->atPlane[0].pVirBuffer == nullptr)
	{
        return 0;
    }

#if defined(_PLATFORM_rv1126b)
	if(pWrapImg->pImgBuffer)
    {
		LOGI("_DrmDeinit\n");
		
		_DrmDeinit(static_cast<DRM_CONTEXT*>(pWrapImg->pImgBuffer));
		free(pWrapImg->pImgBuffer);
		pWrapImg->pImgBuffer = nullptr;
		pWrapImg->ImgFd = -1;
    }
	else 
#endif
	{
		if (pWrapImg->atPlane[0].pVirBuffer)
		{
			free(pWrapImg->atPlane[0].pVirBuffer);
			pWrapImg->atPlane[0].pVirBuffer = nullptr;
		}
		
		if(pWrapImg->atPlane[0].pPhyBuffer)
        {
            free(pWrapImg->atPlane[0].pPhyBuffer);
            pWrapImg->atPlane[0].pPhyBuffer = nullptr;
        } 
	}	
	
	for (int m = 0; m < 4; m++)
	{
		pWrapImg->atPlane[m].pVirBuffer = nullptr;
		pWrapImg->atPlane[m].pPhyBuffer = nullptr;
	}
	
	pWrapImg->pImgBuffer = nullptr;
    pWrapImg->ImgFd = -1;

    return 0;
}


#if defined(_PLATFORM_rv1126b)
typedef struct
{
    int SrcFd;
    void *pSrcBuffer;
    unsigned int SrcW;
    unsigned int SrcH;
    ImageType SrcType;
}SrcRgaInfo;

static RgaSURF_FORMAT RK_ConvertImageType(ImageType eImgType)
{
    RgaSURF_FORMAT eFormat = RK_FORMAT_UNKNOWN;
    
    switch(eImgType)
    {
        case IMAGE_RGB24:
            eFormat = RK_FORMAT_RGB_888;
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

int RK_CopyImage_RGA(SrcRgaInfo *pSrcRgaInfo, WrapImage *pWrapImg)
{
    if(!pSrcRgaInfo || !pWrapImg)
    {
        LOGE("pSrcRgaInfo[%p] or pWrapImg[%p] is nullptr !!!\n", pSrcRgaInfo, pWrapImg);
        return -1;
    }

    int Ret = 0;
    rga_info_t RgaSrc = {0};
    rga_info_t RgaDst = {0};

    RgaSURF_FORMAT SrcFormat = RK_ConvertImageType(pSrcRgaInfo->SrcType);
    RgaSURF_FORMAT DstFormat = RK_ConvertImageType(pWrapImg->ImgType);
    //LOGE("SrcType[%d]   ImgType[%d] \n", pSrcRgaInfo->SrcType, pWrapImg->ImgType);
    if(RK_FORMAT_UNKNOWN == SrcFormat || RK_FORMAT_UNKNOWN == DstFormat)
    {
        LOGE("SrcType[%d] or ImgType[%d] Not Support !!!\n", pSrcRgaInfo->SrcType, pWrapImg->ImgType);
        return -1;
    }

	//设置 MMU 标志及物理/虚拟地址映射, 启用 MMU 机制
    RgaSrc.mmuFlag = 1;
    if(pSrcRgaInfo->SrcFd > 0)
    {
        RgaSrc.fd = pSrcRgaInfo->SrcFd; 
    }
    else
    {
        RgaSrc.fd = -1;
        RgaSrc.virAddr = pSrcRgaInfo->pSrcBuffer; 
    }

    RgaDst.mmuFlag = 1;
    if(pWrapImg->ImgFd > 0)
    {
        RgaDst.fd = pWrapImg->ImgFd; 
    }
    else
    {
        RgaDst.fd = -1;
        RgaDst.virAddr = pWrapImg->atPlane[0].pVirBuffer; 
    }
    rga_set_rect(&RgaSrc.rect, 0, 0, pSrcRgaInfo->SrcW, pSrcRgaInfo->SrcH,
                 pSrcRgaInfo->SrcW, pSrcRgaInfo->SrcH, SrcFormat);
				 
    rga_set_rect(&RgaDst.rect, 0, 0, pWrapImg->atPlane[0].Width, pWrapImg->atPlane[0].Height,
                 pWrapImg->atPlane[0].Width, pWrapImg->atPlane[0].Height, DstFormat);

	/* RGA图像拷贝 */

    Ret = c_RkRgaBlit(&RgaSrc, &RgaDst, nullptr);
    if(Ret)
    {
        LOGE("c_RkRgaBlit error:%s\n", strerror(errno));
        return -1;
    }

    return 0;
}
#endif


////////////////////////////////////////////////////////////////////////////
/* 帧管理初始化 */
int32_t FrameManager::init(FrameReaderParam &Param)
{
	if(true == m_InitFlag)
    {
        LOGE("Initialized !!!\n");
        return 0;
    }
	
	int32_t Ret = 0;
	
	/* 创建图像帧数据获取接口 */
	Ret = CreateFrameReader(Param, m_uniptrFrameReader);
    if(0 != Ret)
    {
        LOGE("CreateFrameReader Failed !!!\n");
		return -1;
    }
	
	m_VideoSrc = Param.VideoSrc;
	m_SrcW = Param.SrcImgWidth;
	m_SrcH = Param.SrcImgHeight;
	m_FrameCount = Param.SrcFrameCnt;
	m_ImgType = Param.ImgType;
	
	m_InitFlag = true;
	LOGE("FrameManager Initial success !!!\n");
    return Ret;
	
ERR_EXIT:
	unInit();
	return -1;
}

/* 去初始化 */
int32_t FrameManager::unInit()
{
    m_InitFlag = false;
	m_uniptrFrameReader.reset(nullptr);
    m_mapSubParam.clear();
	
	LOGI("FrameManager::unInit()\n");
	
    return 0;
}

uint32_t FrameManager::getSrcResolution(uint32_t &SrcW, uint32_t &SrcH)
{
	if(0 != m_SrcW && 0 != m_SrcH)
	{
		SrcW = m_SrcW;
		SrcH = m_SrcH;
		LOGI("SrcW = %d, SrcH = %d\n", SrcW, SrcH);
	}
	
   return 0;
}

FrameManager::~FrameManager()
{
	LOGI("~FrameManager()\n");
    buffers_usbvideo[0].clear();
    buffers_usbvideo[1].clear();
}

int32_t FrameManager::ReleaseRef(FrameImg *pFrame)
{
	int Ret = -1;
	if(!m_InitFlag)
    {
        LOGE("Not Initialized !!!\n");
        return Ret;
    }
	
	//std::lock_guard<std::mutex> stdLock(m_stdMutex);
	if (nullptr != pFrame)
	{
		ReleaseImage(&pFrame->WrapImg);
		Ret = 0;
	}
	
	return Ret;
}

/* 获取图像帧线程 */
void FrameManager::getFrameThread(int arg_video)
{
    char ThreadName[64] = {0};
    snprintf(ThreadName, sizeof(ThreadName), "getFrameThread_%02u", m_ChannelId);
    pthread_setname_np(pthread_self(), ThreadName);

    const int32_t MaxFailedCnt = 5;
    int32_t FailedCnt = 0;

	//默认 100ms 读取一帧
	uint32_t sleepTime = 100;
    int32_t Ret = 0;
    int Frame_choose = 0;
    while(!m_ExitThread)
    {
		uint32_t curTime = Util_GetMillisecondTimeStamp();
        if(puase_or_continue == 1)
        {
            buffers_usbvideo[0].clear();
            buffers_usbvideo[1].clear();
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }
		if(0 != m_SubscribeCount)
        {
            //printf("\nenter m_SubscribeCount\n");
            FrameReaderIn ParamReaderIn;
            ParamReaderIn.ImgType = m_ImgType;
            ParamReaderIn.ImgW = m_SrcW;
            ParamReaderIn.ImgH = m_SrcH;
            /* 获取图像缓存 */ 
			FrameImg *pFrame = new FrameImg();
			if (0 != CreateImage(ParamReaderIn, &pFrame->WrapImg))
			{
				LOGE("CreateImage Fail !!!\n");
				ReleaseImage(&pFrame->WrapImg);
				delete pFrame;
				std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime));
				continue;
			}
            
            if(1 == collect_speed)
            {
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
            else
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
			/* 获取图像帧数据 */
            int i = 0;
            //printf("\ngetFrameThread step1 test_stop_case:%d\n",test_stop_case);
            if(true == test_stop_case)
            {
                printf("\nenter test_stop_case FRAME_END_EXIT\n");
                Ret = FRAME_END_EXIT;
                if(i == 1)
                {
                    printf("\nbreak enter test_stop_case FRAME_END_EXIT\n");
                    break;
                }
                i++;
            }
            else
            {
                int is_continue = 0;
                Ret = m_uniptrFrameReader->getFrame(ParamReaderIn, pFrame, Frame_choose,is_continue);
                if(1 == is_continue)
                {
                    std::cout << "frame end continue"<<std::endl;
                    ReleaseImage(&pFrame->WrapImg);
				    delete pFrame;
				    pFrame = nullptr;
                    continue;
                }
             }
            if(0 == Ret || FRAME_END_EXIT == Ret)
            {
                FailedCnt = 0;
                /* 创建智能指针释放器 */
                auto deleter = [this, Ret](FrameImg *pFrame)
                {
                    if (pFrame)
					{
						/* 当且仅当最后一个指向该帧数据的(订阅者SubData)被销毁时被调用 */
						if (FRAME_END_EXIT == Ret)
						{
							LOGI("~~~~~~~~ release free memory! ~~~~~~~~\n");
						}
						this->ReleaseRef(pFrame);
						delete pFrame;
					}
                };
                std::shared_ptr<FrameImg> sptrFrame(pFrame, deleter);
								
				/* 图像数据分发 */
				//for (const auto& entry : subscribersCopy)
                for (const auto& entry : m_mapSubParam)
				{
					uint32_t subscribeId = entry.first;
					const SubscribeParam& subParam = entry.second;

					SubscribeData SubData = {0};
					SubData.SubscribeId = subscribeId;
					
					if(FRAME_END_EXIT == Ret)
					{
						SubData.bFrameEnd = true;
						SubData.sptrFrame = nullptr;  // 空帧作为结束信号
                        subParam.pfSubCallback(SubData);
                        continue;
					}
                    if (!sptrFrame) continue;
                    int currentVideoId = sptrFrame->VideoId;
                    bool shouldSend = false;
                    for (int targetId : subParam.targetVideoIds) 
                    {
                        //printf("\n22222222 SubData.SubscribeId%d currentVideoId:%d targetId:%d\n",SubData.SubscribeId,currentVideoId,targetId);
                        if (targetId == currentVideoId) 
                        {
                            shouldSend = true;
                            break;
                        }
                    }
                    if (!shouldSend) 
                    {
                        continue;
                    }
                    SubData.sptrFrame = sptrFrame;
                    SubData.VideoId = sptrFrame->VideoId;
                    //printf("\n333333333 enter callback\n");
                    subParam.pfSubCallback(SubData);
				}
            
                if(FRAME_END_EXIT == Ret)
                {
                    LOGI("ChannelId[%u] Exit !!!\n", m_ChannelId);
                    m_ExitThread = true;
                }
            }
            else
            {
                FailedCnt++;
                //LOGE("ChnId[%u]: m_uniptrFrameReader->getFrame() Failed !!!\n", m_ChannelId);
				ReleaseImage(&pFrame->WrapImg);
				delete pFrame;
				pFrame = nullptr;
                /* 获取帧数据连续失败，则每隔100ms秒尝试一次 */
                if(FailedCnt > MaxFailedCnt)
                {
                    LOGE("ChnId[%u]: FailedCnt[%d] > MaxFailedCnt[%d] !!!\n", m_ChannelId, FailedCnt, MaxFailedCnt);
                    std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime));
                }
            }
        }

		uint32_t costTime = Util_GetMillisecondTimeStamp() - curTime;
		if (costTime < sleepTime)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime - costTime));
		}
    }
}

void FrameManager::usbgetFrameThread(int arg_video)
{
    char ThreadName[64] = {0};
    snprintf(ThreadName, sizeof(ThreadName), "getFrameThread_%02u", m_ChannelId);
    pthread_setname_np(pthread_self(), ThreadName);

    const int32_t MaxFailedCnt = 5;
    int32_t FailedCnt = 0;

	//默认 100ms 读取一帧
	uint32_t sleepTime = 100;
    int32_t Ret = 0;
    int Frame_choose = 0;
    while(!m_ExitThread)
    {
		uint32_t curTime = Util_GetMillisecondTimeStamp();
        if(puase_or_continue == 1)
        {
            buffers_usbvideo[0].clear();
            buffers_usbvideo[1].clear();
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }
		if(0 != m_SubscribeCount)
        {
            //printf("\nenter m_SubscribeCount\n");
            FrameReaderIn ParamReaderIn;
            ParamReaderIn.ImgType = m_ImgType;
            ParamReaderIn.ImgW = m_SrcW;
            ParamReaderIn.ImgH = m_SrcH;

            std::vector<std::shared_ptr<FrameImg>> frameVector;
          
            std::this_thread::sleep_for(std::chrono::seconds(2));

			/* 获取图像帧数据 */
            int i = 0;
            //printf("\ngetFrameThread step1 test_stop_case:%d\n",test_stop_case);
            if(true == test_stop_case)
            {
                printf("\nenter test_stop_case FRAME_END_EXIT\n");
                Ret = FRAME_END_EXIT;
                if(i == 1)
                {
                    printf("\nbreak enter test_stop_case FRAME_END_EXIT\n");
                    break;
                }
                i++;
            }
            else
            {
                Ret = m_uniptrFrameReader->getFrame_usb(ParamReaderIn, frameVector);		
            }
            if(0 == Ret || FRAME_END_EXIT == Ret)
            {
                FailedCnt = 0;
                for (const auto& val : frameVector)
                {
                    for (const auto& entry : m_mapSubParam)
                    {
                        uint32_t subscribeId = entry.first;
                        const SubscribeParam& subParam = entry.second;
                        SubscribeData SubData = {0};
                        SubData.SubscribeId = subscribeId;
                        if(FRAME_END_EXIT == Ret)
                        {
                            SubData.bFrameEnd = true;
                            SubData.sptrFrame = nullptr;  // 空帧作为结束信号
                            subParam.pfSubCallback(SubData);
                            continue;
                        }
                        if (!val) continue;
                        int currentVideoId = val->VideoId; 
                        bool shouldSend = false;
                        for (int targetId : subParam.targetVideoIds) 
                        {
                            //printf("\n22222222 SubData.SubscribeId%d currentVideoId:%d targetId:%d\n",SubData.SubscribeId,currentVideoId,targetId);
                            if (targetId == currentVideoId) 
                            {
                                shouldSend = true;
                                break;
                            }
                        }
                        if (!shouldSend) 
                        {
                            continue;
                        }
                        SubData.sptrFrame = val;
                        SubData.VideoId = val->VideoId;
                        //printf("\n333333333 enter callback\n");
                        subParam.pfSubCallback(SubData);
                    }
                }
                if(FRAME_END_EXIT == Ret)
                {
                    LOGI("ChannelId[%u] Exit !!!\n", m_ChannelId);
                    m_ExitThread = true;
                }
            }
            else
            {
                FailedCnt++;
                //LOGE("ChnId[%u]: m_uniptrFrameReader->getFrame() Failed !!!\n", m_ChannelId);

                /* 获取帧数据连续失败，则每隔100ms秒尝试一次 */
                if(FailedCnt > MaxFailedCnt)
                {
                    LOGE("ChnId[%u]: FailedCnt[%d] > MaxFailedCnt[%d] !!!\n", m_ChannelId, FailedCnt, MaxFailedCnt);
                    std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime));
                }
            }
        }

		uint32_t costTime = Util_GetMillisecondTimeStamp() - curTime;
		if (costTime < sleepTime)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime - costTime));
		}
    }
}





























void FrameManager::Add_USB_Data(const std::vector<uint8_t>& frame,int id)
{
    const int width = 1920;
    const int height = 1080;
    //printf("\n!!!!!!!Add_USB_Data :%d !!!!!!!!\n",id);
    // 检查数据大小是否符合 YUYV 格式
    if (frame.size() != width * height * 2) {
        std::cerr << "Error: Invalid YUYV frame size!" << std::endl;
        return;
    }
    // 构造临时 Mat 存储 YUYV 数据（不拷贝数据，仅引用）
    cv::Mat yuyv_mat(height, width, CV_8UC2, (void*)frame.data());
    cv::Mat bgr_mat;
    cv::cvtColor(yuyv_mat, bgr_mat, cv::COLOR_YUV2BGR_YUYV);
    //queue_usbvideo.push(bgr_mat);
    buffers_usbvideo[current_write_usbvideo].emplace_back(id,bgr_mat);

    //cv_usbvideo.notify_one(); 
    //cv::Mat bgr_mat;
    //cv::cvtColor(yuyv_mat, bgr_mat, cv::COLOR_YUV2BGR_YUYV);
   // cv::imshow("Color Image", bgr_mat);
   // cv::waitKey(0);

}
int32_t FrameManager::startGetFrame(int video_set)
{
    LOGI("startGetFrame !!!\n");

    if(!m_InitFlag)
    {
        LOGE("Not Initialized !!!\n");
        return -1;
    }
	m_ExitThread = false;
	if (0 == m_VideoSrc)
	{
        if(1 == video_set)
        {
            m_pthreadGetFrame = new (std::nothrow)std::thread(&FrameManager::usbgetFrameThread, this,video_set);
        }
        else
        {
            m_pthreadGetFrame = new (std::nothrow)std::thread(&FrameManager::getFrameThread, this,video_set);
        }
		if(nullptr == m_pthreadGetFrame)
		{
			LOGE("new getFrameThread Failed !!!\n");
			return -1;
		}
	}
	else
	{
		LOGE("VideoSrc error !!!\n");
		return -1;
	}

    LOGI("startGetFrame Success !!!\n");
    return 0;
}

int32_t FrameManager::stopGetFrame()
{
    LOGI("stopGetFrame !!!\n");

    // if(!m_InitFlag)
    // {
    //     LOGE("Not Initialized !!!\n");
    //     return -1;
    // }

    m_ExitThread = true;
    printf("\n!!!!!!!!!!!!! m_pthreadGetFrame :%d \n",m_pthreadGetFrame);
    if(m_pthreadGetFrame)
    {
        printf("\n!!!!!!!!!!!!! m_pthreadGetFrame :%d \n",m_pthreadGetFrame);
        if(m_pthreadGetFrame->joinable())
        {
            m_pthreadGetFrame->join();
        }
        delete m_pthreadGetFrame;
        m_pthreadGetFrame = nullptr;
    }

    LOGI("stopGetFrame Success !!!\n");
    return 0;
}

int32_t FrameManager::subscribe(SubscribeParam &SubParam)
{
    LOGI("subscribe !!!\n");

    if(!m_InitFlag)
    {
        LOGE("Not Initialized !!!\n");
        return -1;
    }

    std::lock_guard<std::mutex> stdLock(m_stdMutex);
    if(SubParam.pfSubCallback)
    {
        /* 订阅 */
        m_SubscribeId = SubParam.SubscribeId;
        printf("\n!!!!!!!!  SubParam.SubscribeId:%d \n",SubParam.SubscribeId);
        switch(SubParam.SubscribeId)
        {
            case 1:
            {
                SubParam.targetVideoIds = {0};
                break;
            }
            case 2:
            {
                SubParam.targetVideoIds = {1,2};
                break;
            }
            case 3:
            {
                SubParam.targetVideoIds = {1,2};
                break;
            }
            default:
            break;
        }
        m_mapSubParam.insert(std::make_pair(SubParam.SubscribeId, SubParam));
        m_SubscribeCount = m_mapSubParam.size();
    }
    else
    {
        LOGE("subscribe Failed !!!\n");
        return -1;
    }

    LOGI("subscribe[%u] Success !!!\n", SubParam.SubscribeId);
    return 0;
}

int32_t FrameManager::unSubscribe(unsigned int SubId)
{
    LOGI("unSubscribe !!!\n");

    if(!m_InitFlag)
    {
        LOGE("Not Initialized !!!\n");
        return -1;
    }

    std::lock_guard<std::mutex> stdLock(m_stdMutex);
    
    /* 取消订阅 */
    auto iter = m_mapSubParam.find(SubId);
    if(iter == m_mapSubParam.end())
    {
        LOGE("SubId[%u] is not exist !!!\n", SubId);
        return -1;
    }

    m_mapSubParam.erase(SubId);
    m_SubscribeCount = m_mapSubParam.size();
    
    LOGI("unSubscribe[%u] Success !!!\n", SubId);
    return 0;
}


///////////////////////////////////////////////////////////////////////////
/* 初始化 */
int32_t FrameReader_OpenCV::init(FrameReaderParam &Param)
{
    printf("\nParam.videochange :%d \n",Param.videochange);
	int32_t Ret = -1;
    if(Param.videochange == 1)
    {
        Param.SrcImgWidth = 1920;
        Param.SrcImgHeight = 1080;
        Ret = 0;
    }
    else if(Param.videochange == 2)
    {
        std::string VideoPath = std::string(Param.VideoPath);
        std::string VideoPath_1 = std::string(Param.VideoPath_1);
        std::string VideoPath_2 = std::string(Param.VideoPath_2);
        m_Cap.open(VideoPath);
        m_Cap_1.open(VideoPath_1);
        m_Cap_2.open(VideoPath_2);

        printf("\nm_Cap.isOpened():%d m_Cap_1.isOpened():%d m_Cap_2.isOpened():%d \n",m_Cap.isOpened(),m_Cap_1.isOpened(),m_Cap_2.isOpened());
        printf("\n1 height:%d width:%d count:%d fps:%d\n",(int32_t)m_Cap.get(cv::CAP_PROP_FRAME_HEIGHT),(int32_t)m_Cap.get(cv::CAP_PROP_FRAME_WIDTH),(int32_t)m_Cap.get(cv::CAP_PROP_FRAME_COUNT),(int32_t)m_Cap.get(cv::CAP_PROP_FPS));
        printf("\n2 height:%d width:%d count:%d fps:%d\n",(int32_t)m_Cap_1.get(cv::CAP_PROP_FRAME_HEIGHT),(int32_t)m_Cap_1.get(cv::CAP_PROP_FRAME_WIDTH),(int32_t)m_Cap_1.get(cv::CAP_PROP_FRAME_COUNT),(int32_t)m_Cap_1.get(cv::CAP_PROP_FPS));
        if (true == m_Cap.isOpened() && true == m_Cap_1.isOpened() && true == m_Cap_2.isOpened())
        {
            //Param.SrcImgHeight = (int32_t)m_Cap.get(cv::CAP_PROP_FRAME_HEIGHT);
            //Param.SrcImgWidth = (int32_t)m_Cap.get(cv::CAP_PROP_FRAME_WIDTH);
            Param.SrcImgWidth = 1920;
            Param.SrcImgHeight = 1080;
            Param.SrcFrameCnt = (int32_t)m_Cap.get(cv::CAP_PROP_FRAME_COUNT);
            Param.Fps = (int32_t)m_Cap.get(cv::CAP_PROP_FPS);
            Ret = 0;
        }
        else
        {
            LOGE("open video fail!\n");
            return Ret;
        }	
    }
	
	m_SrcImgH = Param.SrcImgHeight;
	m_SrcImgW = Param.SrcImgWidth;
	m_FrameCount = Param.SrcFrameCnt;
	m_Fps = Param.Fps;
	
	m_InitFlag = true;
	LOGI("opencv init success, Ret = %d\n", Ret);
	
	return Ret;
}

/* 去初始化 */
int32_t FrameReader_OpenCV::unInit()
{
    if(true == m_Cap.isOpened())
    {
        m_Cap.release();
    }
    return 0;
}

/* 析构，释放资源 */
FrameReader_OpenCV::~FrameReader_OpenCV()
{
    unInit();
}


/* 读取图像帧 USB*/ 
int32_t FrameReader_OpenCV::getFrame_usb(const FrameReaderIn &ParamReaderIn, std::vector<std::shared_ptr<FrameImg>>& frameVector)
{
    //printf("\nenter getFrame_usb\n");
    int32_t Ret = 0;
	if(!m_InitFlag)
    {
        LOGE("Not Initialized !!!\n");
        return -1;
    }

	cv::Mat Frame,Frame_Mid;
	ImageType eImgType = ParamReaderIn.ImgType;

    current_read_usbvideo = current_write_usbvideo.exchange(1 - current_read_usbvideo);
    printf("\n !!! buffers_usbvideo[current_read_usbvideo].size():%d !!! \n",buffers_usbvideo[current_read_usbvideo].size());
    if(buffers_usbvideo[current_read_usbvideo].size() > 0)
    {
        for (const auto& val : buffers_usbvideo[current_read_usbvideo])
        {
            FrameImg *pFrameImg = new FrameImg();
            if (0 != CreateImage(ParamReaderIn, &pFrameImg->WrapImg))
            {
                LOGE("CreateImage Fail !!!\n");
                ReleaseImage(&pFrameImg->WrapImg);
                delete pFrameImg;
				pFrameImg = nullptr;
                return -1;
            }
            //缓冲区和虚拟地址皆没有数据，则退出
            if(nullptr == pFrameImg->WrapImg.pImgBuffer && nullptr == pFrameImg->WrapImg.atPlane[0].pVirBuffer)
            {
                LOGE("pFrameImg->WrapImg.atPlane[0].pVirBuffer is nullptr !!!\n");
                ReleaseImage(&pFrameImg->WrapImg);
                delete pFrameImg;
                pFrameImg = nullptr;
                return -1;
            }	
            Frame = val.second;
            pFrameImg->VideoId = val.first;
            printf("\n33333333333    pFrameImg->VideoId:%d      33333333\n",pFrameImg->VideoId);
            if (Frame.empty())
            {
                LOGE("Frame End Exit !!!\n");
                ReleaseImage(&pFrameImg->WrapImg);
                delete pFrameImg;
                pFrameImg = nullptr;
                return FRAME_END_EXIT;
            }
            m_FrameId++;
            pFrameImg->FrameId = m_FrameId;
            printf("pFrameImg->FrameId = %lld\n", pFrameImg->FrameId);
            
            if(pFrameImg->WrapImg.pImgBuffer && pFrameImg->WrapImg.ImgFd > 0)
            {
                if(IMAGE_I420 == eImgType 
                    || IMAGE_NV12 == eImgType 
                    || IMAGE_NV21 == eImgType 
                    || IMAGE_BGR24 == eImgType 
                    || IMAGE_RGB24 == eImgType)
                {
                    //printf("\nFrame W:%d H:%d  m_SrcImgW:%d m_SrcImgH:%d\n",Frame.cols,Frame.rows,m_SrcImgW,m_SrcImgH);
                    SrcRgaInfo tSrcRgaInfo = {0};
                    tSrcRgaInfo.SrcFd = -1;
                    tSrcRgaInfo.pSrcBuffer = Frame.data;
                    tSrcRgaInfo.SrcW = m_SrcImgW;
                    tSrcRgaInfo.SrcH = m_SrcImgH;
                    tSrcRgaInfo.SrcType = IMAGE_BGR24;
                    if(0 != RK_CopyImage_RGA(&tSrcRgaInfo, &pFrameImg->WrapImg))
                    {
                        LOGE("RK_CopyImage_RGA Failed !!!\n");
                        ReleaseImage(&pFrameImg->WrapImg);
                        delete pFrameImg;
                        pFrameImg = nullptr;
                        return -1;
                    }
                    else{
                        LOGE("RK_CopyImage_RGA succeed !!!\n");
                    }
                }
                else
                {
                    LOGE("eImgType[%d] not Support !!!\n", eImgType);
                    ReleaseImage(&pFrameImg->WrapImg);
                    delete pFrameImg;
                    pFrameImg = nullptr;
                    return -1;
                }
            }
            else
            {
                //printf("\nenter next,eImgType = %d\n",eImgType);
                //将opencv读取后的图像格式(BGR)还原成原始格式，存放到对应的图像缓存中
                if(IMAGE_I420 == eImgType  || IMAGE_NV12 == eImgType || IMAGE_NV21 == eImgType)
        {
			LOGI(" YUV!\n");
			//先统一转换成I420格式
			cv::Mat I420Img;
            cvtColor(Frame, I420Img, cv::COLOR_BGR2YUV_I420);

            pFrameImg->WrapImg.ImgType = eImgType;
            pFrameImg->WrapImg.atPlane[0].Width = ParamReaderIn.ImgW;
            pFrameImg->WrapImg.atPlane[0].Height = ParamReaderIn.ImgH;
            pFrameImg->WrapImg.atPlane[0].WStride = ParamReaderIn.ImgW;
            pFrameImg->WrapImg.atPlane[0].HStride = ParamReaderIn.ImgH;
			
            if(IMAGE_I420 == eImgType)
            {
				/* atPlane[0] 存放 Y 通道（主通道）数据 */
                uint8_t *pDstY = (uint8_t *)pFrameImg->WrapImg.atPlane[0].pVirBuffer; 
                uint8_t *pDstU = pDstY + ParamReaderIn.ImgW * ParamReaderIn.ImgH;
                uint8_t *pDstV = pDstU + ParamReaderIn.ImgW * ParamReaderIn.ImgH / 4;
                memcpy((void *)pDstY, I420Img.data, ParamReaderIn.ImgW * ParamReaderIn.ImgH * 3 / 2);

				/* atPlane[1] 存放 U 通道数据 */
                pFrameImg->WrapImg.atPlane[1].Width = ParamReaderIn.ImgW >> 1;
                pFrameImg->WrapImg.atPlane[1].Height = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[1].WStride = ParamReaderIn.ImgW >> 1;
                pFrameImg->WrapImg.atPlane[1].HStride = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[1].pVirBuffer = (void *)pDstU;

				/* atPlane[2] 存放 V 通道数据 */
                pFrameImg->WrapImg.atPlane[2].Width = ParamReaderIn.ImgW >> 1;
                pFrameImg->WrapImg.atPlane[2].Height = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[2].WStride = ParamReaderIn.ImgW >> 1;
                pFrameImg->WrapImg.atPlane[2].HStride = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[2].pVirBuffer = (void *)pDstV;
            }
            else
            {
                /* atPlane[0] 存放 Y 通道数据 */
				uint8_t *pDstY = (uint8_t *)pFrameImg->WrapImg.atPlane[0].pVirBuffer;
                memcpy((void *)pDstY, I420Img.data, ParamReaderIn.ImgW * ParamReaderIn.ImgH);

                uint8_t *pSrcU = I420Img.data + ParamReaderIn.ImgW * ParamReaderIn.ImgH;
                uint8_t *pSrcV = pSrcU + ParamReaderIn.ImgW * ParamReaderIn.ImgH / 4;
                uint8_t *pDstUV = pDstY + ParamReaderIn.ImgW * ParamReaderIn.ImgH;
				
				/* atPlane[1] 存放 UV 通道数据 */
                pFrameImg->WrapImg.atPlane[1].Width = ParamReaderIn.ImgW;
                pFrameImg->WrapImg.atPlane[1].Height = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[1].WStride = ParamReaderIn.ImgW;
                pFrameImg->WrapImg.atPlane[1].HStride = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[1].pVirBuffer = (void *)pDstUV;

                if(IMAGE_NV12 == eImgType)
                {
                    /* pDstUV 存放UV交叉数据 */
					for(uint32_t Idx = 0; Idx < ParamReaderIn.ImgW * ParamReaderIn.ImgH / 4; Idx += 1)
                    {
                        pDstUV[Idx << 1] = pSrcU[Idx];       // 偶数位放 U
                        pDstUV[(Idx << 1) + 1] = pSrcV[Idx]; // 奇数位放 V
                    }
                }
                else
                {
                    /* pDstUV 存放VU交叉数据 */
					for(uint32_t Idx = 0; Idx < ParamReaderIn.ImgW * ParamReaderIn.ImgH / 4; Idx += 1)
                    {
                        pDstUV[(Idx << 1) + 1] = pSrcU[Idx];  // 偶数位放 V
                        pDstUV[(Idx << 1)] = pSrcV[Idx];      // 奇数位放 U
                    }
                }
            }
        }
        else if(IMAGE_BGR24 == eImgType)
        {
			/* atPlane[0] 存放 BRG 数据 */
			uint8_t *pDstBGR = (uint8_t *)pFrameImg->WrapImg.atPlane[0].pVirBuffer;
            memcpy((void *)pDstBGR, Frame.data, ParamReaderIn.ImgW * ParamReaderIn.ImgH * 3);

            pFrameImg->WrapImg.ImgType = eImgType;
            pFrameImg->WrapImg.atPlane[0].Width = ParamReaderIn.ImgW;
            pFrameImg->WrapImg.atPlane[0].Height = ParamReaderIn.ImgH;
            pFrameImg->WrapImg.atPlane[0].WStride = ParamReaderIn.ImgW * 3;
            pFrameImg->WrapImg.atPlane[0].HStride = ParamReaderIn.ImgH;
        }
        else if(IMAGE_RGB24 == eImgType)
        {
			/* Frame为BGR格式，转换为RGB存放至 atPlane[0] */
			cv::Mat RgbImg;
            cvtColor(Frame, RgbImg, cv::COLOR_BGR2RGB);

            uint8_t *pDstRGB = (uint8_t *)pFrameImg->WrapImg.atPlane[0].pVirBuffer;
            memcpy((void *)pDstRGB, RgbImg.data, ParamReaderIn.ImgW * ParamReaderIn.ImgH * 3);

            pFrameImg->WrapImg.ImgType = eImgType;
            pFrameImg->WrapImg.atPlane[0].Width = ParamReaderIn.ImgW;
            pFrameImg->WrapImg.atPlane[0].Height = ParamReaderIn.ImgH;
            pFrameImg->WrapImg.atPlane[0].WStride = ParamReaderIn.ImgW * 3;
            pFrameImg->WrapImg.atPlane[0].HStride = ParamReaderIn.ImgH;
        }
        else
        {
            LOGE("ImgType[%d] not Support !!!\n", eImgType);
            ReleaseImage(&pFrameImg->WrapImg);
            delete pFrameImg;
            pFrameImg = nullptr;
            return -1;
        }
    }
    auto deleter = [this](FrameImg* pFrameImg) {
    if (pFrameImg) 
    {
        ReleaseImage(&pFrameImg->WrapImg);
	}
        delete pFrameImg;
        pFrameImg = nullptr;
    };
    std::shared_ptr<FrameImg> sptrFrame(pFrameImg, deleter);
    frameVector.push_back(sptrFrame);

}
buffers_usbvideo[current_read_usbvideo].clear();
}
else
{
    return -1;
}
	return Ret;
}
/* 读取图像帧 本地视频*/ 
int32_t FrameReader_OpenCV::getFrame(const FrameReaderIn &ParamReaderIn, FrameImg *pFrameImg, int& Frame_choose, int& is_continue)
{
	if(!m_InitFlag)
    {
        LOGE("Not Initialized !!!\n");
        return -1;
    }
	
	//缓冲区和虚拟地址皆没有数据，则退出
    if(nullptr == pFrameImg->WrapImg.pImgBuffer
       && nullptr == pFrameImg->WrapImg.atPlane[0].pVirBuffer)
    {
        LOGE("pFrameImg->WrapImg.atPlane[0].pVirBuffer is nullptr !!!\n");
        return -1;
    }	

	int32_t Ret = 0;
	cv::Mat Frame;
	ImageType eImgType = ParamReaderIn.ImgType;
	
	/* 读取视频帧 */
    cv::Mat Frame_Mid;
    if(0 == Frame_choose)
    {
        m_Cap >> Frame_Mid;
        pFrameImg->VideoId = Frame_choose;
        Frame_choose++;
        if(Frame_Mid.empty())
        {
            std::cout << "no. " << Frame_choose << " frame end, restart ..." << std::endl;
            m_Cap.set(cv::CAP_PROP_POS_FRAMES, 0);  // 设置到第0帧
            is_continue = 1;
            return 0;
        }
        //printf("\nenter frame choose 0 next:%d w:%d h:%d\n",Frame_choose,Frame.cols,Frame.rows);
    }
	else if(1 == Frame_choose)
    {
        m_Cap_1 >> Frame_Mid;
        pFrameImg->VideoId = Frame_choose;
        Frame_choose++;
        if(Frame_Mid.empty())
        {
            std::cout << "no. " << Frame_choose << " frame end, restart ..." << std::endl;
            m_Cap_1.set(cv::CAP_PROP_POS_FRAMES, 0);  // 设置到第0帧
            is_continue = 1;
            return 0;
        }
        //printf("\nenter frame choose 1 next:%d w:%d h:%d\n",Frame_choose,Frame.cols,Frame.rows);
    }
    else if(2 == Frame_choose)
    {
        m_Cap_2 >> Frame_Mid;
        pFrameImg->VideoId = Frame_choose;
        Frame_choose = 0;
        if(Frame_Mid.empty())
        {
            std::cout << "no. " << Frame_choose << " frame end, restart ..." << std::endl;
            m_Cap_2.set(cv::CAP_PROP_POS_FRAMES, 0);  // 设置到第0帧
            is_continue = 1;
            return 0;
        }
        //printf("\nenter frame choose 2 next:%d w:%d h:%d\n",Frame_choose,Frame.cols,Frame.rows);
    }
	if (Frame_Mid.empty())
	{
		LOGE("Frame End Exit !!!\n");
		return FRAME_END_EXIT;
	}
	cv::resize(Frame_Mid, Frame, cv::Size(m_SrcImgW, m_SrcImgH));
	m_FrameId++;
	pFrameImg->FrameId = m_FrameId;
	printf("pFrameImg->FrameId = %lld\n", pFrameImg->FrameId);
#if defined(_PLATFORM_rv1126b)
	if(pFrameImg->WrapImg.pImgBuffer && pFrameImg->WrapImg.ImgFd > 0)
    {
        if(IMAGE_I420 == eImgType 
            || IMAGE_NV12 == eImgType 
            || IMAGE_NV21 == eImgType 
            || IMAGE_BGR24 == eImgType 
            || IMAGE_RGB24 == eImgType)
        {
			SrcRgaInfo tSrcRgaInfo = {0};
            tSrcRgaInfo.SrcFd = -1;
            tSrcRgaInfo.pSrcBuffer = Frame.data;
            tSrcRgaInfo.SrcW = m_SrcImgW;
            tSrcRgaInfo.SrcH = m_SrcImgH;
            tSrcRgaInfo.SrcType = IMAGE_BGR24;
            if(0 != RK_CopyImage_RGA(&tSrcRgaInfo, &pFrameImg->WrapImg))
            {
                LOGE("RK_CopyImage_RGA Failed !!!\n");
                return -1;
            }
        }
        else
        {
            LOGE("eImgType[%d] not Support !!!\n", eImgType);
            return -1;
        }
    }
    else
#endif
    {
        //将opencv读取后的图像格式(BGR)还原成原始格式，存放到对应的图像缓存中
		if(IMAGE_I420 == eImgType  || IMAGE_NV12 == eImgType || IMAGE_NV21 == eImgType)
        {
			LOGI(" YUV!\n");
			//先统一转换成I420格式
			cv::Mat I420Img;
            cvtColor(Frame, I420Img, cv::COLOR_BGR2YUV_I420);

            pFrameImg->WrapImg.ImgType = eImgType;
            pFrameImg->WrapImg.atPlane[0].Width = ParamReaderIn.ImgW;
            pFrameImg->WrapImg.atPlane[0].Height = ParamReaderIn.ImgH;
            pFrameImg->WrapImg.atPlane[0].WStride = ParamReaderIn.ImgW;
            pFrameImg->WrapImg.atPlane[0].HStride = ParamReaderIn.ImgH;
			
            if(IMAGE_I420 == eImgType)
            {
				/* atPlane[0] 存放 Y 通道（主通道）数据 */
                uint8_t *pDstY = (uint8_t *)pFrameImg->WrapImg.atPlane[0].pVirBuffer; 
                uint8_t *pDstU = pDstY + ParamReaderIn.ImgW * ParamReaderIn.ImgH;
                uint8_t *pDstV = pDstU + ParamReaderIn.ImgW * ParamReaderIn.ImgH / 4;
                memcpy((void *)pDstY, I420Img.data, ParamReaderIn.ImgW * ParamReaderIn.ImgH * 3 / 2);

				/* atPlane[1] 存放 U 通道数据 */
                pFrameImg->WrapImg.atPlane[1].Width = ParamReaderIn.ImgW >> 1;
                pFrameImg->WrapImg.atPlane[1].Height = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[1].WStride = ParamReaderIn.ImgW >> 1;
                pFrameImg->WrapImg.atPlane[1].HStride = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[1].pVirBuffer = (void *)pDstU;

				/* atPlane[2] 存放 V 通道数据 */
                pFrameImg->WrapImg.atPlane[2].Width = ParamReaderIn.ImgW >> 1;
                pFrameImg->WrapImg.atPlane[2].Height = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[2].WStride = ParamReaderIn.ImgW >> 1;
                pFrameImg->WrapImg.atPlane[2].HStride = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[2].pVirBuffer = (void *)pDstV;
            }
            else
            {
                /* atPlane[0] 存放 Y 通道数据 */
				uint8_t *pDstY = (uint8_t *)pFrameImg->WrapImg.atPlane[0].pVirBuffer;
                memcpy((void *)pDstY, I420Img.data, ParamReaderIn.ImgW * ParamReaderIn.ImgH);

                uint8_t *pSrcU = I420Img.data + ParamReaderIn.ImgW * ParamReaderIn.ImgH;
                uint8_t *pSrcV = pSrcU + ParamReaderIn.ImgW * ParamReaderIn.ImgH / 4;
                uint8_t *pDstUV = pDstY + ParamReaderIn.ImgW * ParamReaderIn.ImgH;
				
				/* atPlane[1] 存放 UV 通道数据 */
                pFrameImg->WrapImg.atPlane[1].Width = ParamReaderIn.ImgW;
                pFrameImg->WrapImg.atPlane[1].Height = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[1].WStride = ParamReaderIn.ImgW;
                pFrameImg->WrapImg.atPlane[1].HStride = ParamReaderIn.ImgH >> 1;
                pFrameImg->WrapImg.atPlane[1].pVirBuffer = (void *)pDstUV;

                if(IMAGE_NV12 == eImgType)
                {
                    /* pDstUV 存放UV交叉数据 */
					for(uint32_t Idx = 0; Idx < ParamReaderIn.ImgW * ParamReaderIn.ImgH / 4; Idx += 1)
                    {
                        pDstUV[Idx << 1] = pSrcU[Idx];       // 偶数位放 U
                        pDstUV[(Idx << 1) + 1] = pSrcV[Idx]; // 奇数位放 V
                    }
                }
                else
                {
                    /* pDstUV 存放VU交叉数据 */
					for(uint32_t Idx = 0; Idx < ParamReaderIn.ImgW * ParamReaderIn.ImgH / 4; Idx += 1)
                    {
                        pDstUV[(Idx << 1) + 1] = pSrcU[Idx];  // 偶数位放 V
                        pDstUV[(Idx << 1)] = pSrcV[Idx];      // 奇数位放 U
                    }
                }
            }
        }
        else if(IMAGE_BGR24 == eImgType)
        {
			/* atPlane[0] 存放 BRG 数据 */
			uint8_t *pDstBGR = (uint8_t *)pFrameImg->WrapImg.atPlane[0].pVirBuffer;
            memcpy((void *)pDstBGR, Frame.data, ParamReaderIn.ImgW * ParamReaderIn.ImgH * 3);

            pFrameImg->WrapImg.ImgType = eImgType;
            pFrameImg->WrapImg.atPlane[0].Width = ParamReaderIn.ImgW;
            pFrameImg->WrapImg.atPlane[0].Height = ParamReaderIn.ImgH;
            pFrameImg->WrapImg.atPlane[0].WStride = ParamReaderIn.ImgW * 3;
            pFrameImg->WrapImg.atPlane[0].HStride = ParamReaderIn.ImgH;
        }
        else if(IMAGE_RGB24 == eImgType)
        {
			/* Frame为BGR格式，转换为RGB存放至 atPlane[0] */
			cv::Mat RgbImg;
            cvtColor(Frame, RgbImg, cv::COLOR_BGR2RGB);

            uint8_t *pDstRGB = (uint8_t *)pFrameImg->WrapImg.atPlane[0].pVirBuffer;
            memcpy((void *)pDstRGB, RgbImg.data, ParamReaderIn.ImgW * ParamReaderIn.ImgH * 3);

            pFrameImg->WrapImg.ImgType = eImgType;
            pFrameImg->WrapImg.atPlane[0].Width = ParamReaderIn.ImgW;
            pFrameImg->WrapImg.atPlane[0].Height = ParamReaderIn.ImgH;
            pFrameImg->WrapImg.atPlane[0].WStride = ParamReaderIn.ImgW * 3;
            pFrameImg->WrapImg.atPlane[0].HStride = ParamReaderIn.ImgH;
        }
        else
        {
            LOGE("ImgType[%d] not Support !!!\n", eImgType);
            return -1;
        }
    }
	
	return Ret;
}

/* 创建图像帧数据获取接口 */
int32_t CreateFrameReader(FrameReaderParam &Param, std::unique_ptr<FrameReader> &frameReader)
{
    int32_t Ret = 0;

    if(0 == Param.VideoSrc)
    {
        /* 基于OpenCV通过拉流或视频文件解码获取图像 */
		std::unique_ptr<FrameReader_OpenCV> instance_tmp(new FrameReader_OpenCV);
		if(instance_tmp.get() == nullptr)
		{
			LOGE("new FrameReader_Opencv Failed !!!\n");
			return -1;
		}

		Ret = instance_tmp->init(Param);
		if (0 ==Ret )
		{
			frameReader = std::move(instance_tmp);
			return Ret;
		}
    }
#if defined(_PLATFORM_rv1126b)
	else if(1 == Param.VideoSrc)
	{
		/* 预留接口：基于本地Sensor采集输入获取图像 */
		
	}
#endif
	else
    {
        LOGE("VideoSrc[%d] Not Support !!!\n", Param.VideoSrc);
    }
	
	return -1;
}
