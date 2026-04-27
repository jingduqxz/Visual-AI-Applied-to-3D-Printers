#ifndef __UTIL_PREPRINT_H__
#define __UTIL_PREPRINT_H__

#include"util_usbvideo.h"
#include "util_frame.h"
#include "util_image_show.h"
#include "algo_interface.h"
#include "http_streamer.h"



class PrePrint
{
public:
    PrePrint() = default;
    ~PrePrint() = default;
    int Check_PrePrint(const std::string &strCfg,int video_change, int check, std::string boardtype);

private:
    void get_frame(cv::Mat& frame);
    int CreateImage(WrapImage *pWrapImg);
    cv::Mat pre_convertToBGR(FrameImg *pFrame);
private:
    int m_AlgoType{0};
    std::string device_ = "/dev/video51";
    int width_ = 1920;
    int height_ = 1080;
    int fd = -1;
    v4l2_buffer buf = {};
    void* buffer = MAP_FAILED;
    size_t buffer_length = 0;
    cv::Mat framepre;
    std::unique_ptr<AlgoInterface> singleAlgoInstance = std::make_unique<AlgoFramework>();
    int m_check{0};//0是board 1是异物

    void SetResultOnView(const std::vector<ObjInfo>& objects);
};





















#endif
