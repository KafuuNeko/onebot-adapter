# OneBot Adapter

一个基于 C++20 的 OneBot 协议开发框架，提供简洁易用的 API 用于开发 OneBot 机器人。

## 特性

- 🚀 基于 C++20 标准，代码现代化
- 📦 仅暴露一个主类 `OneBotAdapter`，使用简单
- 🔌 支持 WebSocket 事件接收和 HTTP API 调用
- 🎯 支持消息监听器注册和删除
- 📨 支持发送文本消息和图片
- 🛠️ 使用 CMake 构建系统

## 依赖

- C++20 编译器
- CMake 3.15+
- OpenSSL
- 第三方库（通过 CMake FetchContent 自动下载）：
  - [brynet](https://github.com/IronsDu/brynet) - 网络库
  - [nlohmann/json](https://github.com/nlohmann/json) - JSON 处理
  - [cpp-httplib](https://github.com/yhirose/cpp-httplib) - HTTP 客户端

## 构建

```bash
mkdir build
cd build
cmake ..
make
```

## 使用示例

```cpp
#include "onebot_adapter/onebot_adapter.h"
#include <iostream>

using namespace onebot;

int main() {
    // 创建适配器实例
    OneBotAdapter adapter;
    
    // 配置 OneBot 地址和密钥
    // WebSocket 和 HTTP 的 access_token 分别独立设置
    adapter.set_ws_url("ws://127.0.0.1:3001", "your_token");
    adapter.set_http_url("http://127.0.0.1:5700", "your_token");
    
    // 注册消息监听器
    auto listener_id = adapter.register_message_listener([](const MessageEvent& event) {
        std::cout << "收到消息: " << event.user_id << std::endl;
        
        // 自动回复
        if (event.message_type == "private") {
            adapter.send_private_message(event.user_id, "收到！");
        }
    });
    
    // 连接
    adapter.connect();
    
    // 发送消息
    adapter.send_private_message("123456789", "Hello!");
    
    // 发送图片（base64）
    adapter.send_private_image("123456789", "base64_encoded_image_data", true);
    
    // 保持运行...
    
    return 0;
}
```

## API 文档

### OneBotAdapter 类

#### 配置方法

- `void set_ws_url(const std::string& url, const std::string& token = "")` - 设置 WebSocket 地址，第二个参数为 WebSocket 连接的访问令牌（可选）
- `void set_http_url(const std::string& url, const std::string& token = "")` - 设置 HTTP API 地址，第二个参数为 HTTP API 的访问令牌（可选）

注意：WebSocket 和 HTTP 的 access_token 是分别独立的，分别在调用对应方法时作为参数传入。

#### 连接管理

- `bool connect()` - 连接到 OneBot
- `void disconnect()` - 断开连接
- `bool is_connected() const` - 检查是否已连接

#### 监听器管理

- `ListenerId register_message_listener(MessageListener listener)` - 注册消息监听器
- `bool unregister_message_listener(ListenerId id)` - 删除消息监听器

#### 发送消息

- `bool send_private_message(const std::string& user_id, const std::string& text)` - 发送私聊文本消息
- `bool send_private_message(const std::string& user_id, const Message& message)` - 发送私聊消息（支持消息段）
- `bool send_group_message(const std::string& group_id, const std::string& text)` - 发送群文本消息
- `bool send_group_message(const std::string& group_id, const Message& message)` - 发送群消息（支持消息段）
- `bool send_private_image(const std::string& user_id, const std::string& image_data, bool is_base64 = true)` - 发送私聊图片
- `bool send_group_image(const std::string& group_id, const std::string& image_data, bool is_base64 = true)` - 发送群图片

### 消息段类型

- `MessageSegment::text(const std::string& text)` - 文本消息段
- `MessageSegment::image(const std::string& file)` - 图片消息段
- `MessageSegment::at(const std::string& user_id)` - @用户消息段
- `MessageSegment::face(int32_t face_id)` - 表情消息段

## 许可证

MIT License

