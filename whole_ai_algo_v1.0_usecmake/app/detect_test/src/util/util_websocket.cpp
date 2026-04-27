// util_websocket.cpp
#include "util_websocket.h"
#include <iostream>
#include <cstring>
#include <sstream>
#include <thread>
#include <chrono>
#include <algorithm>

// libwebsockets 支持的标准协议数组
static struct lws_protocols protocols[] = {
    {
        "my-protocol",              // 协议名称，可自定义，需与连接信息匹配
        WebSocketClient::callbackWrapper, // 静态回调包装函数
        0,                          // 每个会话的私有数据大小
        4096,                       // 接收缓冲区大小
        0,                          // 保留字段
        nullptr,                    // 用户数据指针
        0                           // TX 包大小限制 (0=无限制)
    },
    { nullptr, nullptr, 0, 0, 0, nullptr, 0 } // 终止标记
};

WebSocketClient::WebSocketClient(const std::string& server_address,
                                 int server_port,
                                 const std::string& path)
    : m_server_address(server_address)
    , m_server_port(server_port)
    , m_path(path)
    ,m_should_reconnect(true)
    , m_waiting_for_pong(false)      // 初始不等待
    , m_ping_interval_ms(30000)       // 30秒发一次ping
    , m_pong_timeout_ms(10000) {     // 10秒无响应算超时
    lws_set_log_level(LLL_ERR | LLL_WARN | LLL_NOTICE, nullptr);

    // 初始化时间
    auto now = std::chrono::steady_clock::now();
    m_last_ping_time = now;
    m_last_pong_time = now;
}

WebSocketClient::~WebSocketClient() {
    stop();
    if (m_context) {
        lws_context_destroy(m_context);
        m_context = nullptr;
    }
}

void WebSocketClient::setMessageCallback(MessageCallback callback) {
    m_message_callback = callback;
}

bool WebSocketClient::initContext() {
    struct lws_context_creation_info info;
    memset(&info, 0, sizeof(info));

    info.port = CONTEXT_PORT_NO_LISTEN;
    info.protocols = protocols;
    info.gid = -1;
    info.uid = -1;
    info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;

    // 设置连接超时等（单位：秒）
    info.ka_time = 10;      // 保活时间
    info.ka_probes = 3;     // 保活探测次数
    info.ka_interval = 5;   // 保活间隔

    m_context = lws_create_context(&info);
    return m_context != nullptr;
}

bool WebSocketClient::connect() {
    if (!m_context && !initContext()) {
        std::cerr << "Failed to create libwebsockets context." << std::endl;
        return false;
    }

    // 准备连接信息
    struct lws_client_connect_info connect_info = {0};
    connect_info.context = m_context;
    connect_info.address = m_server_address.c_str();
    connect_info.port = m_server_port;
    connect_info.path = m_path.c_str();
    connect_info.host = connect_info.address;
    connect_info.origin = connect_info.address;
    connect_info.protocol = protocols[0].name; 
    connect_info.ssl_connection = 0;
    connect_info.userdata = this;              

    m_wsi = lws_client_connect_via_info(&connect_info);
    if (!m_wsi) {
        std::cerr << "Failed to initiate connection to "
                  << m_server_address << ":" << m_server_port << std::endl;
        return false;
    }

    std::cout << "Connection initiated to " << m_server_address
              << ":" << m_server_port << m_path << std::endl;
    m_running = true;
    m_last_attempt_time = std::chrono::steady_clock::now();
    return true;
}

void WebSocketClient::disconnect() {
    m_connected = false;
    m_running = false;
    if (m_wsi) {
        lws_callback_on_writable(m_wsi);
    }
}

// void WebSocketClient::runEventLoop() {
//     if (!m_context) {
//         std::cerr << "Context not initialized. Call connect() first." << std::endl;
//         return;
//     }

//     std::cout << "WebSocket event loop started." << std::endl;
//     int ret = 0;
//     while (m_running && ret >= 0) {
//         // 非阻塞服务，超时时间设为 50ms
//         ret = lws_service(m_context, 50);
//     }
//     std::cout << "WebSocket event loop stopped." << std::endl;
// }

void WebSocketClient::runEventLoop() {
    if (!m_context) {
        std::cerr << "Context not initialized. Call connect() first." << std::endl;
        return;
    }

    std::cout << "WebSocket event loop started." << std::endl;
    int ret = 0;
    
    //重连相关变量
    auto last_reconnect_time = std::chrono::steady_clock::now();
    const int RECONNECT_INTERVAL_MS = 3000;  // 3秒重连间隔
    
    while (m_running) {
        // 非阻塞服务，超时时间设为 50ms
        ret = lws_service(m_context, 50);

        if (ret < 0) {
            std::cerr << "lws_service returned error: " << ret << std::endl;
            if (!m_should_reconnect) break;  // 不重连则退出
        }
        
        auto now = std::chrono::steady_clock::now();
        // === 简单心跳检测 ===
        // 每秒检查一次，避免频繁检查
        static auto last_heartbeat_check = now;
        auto time_since_last_check = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - last_heartbeat_check).count();
        
        if (time_since_last_check >= 1000) {  // 每秒检查一次
            checkAndLogHeartbeat();
            last_heartbeat_check = now;
        }

        
        //检查连接状态，断开则自动重连
        if (!m_connected && m_running && m_should_reconnect) {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - last_reconnect_time).count();
            
            if (elapsed >= RECONNECT_INTERVAL_MS) {
                std::cout << "Attempting to reconnect..." << std::endl;
                
                // 重置心跳状态
                m_waiting_for_pong = false;
                m_last_ping_time = now;
                m_last_pong_time = now;


                // 尝试重新连接
                if (m_wsi) {
                    m_wsi = nullptr;  // 重置连接
                }
                
                // 重新连接
                struct lws_client_connect_info connect_info = {0};
                connect_info.context = m_context;
                connect_info.address = m_server_address.c_str();
                connect_info.port = m_server_port;
                connect_info.path = m_path.c_str();
                connect_info.host = connect_info.address;
                connect_info.origin = connect_info.address;
                connect_info.protocol = protocols[0].name; 
                connect_info.ssl_connection = 0;
                connect_info.userdata = this;
                
                m_wsi = lws_client_connect_via_info(&connect_info);
                if (m_wsi) {
                    std::cout << "Reconnection initiated." << std::endl;
                } else {
                    std::cerr << "Reconnection failed. Will retry in " 
                              << (RECONNECT_INTERVAL_MS/1000.0) << " seconds." << std::endl;
                }
                
                last_reconnect_time = now;
            }
        }
    }
    
    std::cout << "WebSocket event loop stopped." << std::endl;
}

void WebSocketClient::stop() {
    m_should_reconnect = false;  //停止时禁止重连
    m_running = false;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

bool WebSocketClient::sendText(const std::string& message) {
    if (!m_connected || !m_wsi) {
        std::cerr << "Cannot send: Not connected." << std::endl;
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(m_queue_mutex);
        m_send_queue.push_back(message);
    }

    // 请求一个可写回调
    lws_callback_on_writable(m_wsi);
    return true;
}

bool WebSocketClient::isConnected() const {
    return m_connected.load();
}

// 静态包装函数
int WebSocketClient::callbackWrapper(struct lws* wsi,
                                     enum lws_callback_reasons reason,
                                     void* user, void* in, size_t len) {
    // 从连接的用户数据中获取 WebSocketClient 实例
    WebSocketClient* client = static_cast<WebSocketClient*>(user);
    if (client) {
        return client->handleCallback(wsi, reason, in, len);
    }
    return 0;
}

// 实际的回调处理
int WebSocketClient::handleCallback(struct lws* wsi,
                                    enum lws_callback_reasons reason,
                                    void* in, size_t len) {
    switch (reason) {
        case LWS_CALLBACK_CLIENT_ESTABLISHED:
            std::cout << "WebSocket connection established." << std::endl;
            m_connected = true;

            m_waiting_for_pong = false;  // 重置心跳状态
            m_last_ping_time = std::chrono::steady_clock::now();
            m_last_pong_time = std::chrono::steady_clock::now();
            break;

        case LWS_CALLBACK_CLIENT_RECEIVE: {
            // 接收消息
            std::string message(static_cast<const char*>(in), len);
            std::cout << "Received: " << message << std::endl;

            // === 新增：检查是否是pong响应 ===
            if (message.find("pong") != std::string::npos || 
                message.find("PONG") != std::string::npos) 
            {
                m_last_pong_time = std::chrono::steady_clock::now();
                m_waiting_for_pong = false;
                std::cout << "[Heartbeat] Received pong response" << std::endl;
            } 
            else 
            {
                if (m_message_callback) 
                {
                    m_message_callback(message);
                }
            }
            break;
        }

        case LWS_CALLBACK_CLIENT_WRITEABLE: {
            // 可以发送数据了
            std::lock_guard<std::mutex> lock(m_queue_mutex);
            if (!m_send_queue.empty()) {
                std::string& msg = m_send_queue.front();

                // 分配发送缓冲区（LWS_PRE 是库要求的头部预留空间）
                unsigned char* buf = new unsigned char[LWS_PRE + msg.size()];
                unsigned char* p = &buf[LWS_PRE];

                // 复制数据
                memcpy(p, msg.data(), msg.size());

                // 发送
                int n = lws_write(wsi, p, msg.size(), LWS_WRITE_TEXT);
                if (n < static_cast<int>(msg.size())) {
                    std::cerr << "Partial write occurred." << std::endl;
                }

                delete[] buf;
                m_send_queue.erase(m_send_queue.begin());
            }
            break;
        }

        case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
            std::cerr << "Connection error." << std::endl;
            m_connected = false;
            //m_running = false;
            m_wsi = nullptr;  //重置连接

            // === 新增：重置心跳状态 ===
            m_waiting_for_pong = false;

            break;

        case LWS_CALLBACK_CLIENT_CLOSED:
            std::cout << "Connection closed by server." << std::endl;
            m_connected = false;
           // m_running = false;
           m_wsi = nullptr;

            // === 新增：重置心跳状态 ===
            m_waiting_for_pong = false;

            break;

        default:
            break;
    }
    return 0;
}


bool WebSocketClient::shouldSendPing() const {
    if (!m_connected || m_waiting_for_pong) {
        return false;
    }
    
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - m_last_ping_time).count();
    
    return elapsed >= m_ping_interval_ms;
}

bool WebSocketClient::isHeartbeatTimeout() const {
    if (!m_waiting_for_pong) {
        return false;
    }
    
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - m_last_ping_time).count();
    
    return elapsed >= m_pong_timeout_ms;
}

void WebSocketClient::sendPing() {
    if (!m_connected || !m_wsi) {
        std::cout << "[Heartbeat] Cannot send ping: not connected" << std::endl;
        return;
    }
    
    // 发送一个简单的ping消息
    std::string ping_msg = "ping";
    
    unsigned char* buf = new unsigned char[LWS_PRE + ping_msg.size()];
    unsigned char* p = &buf[LWS_PRE];
    memcpy(p, ping_msg.data(), ping_msg.size());
    
    int n = lws_write(m_wsi, p, ping_msg.size(), LWS_WRITE_TEXT);
    delete[] buf;
    
    if (n == static_cast<int>(ping_msg.size())) {
        m_last_ping_time = std::chrono::steady_clock::now();
        m_waiting_for_pong = true;
        std::cout << "[Heartbeat] Sent ping" << std::endl;
    } else {
        std::cout << "[Heartbeat] Failed to send ping" << std::endl;
    }
}

// 只检查并打印状态，不进行任何操作
void WebSocketClient::checkAndLogHeartbeat() {
    if (!m_connected) {
        return;  // 未连接时不检测
    }
    
    auto now = std::chrono::steady_clock::now();
    
    // 1. 检查是否需要发送ping
    if (shouldSendPing()) {
        sendPing();
    }
    
    // 2. 检查是否心跳超时
    if (isHeartbeatTimeout()) {
        auto timeout_seconds = m_pong_timeout_ms / 1000.0;
        std::cout << "[Heartbeat Warning] No pong response for " 
                  << timeout_seconds << " seconds, connection may be dead" << std::endl;
        
        // 重置状态，避免重复打印
        m_waiting_for_pong = false;
        m_last_ping_time = now;  // 重置ping时间，避免立即再次发送
    }
}