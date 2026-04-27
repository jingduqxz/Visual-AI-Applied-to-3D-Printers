#ifndef __UTIL_USBVIDEO_H__
#define __UTIL_USBVIDEO_H__

#include <atomic>
#include <thread>
#include <functional>
#include <vector>
#include <iostream>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <linux/videodev2.h>
#include <queue> 
#include <mutex>
#include <condition_variable>
#include <fstream>
#include <cstring>
#include <sys/ioctl.h>



class USBVideo {
public:
    
    USBVideo(const std::string& device, int width, int height,int id,std::function<void(const std::vector<uint8_t>& frame)> callback)
        : device_(device), width_(width), height_(height), id(id),callback(callback),stop_flag(false) {}
    ~USBVideo();
    void start();
    void stop();
private:
    void run();
    void run_single();
    std::string device_;
    int width_;
    int height_;
    std::thread thread_frame;
    std::atomic<bool> stop_flag;
    int id;
    int fd = -1;
    v4l2_buffer buf = {};
    void* buffer = MAP_FAILED;
    size_t buffer_length = 0;
    std::function<void(const std::vector<uint8_t>& frame)> callback;
};

#endif