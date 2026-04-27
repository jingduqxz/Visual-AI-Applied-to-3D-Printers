#ifndef __UTIL_TOOLS_H__
#define __UTIL_TOOLS_H__

#include <time.h>
#include <string>
#include <vector>

//创建目录
int Util_MkDir(const char *pDir, int Mode = 0777);


/* 获取毫秒时间戳 */
long long Util_GetMillisecondTimeStamp();

/* 获取当前日期和时间字符串 */
std::string Util_GetDateTime();


#endif //#ifndef __UTIL_TOOLS_H__
