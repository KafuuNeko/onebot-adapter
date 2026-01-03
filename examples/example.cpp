#include "onebot_adapter/onebot_adapter.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <atomic>

using namespace onebot;

int main() {
    // 创建 OneBot 适配器实例
    OneBotAdapter adapter;
    
    // 配置 OneBot 地址和密钥
    // WebSocket 和 HTTP 的 access_token 分别独立设置
    adapter.set_ws_url("ws://127.0.0.1:3001", "171117488");
    adapter.set_http_url("http://127.0.0.1:3005", "171117488");
    
    // 注册消息监听器
    [[maybe_unused]] auto listener_id = adapter.register_message_listener([&adapter](const MessageEvent& event) {
        std::cout << "收到消息事件:" << std::endl;
        std::cout << "  消息类型: " << event.message_type << std::endl;
        std::cout << "  用户ID: " << event.user_id << std::endl;
        if (!event.group_id.empty()) {
            std::cout << "  群ID: " << event.group_id << std::endl;
        }
        
        // 打印消息内容
        std::cout << "  消息内容: ";
        for (const auto& seg : event.message) {
            if (seg.type == MessageSegmentType::TEXT) {
                std::cout << seg.data["text"].get<std::string>();
            } else if (seg.type == MessageSegmentType::IMAGE) {
                std::cout << "[图片]";
            } else if (seg.type == MessageSegmentType::AT) {
                std::cout << "[@用户]";
            }
        }
        std::cout << std::endl;
        
        // 示例：自动回复（在实际应用中，建议使用消息队列或异步处理）
        // 注意：在监听器回调中调用 adapter 方法需要确保线程安全
        if (event.message_type == "private") {
            // 在后台线程中发送回复，避免阻塞
            std::thread([&adapter, event]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                const auto response = adapter.get_group_list(true);

                adapter.send_private_message(event.user_id, "收到您的消息！");
                for (const auto& group : response)
                {
                    adapter.send_private_message(event.user_id, group.group_name);
                }

            }).detach();
        } else if (event.message_type == "group") {
            std::thread([&adapter, event]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                adapter.send_group_message(event.group_id, "收到群消息！");
            }).detach();
        }
    });
    
    // 连接到 OneBot
    std::cout << "正在连接到 OneBot..." << std::endl;
    if (!adapter.connect()) {
        std::cerr << "连接失败！" << std::endl;
        return 1;
    }
    
    // 等待连接建立
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    if (!adapter.is_connected()) {
        std::cerr << "连接未建立！" << std::endl;
        return 1;
    }
    
    std::cout << "已连接到 OneBot，等待消息..." << std::endl;
    std::cout << "按 Ctrl+C 退出" << std::endl;
    
    // 示例：发送测试消息（需要替换为实际的用户ID或群ID）
    // adapter.send_private_message(123456789, "Hello from OneBot Adapter!");
    
    // 示例：发送图片（base64 编码）
    // std::string image_base64 = "..."; // 图片的 base64 编码
    // adapter.send_private_image(123456789, image_base64, true);
    
    // 保持运行
    const std::atomic running(true);
    while (running && adapter.is_connected()) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    std::cout << "连接已断开" << std::endl;
    
    return 0;
}

