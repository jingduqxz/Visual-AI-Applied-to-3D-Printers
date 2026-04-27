#include"util_usbvideo.h"

//std::atomic<int> current_producer_id{0};
std::atomic<int> current_producer_id{1};
std::mutex mtx_usbvideo;
std::condition_variable cv_usbvideo;

extern int puase_or_continue;

USBVideo::~USBVideo() 
{
    printf("\nenter ~\n");
    stop();
}
void USBVideo::start() 
{
    stop_flag = false;
    if(id == 0)
    {
        printf("\nstart 0 in single run\n");
        thread_frame = std::thread(&USBVideo::run_single, this);
    }
    else
    {
    thread_frame = std::thread(&USBVideo::run, this);
    }
}
void USBVideo::stop()
{
    printf("\nenter stop\n");
    stop_flag = true;
    cv_usbvideo.notify_all();
    if (thread_frame.joinable())
    {
        thread_frame.join();
    }
}
void USBVideo::run() 
{
    //printf("\nCameraCaptureThread id:%d\n",id);
    // 5. 循环捕获帧
    while (!stop_flag) 
    {    
        if(puase_or_continue == 1)
        {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }       
        std::unique_lock<std::mutex> lock(mtx_usbvideo);
        // 检查是否轮到自己发送
        //printf("\ncurrent_producer_id:%d id:%d\n",(int)current_producer_id,id);
        if (current_producer_id != id) 
        {
            cv_usbvideo.wait(lock, [this] { 
            return current_producer_id == id || stop_flag; 
            });
            if (stop_flag) 
            {
                printf("\nstop_flag\n");
                break;
            }
                
        }
        //printf("\nid %d id %d id %d  enter data\n",id,id,id);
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
            std::cerr << "启动流失败id:" <<id<< std::endl;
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
            continue; // 超时或错误，重试
        }

        if (ioctl(fd, VIDIOC_DQBUF, &buf) < 0) {
            printf("\ncatch failed\n");
            continue; // 捕获失败，跳过
        }
        // 回调处理帧数据
        if(callback)
        {
            //printf("\nenter callback\n");
            std::vector<uint8_t> frame(
            static_cast<uint8_t*>(buffer),
            static_cast<uint8_t*>(buffer) + buf.bytesused);
            callback(frame);
        }
        // 重新排队缓冲区    
        // if (ioctl(fd, VIDIOC_QBUF, &buf) < 0) {
        //     printf("\nVIDIOC_QBUF<0\n");
        //     break; // 严重错误，退出循环
        // }
        // 6. 清理资源
        ioctl(fd, VIDIOC_STREAMOFF, V4L2_BUF_TYPE_VIDEO_CAPTURE);
        munmap(buffer, buffer_length);
        close(fd);
        //current_producer_id = (current_producer_id + 1) % 3;
        current_producer_id = (current_producer_id == 1) ? 2 : 1;
        //printf("\n2222222 current_producer_id:%d\n",(int)current_producer_id);
        cv_usbvideo.notify_all();
        sleep(4);
        //std::this_thread::sleep_for(std::chrono::milliseconds(100)); 
    }
}

void USBVideo::run_single() 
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
        std::cerr << "启动流失败id:" <<id<< std::endl;
        munmap(buffer, buffer_length);
        close(fd);
        return;
    }
    while (!stop_flag) 
    {    
        if(puase_or_continue == 1)
        {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }       
        printf("\nid %d id %d id %d  enter data\n",id,id,id);
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        timeval tv = {5, 0}; // 5秒超时
        if (select(fd + 1, &fds, NULL, NULL, &tv) <= 0) {
            printf("\nselect out time\n");
            continue; // 超时或错误，重试
        }

        if (ioctl(fd, VIDIOC_DQBUF, &buf) < 0) {
            printf("\ncatch failed\n");
            continue; // 捕获失败，跳过
        }
        // 回调处理帧数据
        if(callback)
        {
            //printf("\nenter callback\n");
            std::vector<uint8_t> frame(
            static_cast<uint8_t*>(buffer),
            static_cast<uint8_t*>(buffer) + buf.bytesused);
            callback(frame);
        }
        // 重新排队缓冲区    
        if (ioctl(fd, VIDIOC_QBUF, &buf) < 0) {
            printf("\nVIDIOC_QBUF<0\n");
            break; // 严重错误，退出循环
        }
        sleep(6);
    }
        // 6. 清理资源
        ioctl(fd, VIDIOC_STREAMOFF, V4L2_BUF_TYPE_VIDEO_CAPTURE);
        munmap(buffer, buffer_length);
        close(fd);
}
