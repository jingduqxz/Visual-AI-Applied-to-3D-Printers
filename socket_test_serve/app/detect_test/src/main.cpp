#include <iostream>
#include <stdio.h>
#include <memory>
#include <thread>
#include <chrono>
#include <unistd.h>

#include "json.hpp"
#include "util_parser.h"
#include "util_frame.h"
#include "util_image_show.h"
#include "algo_interface.h"
#include "http_streamer.h"

#include"util_usbvideo.h"

#include "util_preprint.h"

#include "util_websocket_server.h"
#include <nlohmann/json.hpp> // 需要包含 json 库，例如 nlohmann/json

using json = nlohmann::json;

/* 主进程退出标志 */
bool g_bExit = false;

std::atomic<int> current_producer_id{0};
std::mutex mtx_usbvideo;
std::condition_variable cv_usbvideo;

// //----------------------------------------------------------------------
// int main(int argc, char *argv[])
// {	

//     std::cout << "=== WebSocket 服务器调试版本 ===" << std::endl;
    
//     // 1. 创建服务器实例
//     WebSocketServer server(8080);
//     std::cout << "[DEBUG] 服务器实例创建完成" << std::endl;
    
//     // 2. 设置回调函数
//     server.setConnectionCallback([&server](int client_id) {
//         std::cout << "[连接] 新客户端连接: " << client_id << std::endl;
//     });
    
//     server.setMessageCallback([&server](int client_id, const std::string& msg) {
//         std::cout << "[消息] 开始处理消息，客户端ID: " << client_id << std::endl;
//         std::cout << "[消息] 原始消息: " << msg << " (长度: " << msg.length() << ")" << std::endl;
        
//         try {
//             auto j = json::parse(msg);
//             std::cout << "[JSON] 解析成功" << std::endl;
            
//             if (j.contains("command")) {
//                 std::string cmd = j["command"];
//                 std::cout << "[命令] 收到命令: " << cmd << std::endl;
                
//                 if (cmd == "ping") {
//                     json response = {
//                         {"response", "pong"},
//                         {"client_id", client_id},
//                         {"timestamp", time(nullptr)}
//                     };
                    
//                     std::string response_str = response.dump();
//                     std::cout << "[响应] 准备发送响应: " << response_str << std::endl;
                    
//                     if (server.sendText(client_id, response_str)) {
//                         std::cout << "[响应] 发送请求已提交" << std::endl;
//                     } else {
//                         std::cout << "[响应] 发送失败" << std::endl;
//                     }
//                 }
//             } else {
//                 std::cout << "[命令] 消息不包含命令字段" << std::endl;
//             }
//         } catch (const std::exception& e) {
//             std::cerr << "[错误] JSON解析错误: " << e.what() << std::endl;
//         }
        
//         std::cout << "[消息] 处理完成" << std::endl;
//     });
    
//     server.setDisconnectionCallback([](int client_id) {
//         std::cout << "[断开] 客户端断开: " << client_id << std::endl;
//     });
    
//     // 3. 启动服务器
//     std::cout << "[启动] 正在启动服务器..." << std::endl;
//     if (!server.start()) {
//         std::cerr << "[错误] 启动服务器失败!" << std::endl;
//         return 1;
//     }
//     std::cout << "[启动] 服务器启动成功" << std::endl;
    
//     // 4. 运行事件循环
//     std::cout << "[事件] 启动事件循环线程..." << std::endl;
//     std::thread event_loop([&server]() {
//         std::cout << "[事件] 事件循环线程开始运行" << std::endl;
//         server.run();
//         std::cout << "[事件] 事件循环线程结束" << std::endl;
//     });
    
//     // 5. 保持服务器运行
//     std::cout << "=======================================" << std::endl;
//     std::cout << "WebSocket服务器运行在端口 8080" << std::endl;
//     std::cout << "按回车键停止服务器..." << std::endl;
//     std::cout << "=======================================" << std::endl;
//     std::cin.get();
    
//     // 6. 停止服务器
//     std::cout << "[停止] 正在停止服务器..." << std::endl;
//     server.stop();
//     if (event_loop.joinable()) {
//         event_loop.join();
//     }
    
//     std::cout << "服务器已停止." << std::endl;
// 	return 0;
// }

// 全局变量
std::vector<int> connected_clients;
std::mutex clients_mutex;

// 发送固定消息的函数
void sendMessage11(WebSocketServer& server) {
    json msg = {{"request_id","01"},{"task_status","pre_print"},{"task_type","board_type_detect"},{"board_type","board_A"}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息1" << std::endl;
}
void sendMessage12(WebSocketServer& server) {
    json msg = {{"request_id","01"},{"task_status","pre_print"},{"task_type","board_type_detect"},{"board_type","board_B"}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息1" << std::endl;
}

void sendMessage2(WebSocketServer& server) {
    json msg = {{"request_id","02"},{"task_status","pre_print"},{"task_type","foreign_matter_detect"}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息2" << std::endl;
}

void sendMessage31(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",false},{"print_status","continue"},
                {"task_type",{{"live_noodles_detect",true},{"nozzle_wrap_detect",false},{"nozzle_noodles_detect",false}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息31" << std::endl;
}

void sendMessage32(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",false},{"print_status","continue"},
                {"task_type",{{"live_noodles_detect",false},{"nozzle_wrap_detect",true},{"nozzle_noodles_detect",false}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息32" << std::endl;
}

void sendMessage33(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",false},{"print_status","continue"},
                {"task_type",{{"live_noodles_detect",false},{"nozzle_wrap_detect",false},{"nozzle_noodles_detect",true}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息33" << std::endl;
}

void sendMessage312(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",false},{"print_status","continue"},
                {"task_type",{{"live_noodles_detect",true},{"nozzle_wrap_detect",true},{"nozzle_noodles_detect",false}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息312" << std::endl;
}
void sendMessage323(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",false},{"print_status","continue"},
                {"task_type",{{"live_noodles_detect",false},{"nozzle_wrap_detect",true},{"nozzle_noodles_detect",true}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息323" << std::endl;
}
void sendMessage313(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",false},{"print_status","continue"},
                {"task_type",{{"live_noodles_detect",true},{"nozzle_wrap_detect",false},{"nozzle_noodles_detect",true}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息313" << std::endl;
}
void sendMessage3123(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",false},{"print_status","continue"},
                {"task_type",{{"live_noodles_detect",true},{"nozzle_wrap_detect",true},{"nozzle_noodles_detect",true}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息3123" << std::endl;
}
void sendMessage34(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",true},{"print_status","pause"},
                {"task_type",{{"live_noodles_detect",true},{"nozzle_wrap_detect",true},{"nozzle_noodles_detect",true}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息34" << std::endl;
}
void sendMessage35(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",true},{"print_status","continue"},
                {"task_type",{{"live_noodles_detect",true},{"nozzle_wrap_detect",true},{"nozzle_noodles_detect",true}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息35" << std::endl;
}
void sendMessage36(WebSocketServer& server) {
    json msg = {{"request_id","03"},{"task_status","print"},{"trigger_set",true},{"print_status","stop"},
                {"task_type",{{"live_noodles_detect",true},{"nozzle_wrap_detect",true},{"nozzle_noodles_detect",true}}}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息36" << std::endl;
}

void sendMessage4(WebSocketServer& server) {
    json msg = {{"request_id","04"},{"task_status","finish_print"}};
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int id : connected_clients) {
        server.sendText(id, msg.dump());
    }
    std::cout << "已发送消息4" << std::endl;
}

int main() {
    WebSocketServer server(8080);
    
    server.setConnectionCallback([](int id) {
        std::lock_guard<std::mutex> lock(clients_mutex);
        connected_clients.push_back(id);
        std::cout << "客户端 " << id << " 已连接" << std::endl;
    });
    
    server.setDisconnectionCallback([](int id) {
        std::lock_guard<std::mutex> lock(clients_mutex);
        connected_clients.erase(std::remove(connected_clients.begin(), connected_clients.end(), id), connected_clients.end());
        std::cout << "客户端 " << id << " 已断开" << std::endl;
    });
    
    if (!server.start()) return 1;
    
    std::thread event_thread([&server]() { server.run(); });
    
    std::cout << "服务器启动，输入 1/2/3/4 发送消息，输入 exit 退出" << std::endl;
    
    while (true) {
        std::string cmd;
        std::getline(std::cin, cmd);
        
        if (cmd == "exit") break;
        else if (cmd == "11") sendMessage11(server);
        else if (cmd == "12") sendMessage12(server);
        else if (cmd == "2") sendMessage2(server);
        else if (cmd == "31") sendMessage31(server);
        else if (cmd == "32") sendMessage32(server);
        else if (cmd == "33") sendMessage33(server);
        else if (cmd == "312") sendMessage312(server);
        else if (cmd == "323") sendMessage323(server);
        else if (cmd == "313") sendMessage313(server);
        else if (cmd == "3123") sendMessage3123(server);
        else if (cmd == "34") sendMessage34(server);
        else if (cmd == "35") sendMessage35(server);
        else if (cmd == "36") sendMessage36(server);
        else if (cmd == "4") sendMessage4(server);
        else std::cout << "未知命令" << std::endl;
    }
    
    server.stop();
    if (event_thread.joinable()) event_thread.join();
    
    return 0;
}
