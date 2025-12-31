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
    std::string group_id;           // 群消息时有效
    Message message;             // 解析后的消息段列表
    json raw_event;             // 原始事件 JSON
    
    MessageEvent() = default;
};

// 消息监听器回调函数类型
using MessageListener = std::function<void(const MessageEvent&)>;

// 监听器 ID
using ListenerId = uint64_t;

} // namespace onebot

