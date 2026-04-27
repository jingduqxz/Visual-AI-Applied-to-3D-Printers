#include <stdio.h>
#include <stdlib.h>
#include <string.h>  
#include <string>    

#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/time.h>

#include "util_tools.h"


int Util_MkDir(const char *pDir, int Mode)
{
    char Dir[256] = {0};
    char *p = NULL;
    char *pHeader = NULL;

    if(pDir && strlen(pDir) > 0)
    {
        strncpy(Dir, pDir, strlen(pDir));
        Dir[strlen(pDir)] = '\0';
    }
    else
    {
        return -1;
    }

    pHeader = p = Dir;
    /* skip root path */
    if (*p == '/')
    {
        p++;
    }
    while(*p != '\0')
    {
        if(*p == '/')
        {
            *p = '\0';
            if(0 != access(pHeader, F_OK))
            {
                if(0 != mkdir(pHeader, Mode))
                {
                    return -1;
                }
            }
            *p = '/';
        }
        p++;
    }

    if(0 != access(pHeader, F_OK))
    {
        if (0 != mkdir(pHeader, Mode))
        {
            return -1;
        }
        printf("mkdir %s\n", pHeader);
    }

    return 0;
}

/* 获取毫秒时间戳 */
long long Util_GetMillisecondTimeStamp()
{
    struct timeval curTv;
    gettimeofday(&curTv, NULL);

	//return ((long long)curTv.tv_sec * 1000) + ((long long)curTv.tv_usec / 1000);
    return static_cast<long long>(curTv.tv_sec) * 1000LL + static_cast<long long>(curTv.tv_usec) / 1000;
}

/* 获取日期 */
std::string Util_GetDateTime()
{
    time_t now = time(NULL);
    struct tm *tmNow = localtime(&now);
    char DateTime[32] = {0};
	/* 年月日时分秒 */
    snprintf(DateTime, sizeof(DateTime), "%04d-%02d-%02d-%02d-%02d-%02d", tmNow->tm_year + 1900,
			 tmNow->tm_mon + 1, tmNow->tm_mday, tmNow->tm_hour, tmNow->tm_min, tmNow->tm_sec);

    return(std::string(DateTime));
}

