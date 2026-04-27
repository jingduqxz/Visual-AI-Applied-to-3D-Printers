#include "util_preprint.h"

#include "util_websocket.h"
extern WebSocketClient client;

struct FrameImgDeleter {
    void operator()(FrameImg* p) {
        if (p) {
            // 释放WrapImage内部资源
            for (int i = 0; i < 4; i++) {
                if (p->WrapImg.atPlane[i].pVirBuffer) {
                    free(p->WrapImg.atPlane[i].pVirBuffer);
                }
            }
            if (p->WrapImg.pImgBuffer) {
                free(p->WrapImg.pImgBuffer);
            }
            if (p->WrapImg.ImgFd > 0) {
                close(p->WrapImg.ImgFd);
            }
            delete p;
        }
    }
};

int PrePrint::Check_PrePrint(const std::string &strCfg,int video_change, int check, std::string boardtype)
{
    std::cout<<"device_"<<device_<<"width_"<<width_<<"height_"<<height_<<std::endl;
    if(1 == video_change)
    {
        get_frame(framepre);
    }
    else
    {
        cv::Mat image_in;
        if (1 == check)
        {
            image_in = cv::imread("/home/lyt/foreing.jpg");
            m_check = 1;
        }
        else
        {
            image_in = cv::imread("/home/lyt/board.jpg");
            m_check = 0;
        }
        if (image_in.empty()) {
    printf("错误: 无法读取图片文件！路径=%s\n", 
           (1 == check) ? "/home/lyt/foreing.jpg" : "/home/lyt/board.jpg");
    printf("当前目录: ");
    system("pwd");
    printf("文件列表: ");
    system("ls -la /home/lyt/*.jpg 2>/dev/null || echo '无jpg文件'");
    return -1; // 或处理错误
}

printf("DEBUG: 图片尺寸=%dx%d, 目标尺寸=%dx%d\n", 
       image_in.cols, image_in.rows, width_, height_);

// 添加目标尺寸检查
if (width_ <= 0 || height_ <= 0) {
    printf("错误: 目标尺寸无效 %dx%d\n", width_, height_);
    return -1;
}
        cv::resize(image_in, framepre, cv::Size(width_, height_));
    }
    if(framepre.empty())
    {
        printf("\nframepre error empty\n");
        return -1;
    }
    
    singleAlgoInstance->SetResultCallback([this](const std::vector<ObjInfo>& objects) {this->SetResultOnView(objects);});

    std::unique_ptr<FrameImg, FrameImgDeleter> pFramepre(new FrameImg());
    memset(pFramepre.get(), 0, sizeof(FrameImg));

    if (0 != CreateImage(&pFramepre->WrapImg))
    {
        LOGE("single CreateImage Fail !!!\n");
        return -1;
    }
    //缓冲区和虚拟地址皆没有数据，则退出
    if(nullptr == pFramepre.get()->WrapImg.pImgBuffer && nullptr == pFramepre.get()->WrapImg.atPlane[0].pVirBuffer)
    {
        LOGE("pFramepre->WrapImg.atPlane[0].pVirBuffer is nullptr !!!\n");
        return -1;
    }	
    uint8_t *pDstBGR = (uint8_t *)pFramepre.get()->WrapImg.atPlane[0].pVirBuffer;
    memcpy((void *)pDstBGR, framepre.data, width_ * height_ * 3);
    printf("\npFramepre->WrapImg.atPlane[0].Width:%d pFramepre->WrapImg.atPlane[0].Height:%d\n",pFramepre.get()->WrapImg.atPlane[0].Width,pFramepre.get()->WrapImg.atPlane[0].Height);
    pFramepre.get()->WrapImg.ImgType = IMAGE_BGR24;
    pFramepre.get()->WrapImg.atPlane[0].Width = width_;
    pFramepre.get()->WrapImg.atPlane[0].Height = height_;
    pFramepre.get()->WrapImg.atPlane[0].WStride = width_ * 3;
    pFramepre.get()->WrapImg.atPlane[0].HStride = height_;
    
    cv::Mat bgr = pre_convertToBGR(pFramepre.get());

    singleAlgoInstance->startAlgoSingle(strCfg,pFramepre.get(),boardtype);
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
	

	json jsRoot;
	jsRoot["timeStamp"] = Util_GetDateTime();
    jsRoot["eventResult"] = std::string("normal");
    std::string strEventType;
    if(1 == m_check)
    {
        jsRoot["imgPath"] = std::string("/home/lyt/wrong_save/foreing_matter.jpg");
        strEventType = std::string("foreign_matter");
    }
    else
    {
        jsRoot["imgPath"] = std::string("/home/lyt/wrong_save/board.jpg");
        strEventType = std::string("board_type");
    }
    jsRoot["eventType"] = strEventType;

	if (objects.size() > 0)
	{
		for (int idx = 0; idx < (int)objects.size(); idx++)
		{
			/* 判断结果满足异物条件 */
			if (0 == strcmp(objects[idx].LabelName,"Possible_ForeignMatter"))
			{
                /* 可能有异物 */
				jsRoot["eventResult"] = std::string("Possible_ForeignMatter");
				break;
			}
			else if (0 == strcmp(objects[idx].LabelName,"ForeignMatter"))
			{
				/* 确定有异物 */
				jsRoot["eventResult"] = std::string("ForeignMatter");
				break;
			}
            else if(0 == strcmp(objects[idx].LabelName,"match"))
            {
                jsRoot["eventResult"] = std::string("match");
				break;
            }
            else if(0 == strcmp(objects[idx].LabelName,"mismatch"))
            {
                jsRoot["eventResult"] = std::string("mismatch");
				break;
            }
		}
	}
    std::string even_send = jsRoot.dump();
    std::cout << "send pre message:" << even_send << std::endl;
    if(!even_send.empty())
    {
		if (!client.sendText(even_send)) 
        {
            std::cerr << "send error !" << std::endl;
		}
	}
    if(1 == m_check)
    {
        bool success = cv::imwrite("/home/lyt/wrong_save/foreing_matter.jpg", framepre);
        printf("\npre imwrite success:%d\n",success);
    }
    else
    {
        bool success = cv::imwrite("/home/lyt/wrong_save/board.jpg", framepre);
        printf("\npre imwrite success:%d\n",success);
    }			
    // cv::imshow("detect result", framepre);
	// cv::waitKey(0);
}

void PrePrint::get_frame(cv::Mat& frame)
{
    // 在函数开头声明所有变量
    int fd = -1;
    void* buffer = MAP_FAILED;
    size_t buffer_length = 0;
    struct v4l2_buffer buf = {};
    struct v4l2_format fmt = {};
    struct v4l2_requestbuffers req = {};
    fd_set fds;
    timeval tv = {5, 0};
    v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    cv::Mat yuyv_mat;

    printf("DEBUG: get_frame called, frame empty: %d\n", frame.empty());
    frame.release();
    printf("DEBUG: after release, frame empty: %d\n", frame.empty());
    
    // 1. 打开设备
    fd = open(device_.c_str(), O_RDWR);
    if (fd < 0) {
        std::cerr << "无法打开设备: " << device_ << std::endl;
        goto cleanup;
    }
    
    // 2. 设置格式
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = width_;
    fmt.fmt.pix.height = height_;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;
    
    if (ioctl(fd, VIDIOC_S_FMT, &fmt) < 0) {
        std::cerr << "设置格式失败" << std::endl;
        goto cleanup;
    }
    
    // 3. 初始化缓冲区
    memset(&req, 0, sizeof(req));
    req.count = 1;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    
    if (ioctl(fd, VIDIOC_REQBUFS, &req) < 0) {
        std::cerr << "请求缓冲区失败" << std::endl;
        goto cleanup;
    }
    
    // 4. 查询缓冲区
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index = 0;
    
    if (ioctl(fd, VIDIOC_QUERYBUF, &buf) < 0) {
        std::cerr << "查询缓冲区失败" << std::endl;
        goto cleanup;
    }
    
    buffer_length = buf.length;
    buffer = mmap(NULL, buffer_length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, buf.m.offset);
    if (buffer == MAP_FAILED) {
        std::cerr << "内存映射失败" << std::endl;
        goto cleanup;
    }
    
    // 5. 启动流
    if (ioctl(fd, VIDIOC_QBUF, &buf) < 0) {
        std::cerr << "缓冲区入队失败" << std::endl;
        goto cleanup;
    }
    
    if (ioctl(fd, VIDIOC_STREAMON, &type) < 0) {
        std::cerr << "启动流失败" << std::endl;
        goto cleanup;
    }
    
    // 6. 等待数据
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    
    if (select(fd + 1, &fds, NULL, NULL, &tv) <= 0) {
        printf("\nselect out time\n");
        goto cleanup;
    }
    
    if (ioctl(fd, VIDIOC_DQBUF, &buf) < 0) {
        printf("\ncatch failed\n");
        goto cleanup;
    }
    
    // 7. 检查数据
    printf("\nbuf.bytesused:%d width_ *height_*2:%d buf.length:%d\n",
           buf.bytesused, (width_ * height_ * 2), buf.length);
    
    if (buf.bytesused != width_ * height_ * 2) {
        std::cerr << "Error: Invalid YUYV frame size!" << std::endl;
        goto cleanup;
    }
    
    if (buffer == nullptr || buffer == MAP_FAILED) {
        printf("buffer error\n");
        goto cleanup;
    }
    
    if (buf.length <= 0) {
        printf("buffer length error: %d\n", buf.length);
        goto cleanup;
    }
    
    // 8. 转换图像
    yuyv_mat = cv::Mat(height_, width_, CV_8UC2, buffer).clone(); 
    cv::cvtColor(yuyv_mat, frame, cv::COLOR_YUV2BGR_YUYV);
    
cleanup:
    // 9. 清理资源
    if (fd >= 0) {
        ioctl(fd, VIDIOC_STREAMOFF, V4L2_BUF_TYPE_VIDEO_CAPTURE);
    }
    
    if (buffer != MAP_FAILED && buffer != nullptr) {
        munmap(buffer, buffer_length);
    }
    
    if (fd >= 0) {
        close(fd);
    }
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