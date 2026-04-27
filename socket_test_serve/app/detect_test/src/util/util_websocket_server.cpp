// util_websocket_server.cpp
#include "util_websocket_server.h"
#include <iostream>
#include <cstring>
#include <sstream>
#include <thread>
#include <chrono>
#include <algorithm>

// 协议数组
static struct lws_protocols protocols[] = {
    {
        "my-protocol",       // 协议名称
        WebSocketServer::callbackWrapper, // 静态回调包装函数
        0,                          // 每个会话的私有数据大小
        4096,                       // 接收缓冲区大小
        0,                          // 保留字段
        nullptr,                    // 用户数据指针
        0                           // TX 包大小限制
    },
    { nullptr, nullptr, 0, 0, 0, nullptr, 0 } // 终止标记
};

WebSocketServer::WebSocketServer(int port, const std::string& protocols_str)
    : m_port(port)
    , m_protocols(protocols_str) {
    // 初始化日志级别
    lws_set_log_level(LLL_ERR | LLL_WARN | LLL_NOTICE, nullptr);
}

WebSocketServer::~WebSocketServer() {
    stop();
    if (m_context) {
        lws_context_destroy(m_context);
        m_context = nullptr;
    }
}

void WebSocketServer::setMessageCallback(MessageCallback callback) {
    m_message_callback = callback;
}

void WebSocketServer::setConnectionCallback(ConnectionCallback callback) {
    m_connection_callback = callback;
}

void WebSocketServer::setDisconnectionCallback(DisconnectionCallback callback) {
    m_disconnection_callback = callback;
}

bool WebSocketServer::initContext() {
    struct lws_context_creation_info info;
    memset(&info, 0, sizeof(info));

    info.port = m_port;            // 监听端口
    info.protocols = protocols;    // 支持的协议
    info.gid = -1;
    info.uid = -1;
    
    // 关键修复：设置用户数据
    info.user = this;  // 保存 this 指针，以便在回调中获取实例
    
    info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;

    // 设置连接超时等
    info.ka_time = 60;      // 保活时间
    info.ka_probes = 4;     // 保活探测次数
    info.ka_interval = 10;  // 保活间隔

    // 如果需要绑定到特定接口
    info.iface = nullptr;   // nullptr 表示监听所有接口

    m_context = lws_create_context(&info);
    
    // 添加调试信息
    if (m_context) {
        std::cout << "[DEBUG] 上下文创建成功，用户数据已设置" << std::endl;
    } else {
        std::cerr << "[ERROR] 创建上下文失败" << std::endl;
    }
    
    return m_context != nullptr;
}
bool WebSocketServer::start() {
    if (!m_context && !initContext()) {
        std::cerr << "Failed to create libwebsockets context." << std::endl;
        return false;
    }

    m_running = true;
    std::cout << "WebSocket server started on port " << m_port << std::endl;
    return true;
}

void WebSocketServer::stop() {
    m_running = false;
    // 等待一小段时间让事件循环自然退出
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

bool WebSocketServer::sendText(int client_id, const std::string& message) {
    std::lock_guard<std::mutex> lock(m_clients_mutex);
    
    auto it = m_clients.find(client_id);
    if (it == m_clients.end() || !it->second->wsi) {
        std::cerr << "Client " << client_id << " not found or not connected." << std::endl;
        return false;
    }

    {
        std::lock_guard<std::mutex> queue_lock(it->second->queue_mutex);
        it->second->send_queue.push_back(message);
    }

    // 请求一个可写回调
    lws_callback_on_writable(it->second->wsi);
    return true;
}

int WebSocketServer::broadcast(const std::string& message) {
    std::lock_guard<std::mutex> lock(m_clients_mutex);
    
    int success_count = 0;
    for (auto& pair : m_clients) {
        if (pair.second->wsi) {
            std::lock_guard<std::mutex> queue_lock(pair.second->queue_mutex);
            pair.second->send_queue.push_back(message);
            lws_callback_on_writable(pair.second->wsi);
            success_count++;
        }
    }
    
    return success_count;
}

bool WebSocketServer::isRunning() const {
    return m_running.load();
}

size_t WebSocketServer::getClientCount() const {
    std::lock_guard<std::mutex> lock(m_clients_mutex);
    return m_clients.size();
}

void WebSocketServer::disconnectClient(int client_id) {
    std::lock_guard<std::mutex> lock(m_clients_mutex);
    
    auto it = m_clients.find(client_id);
    if (it != m_clients.end() && it->second->wsi) {
        // 触发关闭回调
        lws_callback_on_writable(it->second->wsi);
    }
}

int WebSocketServer::allocateClientId() {
    return m_next_client_id++;
}


int WebSocketServer::service(int timeout_ms) {
    if (!m_context || !m_running) {
        return -1;
    }
    return lws_service(m_context, timeout_ms);
}

void WebSocketServer::run() {
    if (!m_context) {
        std::cerr << "Cannot run: context not initialized." << std::endl;
        return;
    }
    
    m_running = true;
    std::cout << "WebSocket server event loop started." << std::endl;
    
    int ret = 0;
    while (m_running && ret >= 0) {
        ret = service(50);
    }
    
    std::cout << "WebSocket server event loop stopped." << std::endl;
}

// 静态包装函数
int WebSocketServer::callbackWrapper(struct lws* wsi,
                                     enum lws_callback_reasons reason,
                                     void* user, void* in, size_t len) {
    // 获取上下文
    struct lws_context* context = lws_get_context(wsi);
    if (!context) {
        std::cerr << "[ERROR] 无法获取上下文" << std::endl;
        return 0;
    }
    
    // 获取用户数据（WebSocketServer 实例）
    void* user_data = lws_context_user(context);
    if (!user_data) {
        std::cerr << "[ERROR] 上下文用户数据为空" << std::endl;
        return 0;
    }
    
    WebSocketServer* server = static_cast<WebSocketServer*>(user_data);
    return server->handleCallback(wsi, reason, in, len);
}

// 实际的回调处理
int WebSocketServer::handleCallback(struct lws* wsi,
                                    enum lws_callback_reasons reason,
                                    void* in, size_t len) {
    switch (reason) {
        case LWS_CALLBACK_ESTABLISHED: {
            // 新客户端连接建立
            int client_id = allocateClientId();
            
            auto client_info = std::make_shared<ClientInfo>();
            client_info->wsi = wsi;
            
            {
                std::lock_guard<std::mutex> lock(m_clients_mutex);
                m_clients[client_id] = client_info;
            }
            
            // 设置用户数据，方便后续查找
            lws_set_opaque_user_data(wsi, new int(client_id));
            
            std::cout << "Client " << client_id << " connected. Total clients: " 
                      << m_clients.size() << std::endl;
            
            if (m_connection_callback) {
                m_connection_callback(client_id);
            }
            break;
        }

        case LWS_CALLBACK_RECEIVE: {
            // 接收客户端消息
            int* p_client_id = static_cast<int*>(lws_get_opaque_user_data(wsi));
            if (p_client_id) {
                int client_id = *p_client_id;
                std::string message(static_cast<const char*>(in), len);
                
                std::cout << "Received from AI " << client_id << ": " << message << std::endl;
                
                                // ========== 新增：心跳处理 ==========
                // 检查是否是心跳消息
                if (message == "ping") {
                    std::cout << "[Heartbeat] Client " << client_id 
                              << " sent ping, replying pong" << std::endl;
                    
                    // 回复pong
                    std::string pong_response = "pong";
                    
                    // 将pong消息加入发送队列
                    std::lock_guard<std::mutex> lock(m_clients_mutex);
                    auto it = m_clients.find(client_id);
                    if (it != m_clients.end()) {
                        std::lock_guard<std::mutex> queue_lock(it->second->queue_mutex);
                        it->second->send_queue.push_back(pong_response);
                    }
                    
                    // 请求可写回调
                    lws_callback_on_writable(wsi);
                    
                    // 心跳处理完成，直接返回，不调用用户回调
                    break;
                }

                if (m_message_callback) {
                    m_message_callback(client_id, message);
                }
            }
            break;
        }

        case LWS_CALLBACK_SERVER_WRITEABLE: {
            // 可以发送数据了
            int* p_client_id = static_cast<int*>(lws_get_opaque_user_data(wsi));
            if (p_client_id) {
                int client_id = *p_client_id;
                
                std::lock_guard<std::mutex> lock(m_clients_mutex);
                auto it = m_clients.find(client_id);
                if (it != m_clients.end()) {
                    std::lock_guard<std::mutex> queue_lock(it->second->queue_mutex);
                    if (!it->second->send_queue.empty()) {
                        std::string& msg = it->second->send_queue.front();
                        
                        // 分配发送缓冲区
                        unsigned char* buf = new unsigned char[LWS_PRE + msg.size()];
                        unsigned char* p = &buf[LWS_PRE];
                        
                        // 复制数据
                        memcpy(p, msg.data(), msg.size());
                        
                        // 发送
                        int n = lws_write(wsi, p, msg.size(), LWS_WRITE_TEXT);
                        if (n < static_cast<int>(msg.size())) {
                            std::cerr << "Partial write occurred to client " << client_id << std::endl;
                        }
                        
                        delete[] buf;
                        it->second->send_queue.erase(it->second->send_queue.begin());
                    }
                }
            }
            break;
        }

        case LWS_CALLBACK_CLOSED: {
            // 客户端断开连接
            int* p_client_id = static_cast<int*>(lws_get_opaque_user_data(wsi));
            if (p_client_id) {
                int client_id = *p_client_id;
                
                {
                    std::lock_guard<std::mutex> lock(m_clients_mutex);
                    m_clients.erase(client_id);
                }
                
                std::cout << "Client " << client_id << " disconnected. Total clients: " 
                          << m_clients.size() << std::endl;
                
                if (m_disconnection_callback) {
                    m_disconnection_callback(client_id);
                }
                
                // 清理用户数据
                delete p_client_id;
            }
            break;
        }

        default:
            break;
    }
    return 0;
}