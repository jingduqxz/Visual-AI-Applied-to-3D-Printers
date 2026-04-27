#include "util_preprint.h"


int PrePrint::Check_PrePrint(const std::string &strCfg)
{
    std::cout<<"device_"<<device_<<"width_"<<width_<<"height_"<<height_<<std::endl;
    get_frame(framepre);
    if(framepre.empty())
    {
        printf("\nframepre error empty\n");
        return -1;
    }
    
    singleAlgoInstance->SetResultCallback([this](const std::vector<ObjInfo>& objects) {this->SetResultOnView(objects);});

    FrameImg *pFramepre = new FrameImg();
    if (0 != CreateImage(&pFramepre->WrapImg))
    {
        LOGE("single CreateImage Fail !!!\n");
        delete pFramepre;
    }
    //缓冲区和虚拟地址皆没有数据，则退出
    if(nullptr == pFramepre->WrapImg.pImgBuffer && nullptr == pFramepre->WrapImg.atPlane[0].pVirBuffer)
    {
        LOGE("pFramepre->WrapImg.atPlane[0].pVirBuffer is nullptr !!!\n");
        return -1;
    }	
    uint8_t *pDstBGR = (uint8_t *)pFramepre->WrapImg.atPlane[0].pVirBuffer;
    memcpy((void *)pDstBGR, framepre.data, width_ * height_ * 3);
    printf("\npFramepre->WrapImg.atPlane[0].Width:%d pFramepre->WrapImg.atPlane[0].Height:%d\n",pFramepre->WrapImg.atPlane[0].Width,pFramepre->WrapImg.atPlane[0].Height);
    pFramepre->WrapImg.ImgType = IMAGE_BGR24;
    pFramepre->WrapImg.atPlane[0].Width = width_;
    pFramepre->WrapImg.atPlane[0].Height = height_;
    pFramepre->WrapImg.atPlane[0].WStride = width_ * 3;
    pFramepre->WrapImg.atPlane[0].HStride = height_;
    
    cv::Mat bgr = pre_convertToBGR(pFramepre);

    singleAlgoInstance->startAlgoSingle(strCfg,pFramepre);
    return 0;
}

void PrePrint::SetResultOnView(const std::vector<ObjInfo>& objects)
{
        for(int idx = 0; idx < (int)objects.size(); idx++)
    {
		printf("objects[%d].tRectBox.Left_TopX = %d\n", idx, objects[idx].tRectBox.Left_TopX);
		printf("objects[%d].tRectBox.Left_TopY = %d\n", idx, objects[idx].tRectBox.Left_TopY);
		printf("objects[%d].tRectBox.Right_BottomX = %d\n", idx, objects[idx].tRectBox.Right_BottomX);
		printf("objects[%d].tRectBox.Right_BottomY = %d\n", idx, objects[idx].tRectBox.Right_BottomY);
		printf("objects[%d].LabelName = %s\n", idx, objects[idx].LabelName);
		printf("objects[%d].Prop = %.2f\n\n", idx, objects[idx].Prop);
        const RectBox *pRectBox = &objects[idx].tRectBox;
		cv::rectangle(framepre, cv::Point(pRectBox->Left_TopX, pRectBox->Left_TopY),
                    cv::Point(pRectBox->Right_BottomX, pRectBox->Right_BottomY),
                    cv::Scalar(0, 0, 255), 2, 8, 0);	
	}
    cv::imshow("detect result", framepre);
	cv::waitKey(0);
}
void PrePrint::get_frame(cv::Mat& frame)
{
    // 1. 打开设备
    fd = open(device_.c_str(), O_RDWR);
    if (fd < 0) {
        std::cerr << "无法打开设备: " << device_ << std::endl;
        return;
    }
    // 2. 设置格式（YUYV）
     v4l2_format fmt = {};
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = width_;
    fmt.fmt.pix.height = height_;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;
    if (ioctl(fd, VIDIOC_S_FMT, &fmt) < 0) {
        std::cerr << "设置格式失败" << std::endl;
        close(fd);
        return;
    }
    // 3. 初始化缓冲区（MMAP）
    v4l2_requestbuffers req = {};
    req.count = 1;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    if (ioctl(fd, VIDIOC_REQBUFS, &req) < 0) {
        std::cerr << "请求缓冲区失败" << std::endl;
        close(fd);
        return;
    }
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index = 0;
    if (ioctl(fd, VIDIOC_QUERYBUF, &buf) < 0) {
        std::cerr << "查询缓冲区失败" << std::endl;
        close(fd);
        return;
    }
    buffer_length = buf.length;
    buffer = mmap(NULL, buffer_length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, buf.m.offset);
    if (buffer == MAP_FAILED) {
        std::cerr << "内存映射失败" << std::endl;
        close(fd);
        return;
    }
    // 4. 启动流
    if (ioctl(fd, VIDIOC_QBUF, &buf) < 0) {
        std::cerr << "缓冲区入队失败" << std::endl;
        munmap(buffer, buffer_length);
        close(fd);
        return;
    }
    v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(fd, VIDIOC_STREAMON, &type) < 0) {
        std::cerr << "启动流失败" << std::endl;
        munmap(buffer, buffer_length);
        close(fd);
        return;
    }
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    timeval tv = {5, 0}; // 5秒超时
    if (select(fd + 1, &fds, NULL, NULL, &tv) <= 0) {
        printf("\nselect out time\n");
        return; // 超时或错误，重试
    }

    if (ioctl(fd, VIDIOC_DQBUF, &buf) < 0) {
        printf("\ncatch failed\n");
        return; // 捕获失败，跳过
    }
    printf("\nbuf.bytesused:%d width_ *height_*2:%d buf.length:%d\n",buf.bytesused,(width_ * height_ * 2),buf.length);
    if (buf.bytesused != width_ * height_ * 2) {
        std::cerr << "Error: Invalid YUYV frame size!" << std::endl;
        return;
    }
    if (buffer == nullptr || buffer == MAP_FAILED) 
    {
        printf("buffer error\n");
        return;
    }
    if (buf.length <= 0) 
    {
        printf("buffer length error: %d\n", buf.length);
        return;
    }
    cv::Mat yuyv_mat(height_, width_, CV_8UC2, buffer);
    cv::cvtColor(yuyv_mat, frame, cv::COLOR_YUV2BGR_YUYV);
    // 6. 清理资源
    ioctl(fd, VIDIOC_STREAMOFF, V4L2_BUF_TYPE_VIDEO_CAPTURE);
    munmap(buffer, buffer_length);
    close(fd);
}

int PrePrint::CreateImage(WrapImage *pWrapImg)
{	
	memset(pWrapImg, 0, sizeof(WrapImage));
	unsigned int ImgSize = width_ * height_ * 3;
	void *pVirBuff = (void *)malloc(ImgSize);
    if(nullptr == pVirBuff)
    {
        LOGE("pVirBuff is nullptr !!!\n");
        return -1;
    }
    memset(pVirBuff, 0, ImgSize);

    pWrapImg->ImgType = IMAGE_BGR24;
	pWrapImg->pImgBuffer = nullptr;    
	pWrapImg->ImgFd = -1;
    pWrapImg->atPlane[0].Width = width_;
    pWrapImg->atPlane[0].Height = height_;
    pWrapImg->atPlane[0].WStride = width_ * 3;
    pWrapImg->atPlane[0].HStride = height_;
    pWrapImg->atPlane[0].pVirBuffer = pVirBuff;
    pWrapImg->atPlane[0].pPhyBuffer = nullptr;

    return 0;
}
cv::Mat PrePrint::pre_convertToBGR(FrameImg *pFrame)
{
    if (!pFrame || !pFrame->WrapImg.atPlane[0].pVirBuffer) 
    {
        LOGE("convertToBGR: null frame or buffer\n");
        return cv::Mat();
    }
    
    WrapImage &WrapImg = pFrame->WrapImg;
    void *pVirBuff = WrapImg.atPlane[0].pVirBuffer;
    unsigned int ImgW = WrapImg.atPlane[0].Width;
    unsigned int ImgH = WrapImg.atPlane[0].Height;
    
    try 
	{
        switch (WrapImg.ImgType)
        {
        	case IMAGE_BGR24:
            	return cv::Mat(cv::Size(ImgW, ImgH), CV_8UC3, pVirBuff).clone();

        	case IMAGE_RGB24:
            	{
                	cv::Mat rgb(cv::Size(ImgW, ImgH), CV_8UC3, pVirBuff);
                	cv::Mat bgr;
                	cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
                	return bgr;
            	}

        	case IMAGE_NV12:
            	{
                	cv::Mat nv12(ImgH * 3/2, ImgW, CV_8UC1, pVirBuff);
                	cv::Mat bgr;
                	cv::cvtColor(nv12, bgr, cv::COLOR_YUV2BGR_NV12);
                	return bgr;
            	}

        	case IMAGE_NV21:
            	{
                	cv::Mat nv21(ImgH * 3/2, ImgW, CV_8UC1, pVirBuff);
                	cv::Mat bgr;
                	cv::cvtColor(nv21, bgr, cv::COLOR_YUV2BGR_NV21);
                	return bgr;
            	}

        	case IMAGE_I420:
            	{
                	cv::Mat i420(ImgH * 3/2, ImgW, CV_8UC1, pVirBuff);
                	cv::Mat bgr;
                	cv::cvtColor(i420, bgr, cv::COLOR_YUV2BGR_I420);
                	return bgr;
            	}

        	default:
            	LOGE("convertToBGR: unsupported format %d\n", WrapImg.ImgType);
            	return cv::Mat();
        }
    } 
	catch (const std::exception &e) 
	{
        LOGE("convertToBGR exception: %s\n", e.what());
        return cv::Mat();
    }
}