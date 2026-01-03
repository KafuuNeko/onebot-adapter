#include "onebot_adapter/onebot_adapter.h"
#include "onebot_adapter/websocket_client.h"
#include "onebot_adapter/http_client.h"
#include <iostream>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <utility>

constexpr auto kDefaultPort = 5700;

namespace onebot {
OneBotAdapter::OneBotAdapter()
    : next_listener_id_(1)
    , connected_(false)
{
    ws_client_ = std::make_unique<WebSocketClient>();
    http_client_ = std::make_unique<HttpClient>();
    
    // 设置 WebSocket 回调
    ws_client_->set_message_callback([this](const std::string& data) {
        on_websocket_message(data);
    });
    
    ws_client_->set_error_callback([this](const std::string& error) {
        on_websocket_error(error);
    });
    
    ws_client_->set_connect_callback([this]() {
        on_websocket_connect();
    });
}

OneBotAdapter::~OneBotAdapter() {
    disconnect();
}

void OneBotAdapter::set_ws_url(const std::string& url, const std::string& token) {
    ws_url_ = url;
    ws_access_token_ = token;
}

bool OneBotAdapter::validate_http_url(const std::string& url_lower) {
    return url_lower.find("http://") == 0;
}

int32_t OneBotAdapter::parse_port_from_url(const std::string& url, const size_t colon_pos, const size_t slash_pos) {
    const size_t port_end = (slash_pos != std::string::npos) ? slash_pos : url.length();
    try {
        return std::stoi(url.substr(colon_pos + 1, port_end - colon_pos - 1));
    } catch (...) {
        return kDefaultPort;
    }
}

void OneBotAdapter::parse_http_url_components(const std::string& url, std::string& host, int32_t& port) {
    // "http://" 的长度
    constexpr size_t start = 7;
    const size_t colon_pos = url.find(':', start);

    if (const size_t slash_pos = url.find('/', start); colon_pos != std::string::npos && (slash_pos == std::string::npos || colon_pos < slash_pos)) {
        host = url.substr(start, colon_pos - start);
        port = parse_port_from_url(url, colon_pos, slash_pos);
    } else {
        const size_t host_end = (slash_pos != std::string::npos) ? slash_pos : url.length();
        host = url.substr(start, host_end - start);
        port = kDefaultPort;
    }
}

void OneBotAdapter::set_http_url(const std::string& url, const std::string& token) {
    http_url_ = url;
    http_access_token_ = token;
    
    // 设置 HTTP 客户端的访问令牌
    http_client_->set_access_token(token);

    std::string url_lower = url;
    std::ranges::transform(url_lower, url_lower.begin(), ::tolower);

    if (!validate_http_url(url_lower)) {
        return;
    }

    std::string host;
    int32_t port = 5700;
    parse_http_url_components(url, host, port);

    if (!host.empty()) {
        http_client_->set_server(host, port);
    }
}

bool OneBotAdapter::connect() const
{
    if (connected_) {
        return true;
    }

    if (ws_url_.empty()) {
        return false;
    }

    return ws_client_->connect(ws_url_, ws_access_token_);
}

void OneBotAdapter::disconnect() {
    if (ws_client_) {
        ws_client_->disconnect();
    }
    connected_ = false;
}

bool OneBotAdapter::is_connected() const {
    return connected_ && ws_client_->is_connected();
}

ListenerId OneBotAdapter::register_message_listener(MessageListener listener) {
    std::lock_guard<std::mutex> lock(listeners_mutex_);
    const ListenerId id = next_listener_id_++;
    listeners_[id] = std::move(listener);
    return id;
}

bool OneBotAdapter::unregister_message_listener(ListenerId id) {
    std::lock_guard<std::mutex> lock(listeners_mutex_);
    return listeners_.erase(id) > 0;
}

bool OneBotAdapter::send_private_message(const std::string& user_id, const std::string& text) const
{
    Message msg;
    msg.push_back(MessageSegment::text(text));
    return send_private_message(user_id, msg);
}

bool OneBotAdapter::send_private_message(const std::string& user_id, const Message& message) const
{
    return http_client_->send_private_msg(user_id, message);
}

bool OneBotAdapter::send_group_message(const std::string& group_id, const std::string& text) const
{
    Message msg;
    msg.push_back(MessageSegment::text(text));
    return send_group_message(group_id, msg);
}

bool OneBotAdapter::send_group_message(const std::string& group_id, const Message& message) const
{
    return http_client_->send_group_msg(group_id, message);
}

bool OneBotAdapter::send_private_image(const std::string& user_id, const std::string& image_data, const bool is_base64) const
{
    return http_client_->send_private_image(user_id, image_data, is_base64);
}

bool OneBotAdapter::send_group_image(const std::string& group_id, const std::string& image_data, const bool is_base64) const
{
    return http_client_->send_group_image(group_id, image_data, is_base64);
}

ApiResponse OneBotAdapter::get_message(const std::string& message_id) const {
    return http_client_->get_msg(message_id);
}

bool OneBotAdapter::delete_message(const std::string& message_id) const {
    return http_client_->delete_msg(message_id);
}

UserInfo OneBotAdapter::get_stranger_info(const std::string& user_id, const bool no_cache) const {
    return http_client_->get_stranger_info(user_id, no_cache);
}

GroupInfo OneBotAdapter::get_group_info(const std::string& group_id, const bool no_cache) const {
    return http_client_->get_group_info(group_id, no_cache);
}

GroupList OneBotAdapter::get_group_list(const bool no_cache) const {
    return http_client_->get_group_list(no_cache);
}

GroupMemberInfo OneBotAdapter::get_group_member_info(const std::string& group_id, const std::string& user_id, const bool no_cache) const {
    return http_client_->get_group_member_info(group_id, user_id, no_cache);
}

GroupMemberList OneBotAdapter::get_group_member_list(const std::string& group_id, const bool no_cache) const {
    return http_client_->get_group_member_list(group_id, no_cache);
}

void OneBotAdapter::on_websocket_message(const std::string& data) {
    try {
        const json event = json::parse(data);
        process_event(event);
    } catch (const json::parse_error& e) {
        std::cerr << "Failed to parse WebSocket message: " << e.what() << std::endl;
    }
}

void OneBotAdapter::on_websocket_error(const std::string& error) {
    std::cerr << "WebSocket error: " << error << std::endl;
    connected_ = false;
}

void OneBotAdapter::on_websocket_connect() {
    connected_ = true;
    std::cout << "Connected to OneBot WebSocket" << std::endl;
}

void OneBotAdapter::process_event(const json& event) {
    if (const auto post_type = event.value("post_type", ""); post_type == "message") {
        MessageEvent msg_event;
        msg_event.post_type = post_type;
        msg_event.message_type = event.value("message_type", "");
        
        // Parse user_id and group_id as strings (they may come as numbers or strings from JSON)
        if (event.contains("user_id")) {
            if (event["user_id"].is_string()) {
                msg_event.user_id = event["user_id"].get<std::string>();
            } else {
                msg_event.user_id = std::to_string(event["user_id"].get<int64_t>());
            }
        }
        
        if (event.contains("group_id")) {
            if (event["group_id"].is_string()) {
                msg_event.group_id = event["group_id"].get<std::string>();
            } else {
                msg_event.group_id = std::to_string(event["group_id"].get<int64_t>());
            }
        }
        
        msg_event.raw_event = event;

        // 解析消息
        if (event.contains("message")) {
            msg_event.message = parse_message(event["message"]);
        }

        notify_listeners(msg_event);
    }
}

void OneBotAdapter::notify_listeners(const MessageEvent& event) {
    // 先复制监听器列表（持有锁时间最短）
    std::vector<std::pair<ListenerId, MessageListener>> listeners_copy;
    {
        std::lock_guard<std::mutex> lock(listeners_mutex_);
        listeners_copy.reserve(listeners_.size());
        for (const auto& [id, listener] : listeners_) {
            listeners_copy.emplace_back(id, listener);
        }
    }

    // 在锁外执行回调
    for (const auto& [id, listener] : listeners_copy) {
        try {
            listener(event);
        } catch (const std::exception& e) {
            std::cerr << "Error in message listener " << id << ": " << e.what() << std::endl;
        }
    }
}

void OneBotAdapter::parse_text_segment(const json& seg, Message& msg) {
    const json data = seg.value("data", json::object());
    if (const std::string text = data.value("text", ""); !text.empty()) {
        msg.push_back(MessageSegment::text(text));
    }
}

void OneBotAdapter::parse_image_segment(const json& seg, Message& msg) {
    const json data = seg.value("data", json::object());
    std::string file = data.value("file", "");
    if (file.empty()) {
        file = data.value("url", "");
    }
    if (!file.empty()) {
        msg.push_back(MessageSegment::image(file));
    }
}

void OneBotAdapter::parse_at_segment(const json& seg, Message& msg) {
    if (const json data = seg.value("data", json::object()); data.contains("qq")) {
        std::string qq;
        if (data["qq"].is_string()) {
            qq = data["qq"].get<std::string>();
        } else {
            qq = std::to_string(data["qq"].get<int64_t>());
        }
        if (!qq.empty()) {
            msg.push_back(MessageSegment::at(qq));
        }
    }
}

void OneBotAdapter::parse_face_segment(const json& seg, Message& msg) {
    const json data = seg.value("data", json::object());
    if (const int32_t id = data.value("id", 0); id > 0) {
        msg.push_back(MessageSegment::face(id));
    }
}

void OneBotAdapter::parse_record_segment(const json& seg, Message& msg) {
    const json data = seg.value("data", json::object());
    if (const std::string file = data.value("file", ""); !file.empty()) {
        msg.push_back(MessageSegment::record(file));
    }
}

void OneBotAdapter::parse_video_segment(const json& seg, Message& msg) {
    const json data = seg.value("data", json::object());
    if (const std::string file = data.value("file", ""); !file.empty()) {
        msg.push_back(MessageSegment::video(file));
    }
}

void OneBotAdapter::parse_reply_segment(const json& seg, Message& msg) {
    const json data = seg.value("data", json::object());
    std::string id;
    if (data.contains("id")) {
        if (data["id"].is_string()) {
            id = data["id"].get<std::string>();
        } else {
            id = std::to_string(data["id"].get<int64_t>());
        }
    }
    if (!id.empty()) {
        msg.push_back(MessageSegment::reply(id));
    }
}

void OneBotAdapter::parse_forward_segment(const json& seg, Message& msg) {
    const json data = seg.value("data", json::object());
    std::string id;
    if (data.contains("id")) {
        if (data["id"].is_string()) {
            id = data["id"].get<std::string>();
        } else {
            id = std::to_string(data["id"].get<int64_t>());
        }
    }
    if (!id.empty()) {
        msg.push_back(MessageSegment::forward(id));
    }
}

Message OneBotAdapter::parse_message(const json& msg_json) {
    Message msg;

    if (msg_json.is_string()) {
        msg.push_back(MessageSegment::text(msg_json.get<std::string>()));
        return msg;
    }

    if (!msg_json.is_array()) {
        return msg;
    }

    for (const auto& seg : msg_json) {
        if (!seg.is_object()) continue;

        if (const std::string type = seg.value("type", ""); type == "text") {
            parse_text_segment(seg, msg);
        } else if (type == "image") {
            parse_image_segment(seg, msg);
        } else if (type == "at") {
            parse_at_segment(seg, msg);
        } else if (type == "face") {
            parse_face_segment(seg, msg);
        } else if (type == "record") {
            parse_record_segment(seg, msg);
        } else if (type == "video") {
            parse_video_segment(seg, msg);
        } else if (type == "reply") {
            parse_reply_segment(seg, msg);
        } else if (type == "forward") {
            parse_forward_segment(seg, msg);
        }
    }

    return msg;
}

} // namespace onebot

