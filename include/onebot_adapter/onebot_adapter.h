#pragma once

#include <string>
#include <memory>
#include <unordered_map>
#include <atomic>
#include <mutex>
#include "types.h"

namespace onebot {

// OneBot 适配器主类
class OneBotAdapter {
public:
    OneBotAdapter();
    ~OneBotAdapter();

    // 禁止拷贝
    OneBotAdapter(const OneBotAdapter&) = delete;
    OneBotAdapter& operator=(const OneBotAdapter&) = delete;

    // 配置方法
    // 设置 WebSocket 地址（如：ws://127.0.0.1:3001）
    // token 参数为 WebSocket 连接的访问令牌（可选）
    void set_ws_url(const std::string& url, const std::string& token = "");
    
    // 设置 HTTP API 地址（如：http://127.0.0.1:5700）
    // token 参数为 HTTP API 的访问令牌（可选）
    void set_http_url(const std::string& url, const std::string& token = "");
    
    // 连接和断开
    bool connect() const;
    void disconnect();
    bool is_connected() const;

    // 监听器管理
    // 注册消息监听器，返回监听器 ID
    ListenerId register_message_listener(MessageListener listener);
    
    // 删除消息监听器
    bool unregister_message_listener(ListenerId id);

    // 发送消息接口
    // 发送私聊消息
    bool send_private_message(const std::string& user_id, const std::string& text) const;
    bool send_private_message(const std::string& user_id, const Message& message) const;
    
    // 发送群消息
    bool send_group_message(const std::string& group_id, const std::string& text) const;
    bool send_group_message(const std::string& group_id, const Message& message) const;
    
    // 发送图片（私聊）
    bool send_private_image(const std::string& user_id, const std::string& image_data, bool is_base64 = true) const;
    
    // 发送图片（群聊）
    bool send_group_image(const std::string& group_id, const std::string& image_data, bool is_base64 = true) const;
    
    // 消息操作
    // 获取消息
    ApiResponse get_message(const std::string& message_id) const;
    
    // 删除消息
    bool delete_message(const std::string& message_id) const;
    
    // 用户和群组信息
    // 获取用户信息
    UserInfo get_stranger_info(const std::string& user_id, bool no_cache = false) const;
    
    // 获取群信息
    GroupInfo get_group_info(const std::string& group_id, bool no_cache = false) const;
    
    // 获取群列表
    GroupList get_group_list(bool no_cache = false) const;
    
    // 获取群成员信息
    GroupMemberInfo get_group_member_info(const std::string& group_id, const std::string& user_id, bool no_cache = false) const;
    
    // 获取群成员列表
    GroupMemberList get_group_member_list(const std::string& group_id, bool no_cache = false) const;

private:
    void on_websocket_message(const std::string& data);
    void on_websocket_error(const std::string& error);
    void on_websocket_connect();
    void process_event(const json& event);
    void notify_listeners(const MessageEvent& event);
    static Message parse_message(const json& msg_json);
    static bool validate_http_url(const std::string& url_lower);
    static int32_t parse_port_from_url(const std::string& url, size_t colon_pos, size_t slash_pos);
    static void parse_http_url_components(const std::string& url, std::string& host, int32_t& port);
    static void parse_text_segment(const json& seg, Message& msg);
    static void parse_image_segment(const json& seg, Message& msg);
    static void parse_at_segment(const json& seg, Message& msg);
    static void parse_face_segment(const json& seg, Message& msg);
    static void parse_record_segment(const json& seg, Message& msg);
    static void parse_video_segment(const json& seg, Message& msg);
    static void parse_reply_segment(const json& seg, Message& msg);
    static void parse_forward_segment(const json& seg, Message& msg);
    
    std::string ws_url_;
    std::string ws_access_token_;
    std::string http_url_;
    std::string http_access_token_;
    
    std::unique_ptr<class WebSocketClient> ws_client_;
    std::unique_ptr<class HttpClient> http_client_;
    
    std::unordered_map<ListenerId, MessageListener> listeners_;
    std::atomic<ListenerId> next_listener_id_;
    std::mutex listeners_mutex_;
    
    std::atomic<bool> connected_;
};

} // namespace onebot

