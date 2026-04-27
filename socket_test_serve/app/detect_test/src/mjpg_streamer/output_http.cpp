/*******************************************************************************
#                                                                              #
#      MJPG-streamer allows to stream JPG frames from an input-plugin          #
#      to several output plugins                                               #
#                                                                              #
#      Copyright (C) 2007 Tom Stöveken                                         #
#                                                                              #
# This program is free software; you can redistribute it and/or modify         #
# it under the terms of the GNU General Public License as published by         #
# the Free Software Foundation; version 2 of the License.                      #
#                                                                              #
# This program is distributed in the hope that it will be useful,              #
# but WITHOUT ANY WARRANTY; without even the implied warranty of               #
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the                #
# GNU General Public License for more details.                                 #
#                                                                              #
# You should have received a copy of the GNU General Public License            #
# along with this program; if not, write to the Free Software                  #
# Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA    #
#                                                                              #
*******************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <getopt.h>
#include <pthread.h>
#include <syslog.h>

#include <sys/types.h>
#include <sys/inotify.h>
#include <dirent.h>
#include <sys/stat.h>
#include <fcntl.h>

#include <linux/types.h>          /* for videodev2.h */
#include <linux/videodev2.h>

#include "mjpg_streamer.h"
#include "utils.h"
#include "httpd.h"

#include "http_streamer.h"

/* globals */
static globals global = {0};

#define OUTPUT_PLUGIN_NAME "HTTP output plugin"
/*
 * keep context for each server
 */
context servers[MAX_OUTPUT_PLUGINS];

/******************************************************************************
Description.: this will stop the server thread, client threads
              will not get cleaned properly, because they run detached and
              no pointer is kept. This is not a huge issue, because this
              funtion is intended to clean up the biggest mess on shutdown.
Input Value.: id determines which server instance to send commands to
Return Value: always 0
******************************************************************************/
int output_stop(int id)
{

    DBG("will cancel server thread #%02d\n", id);
    pthread_cancel(servers[id].threadID);

    return 0;
}

static int init_input(int incnt)
{
    int ret = 0;

    if(incnt > MAX_INPUT_PLUGINS)
    {
        LOG("incnt[%d] > MAX_INPUT_PLUGINS[%d]\n", incnt, MAX_INPUT_PLUGINS);
        return -1;
    }
    
    global.incnt = incnt;

    for(int idx = 0; idx < global.incnt; idx++)
    {
        if(pthread_mutex_init(&global.in[idx].db, nullptr) != 0)
        {
            LOG("could not initialize mutex variable\n");
            ret = -1;
            break;
        }

        if(pthread_cond_init(&global.in[idx].db_update, nullptr) != 0)
        {
            LOG("could not initialize condition variable\n");
            ret = -1;
            break;
        }
    }
    return ret;
}

static int stop_input()
{
    for(int idx = 0; idx < global.incnt; idx++)
    {
        /* 确保线程正常退出 */
        pthread_cond_broadcast(&global.in[idx].db_update);

        pthread_cond_destroy(&global.in[idx].db_update);
        pthread_mutex_destroy(&global.in[idx].db);
        std::vector<unsigned char> jpeg_buffer;
        jpeg_buffer.swap(global.in[idx].jpeg_buffer);
    }
    return 0;
}

int input_image_opencv(const cv::Mat &image, int in_idx)
{
    if(in_idx >= global.incnt)
    {
        LOG("incnt[%d] >= global.incnt[%d]\n", in_idx, global.incnt);
        return -1;
    }

    input * in = (input *)&global.in[in_idx];
    
    /* setup imencode options */
    std::vector<int> compression_params;
    compression_params.push_back(cv::IMWRITE_JPEG_QUALITY);
    compression_params.push_back(80); // 1-100

    /* copy JPG picture to global buffer */
    pthread_mutex_lock(&in->db);
    
    // take whatever Mat it returns, and write it to jpeg buffer
    imencode(".jpg", image, global.in[in_idx].jpeg_buffer, compression_params);
    
    // TODO: what to do if imencode returns an error?
    
    // std::vector is guaranteed to be contiguous
    in->buf = &global.in[in_idx].jpeg_buffer[0];
    in->size = global.in[in_idx].jpeg_buffer.size();
    
    /* signal fresh_frame */
    pthread_cond_broadcast(&in->db_update);
    pthread_mutex_unlock(&in->db);

    return 0;
}


int start_http_streamer(int port, char *www_folder, int incnt)
{
    /* ignore SIGPIPE (send by OS if transmitting to closed TCP sockets) */
    //signal(SIGPIPE, SIG_IGN);

    if(0 != init_input(incnt))
    {
        LOG("init_input failed !!!\n");
        return -1;
    }
    
    char *credentials = nullptr, *hostname = nullptr;
    char nocommands = 1;
    int id = 0;

    global.outcnt = 1;
    
    servers[id].id = id;
    servers[id].pglobal = &global;
    servers[id].conf.port = htons(port);
    servers[id].conf.hostname = hostname;
    servers[id].conf.credentials = credentials;
    servers[id].conf.www_folder = www_folder;
    servers[id].conf.nocommands = nocommands;

    printf("www-folder-path......: %s\n", (www_folder == nullptr) ? "disabled" : www_folder);
    printf("HTTP TCP port........: %d\n", port);
    printf("HTTP Listen Address..: %s\n", hostname);
    printf("username:password....: %s\n", (credentials == nullptr) ? "disabled" : credentials);
    printf("commands.............: %s\n", (nocommands) ? "disabled" : "enabled");

    /* create thread and pass context to thread function */
    pthread_create(&(servers[id].threadID), NULL, server_thread, &(servers[id]));
    pthread_detach(servers[id].threadID);
    
    return 0;
}

int stop_http_streamer()
{
    /* signal "stop" to threads */
    LOG("setting signal to stop\n");
    global.stop = 1;
    usleep(1000 * 1000);

    if(0 != stop_input())
    {
        LOG("stop_input failed !\n");
    }

    for(int idx = 0; idx < global.outcnt; idx++)
    {
        output_stop(idx);
    }
    return 0;
}
