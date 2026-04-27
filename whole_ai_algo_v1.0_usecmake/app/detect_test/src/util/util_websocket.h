#ifndef UTIL_WEBSOCKET_H
#define UTIL_WEBSOCKET_H

#include <string>
#include <functional>
#include <atomic>
#include <mutex>
#include <vector>

#include <libwebsockets.h>


class WebSocketClient 
{
public:
    using MessageCallback = std::function<void(const std::string& message)>;

    /*Moonraker 的 WebSocket 路径通常是 "/websocket"*/
    WebSocketClient(const std::string& server_address,
                    int server_port,
                    const std::string& path = "/websocket");

    ~WebSocketClient();

    void setMessageCallback(MessageCallback callback);

    bool connect();

    bool sendText(const std::string& message);

    void disconnect();

    //运行事件循环。阻塞调用，持续处理网络事件，直到连接断开或 stop() 被调用。
    void runEventLoop();

    void stop();

    bool isConnected() const;

    // libwebsockets 回调函数的静态包装，用于调用成员函数
    static int callbackWrapper(struct lws* wsi,
                               enum lws_callback_reasons reason,
                               void* user, void* in, size_t len);

private:
    // 实际的回调处理函数
    int handleCallback(struct lws* wsi,
                       enum lws_callback_reasons reason,
                       void* in, size_t len);

    // 初始化 libwebsockets 上下文
    bool initContext();

    std::string m_server_address;
    int m_server_port;
    std::string m_path;
    MessageCallback m_message_callback;

    struct lws_context* m_context = nullptr;
    struct lws* m_wsi = nullptr;
    std::atomic<bool> m_connected{false};
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_should_reconnect{false};//是否应该重连
    std::atomic<bool> m_want_write{false};

    // 用于发送消息的线程安全队列
    std::vector<std::string> m_send_queue;
    std::mutex m_queue_mutex;

    std::chrono::steady_clock::time_point m_last_attempt_time;  //最后尝试时间

    // === 简单心跳检测 ===
    std::chrono::steady_clock::time_point m_last_ping_time;
    std::chrono::steady_clock::time_point m_last_pong_time;
    bool m_waiting_for_pong;
    
    // 心跳参数
    int m_ping_interval_ms;      // 发送ping的间隔
    int m_pong_timeout_ms;       // 等待pong的超时时间
    
    // === 辅助方法 ===
    void sendPing();
    bool shouldSendPing() const;
    bool isHeartbeatTimeout() const;
    void checkAndLogHeartbeat();  // 新增：只检查并打印

};

#endif 