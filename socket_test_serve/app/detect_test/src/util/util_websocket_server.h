// util_websocket_server.h
#ifndef UTIL_WEBSOCKET_SERVER_H
#define UTIL_WEBSOCKET_SERVER_H

#include <string>
#include <functional>
#include <atomic>
#include <mutex>
#include <vector>
#include <map>
#include <memory>

// libwebsockets 的主要头文件
#include <libwebsockets.h>

/**
 * @brief WebSocket 服务器类，基于 libwebsockets 库
 *        用于接受客户端连接并进行双向通信
 */
class WebSocketServer {
public:
    // 定义消息接收回调的类型
    using MessageCallback = std::function<void(int client_id, const std::string& message)>;
    using ConnectionCallback = std::function<void(int client_id)>;
    using DisconnectionCallback = std::function<void(int client_id)>;

    /**
     * @brief 构造函数
     * @param port 监听端口，例如 8080
     * @param protocols 支持的协议列表，默认为空表示支持所有
     */
    explicit WebSocketServer(int port = 8080, const std::string& protocols = "");
    
    ~WebSocketServer();

    /**
     * @brief 设置接收到消息时的回调函数
     */
    void setMessageCallback(MessageCallback callback);
    
    /**
     * @brief 设置新连接建立时的回调函数
     */
    void setConnectionCallback(ConnectionCallback callback);
    
    /**
     * @brief 设置连接断开时的回调函数
     */
    void setDisconnectionCallback(DisconnectionCallback callback);

    /**
     * @brief 启动服务器
     * @return 启动是否成功
     */
    bool start();

    /**
     * @brief 停止服务器
     */
    void stop();

    /**
     * @brief 向指定客户端发送文本消息
     * @param client_id 客户端ID
     * @param message 要发送的字符串
     * @return 发送是否成功
     */
    bool sendText(int client_id, const std::string& message);

    /**
     * @brief 向所有连接的客户端广播消息
     * @param message 要广播的字符串
     * @return 成功发送的客户端数量
     */
    int broadcast(const std::string& message);

    /**
     * @brief 检查服务器是否正在运行
     */
    bool isRunning() const;

    /**
     * @brief 获取连接的客户端数量
     */
    size_t getClientCount() const;

    /**
     * @brief 断开指定客户端的连接
     */
    void disconnectClient(int client_id);

    // libwebsockets 回调函数的静态包装
    static int callbackWrapper(struct lws* wsi,
                               enum lws_callback_reasons reason,
                               void* user, void* in, size_t len);
    struct lws_context* getContext() const { return m_context; }
    int service(int timeout_ms = 50);
    void run();
private:
    // 客户端连接信息
    struct ClientInfo {
        struct lws* wsi = nullptr;
        std::vector<std::string> send_queue;
        std::mutex queue_mutex;
    };



    // 实际的回调处理函数
    int handleCallback(struct lws* wsi,
                       enum lws_callback_reasons reason,
                       void* in, size_t len);

    // 初始化 libwebsockets 上下文
    bool initContext();

    // 为客户端分配唯一ID
    int allocateClientId();

    // 成员变量
    int m_port;
    std::string m_protocols;
    MessageCallback m_message_callback;
    ConnectionCallback m_connection_callback;
    DisconnectionCallback m_disconnection_callback;

    struct lws_context* m_context = nullptr;
    std::atomic<bool> m_running{false};
    
    // 客户端管理
    std::map<int, std::shared_ptr<ClientInfo>> m_clients;
    mutable std::mutex m_clients_mutex;
    int m_next_client_id = 1;
};

#endif // UTIL_WEBSOCKET_SERVER_H