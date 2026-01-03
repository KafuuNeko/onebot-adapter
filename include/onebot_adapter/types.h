#pragma once

#include <string>
#include <utility>
#include <vector>
#include <functional>
#include <memory>
#include <nlohmann/json.hpp>

namespace onebot {

using json = nlohmann::json;

// OneBot 消息段类型
enum class MessageSegmentType {
    TEXT,
    IMAGE,
    AT,
    FACE,
    RECORD,     // 语音
    VIDEO,      // 视频
    REPLY,      // 回复
    FORWARD,    // 转发
    UNKNOWN
};

// 消息段
struct MessageSegment {
    MessageSegmentType type;
    json data;

    MessageSegment(const MessageSegmentType t, json d) : type(t), data(std::move(d)) {}

    static MessageSegment text(const std::string& text) {
        return MessageSegment(MessageSegmentType::TEXT, {{"text", text}});
    }
    
    static MessageSegment image(const std::string& file) {
        return MessageSegment(MessageSegmentType::IMAGE, {{"file", file}});
    }
    
    static MessageSegment at(const std::string& user_id) {
        return MessageSegment(MessageSegmentType::AT, {{"qq", user_id}});
    }
    
    static MessageSegment face(int32_t face_id) {
        return MessageSegment(MessageSegmentType::FACE, {{"id", face_id}});
    }
    
    static MessageSegment record(const std::string& file) {
        return MessageSegment(MessageSegmentType::RECORD, {{"file", file}});
    }
    
    static MessageSegment video(const std::string& file) {
        return MessageSegment(MessageSegmentType::VIDEO, {{"file", file}});
    }
    
    static MessageSegment reply(const std::string& message_id) {
        return MessageSegment(MessageSegmentType::REPLY, {{"id", message_id}});
    }
    
    static MessageSegment forward(const std::string& id) {
        return MessageSegment(MessageSegmentType::FORWARD, {{"id", id}});
    }
    
    // 转换为 OneBot 格式
    [[nodiscard]] json to_json() const {
        std::string type_str;
        switch (type) {
            case MessageSegmentType::TEXT:
                type_str = "text";
                break;
            case MessageSegmentType::IMAGE:
                type_str = "image";
                break;
            case MessageSegmentType::AT:
                type_str = "at";
                break;
            case MessageSegmentType::FACE:
                type_str = "face";
                break;
            case MessageSegmentType::RECORD:
                type_str = "record";
                break;
            case MessageSegmentType::VIDEO:
                type_str = "video";
                break;
            case MessageSegmentType::REPLY:
                type_str = "reply";
                break;
            case MessageSegmentType::FORWARD:
                type_str = "forward";
                break;
            default:
                type_str = "unknown";
        }
        return {{"type", type_str}, {"data", data}};
    }
};

// 消息类型（消息段列表）
using Message = std::vector<MessageSegment>;

// 事件类型
enum class EventType {
    MESSAGE,
    NOTICE,
    REQUEST,
    META_EVENT,
    UNKNOWN
};

// 消息事件
struct MessageEvent {
    std::string post_type;      // "message"
    std::string message_type;   // "private" 或 "group"
    std::string user_id;
    std::string group_id;       // 群消息时有效
    Message message;            // 解析后的消息段列表
    json raw_event;             // 原始事件 JSON
    
    MessageEvent() = default;
};

// 消息监听器回调函数类型
using MessageListener = std::function<void(const MessageEvent&)>;

// 监听器 ID
using ListenerId = uint64_t;

// API 响应数据结构
struct ApiResponse {
    bool success;
    json data;
    int code;
    std::string msg;
    
    ApiResponse() : success(false), code(-1) {}
    ApiResponse(const bool s, json d, const int rc = 0, std::string m = "")
        : success(s), data(std::move(d)), code(rc), msg(std::move(m)) {}
};

// 用户信息
struct UserInfo {
    std::string user_id;
    std::string nickname;
    std::string sex;
    int32_t age;
    json raw_data;
};

// 群信息
struct GroupInfo {
    std::string group_id;
    std::string group_name;
    int32_t member_count;
    int32_t max_member_count;
    json raw_data;
};

// 群成员信息
struct GroupMemberInfo {
    std::string user_id;
    std::string nickname;
    std::string card;
    std::string role;
    json raw_data;
};

// 消息信息
struct MessageInfo {
    std::string message_id;
    int32_t real_id;
    Message message;
    std::string sender_nickname;
    int64_t time;
    json raw_data;
};

// 类型别名
using GroupList = std::vector<GroupInfo>;
using GroupMemberList = std::vector<GroupMemberInfo>;

} // namespace onebot

