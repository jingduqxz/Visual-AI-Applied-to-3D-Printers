#ifndef __HTTP_STREAMER_H__
#define __HTTP_STREAMER_H__

#include "opencv2/opencv.hpp"


int input_image_opencv(const cv::Mat &img_frame, int in_idx);


int start_http_streamer(int port = 8080, char *www_folder = (char *)"./www/", int incnt = 1);
int stop_http_streamer();

#endif /* #ifndef __HTTP_STREAMER_H__ */

