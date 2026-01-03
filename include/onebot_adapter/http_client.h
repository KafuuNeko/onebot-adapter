#pragma once

#include <string>
#include <memory>
#include <httplib.h>
#include "types.h"

namespace onebot {

class HttpClient {
public:
    HttpClient();
    ~HttpClient() = default;

    // 设置服务器地址和端口
    void set_server(const std::string& host, int port);
    
    // 设置访问令牌
    void set_access_token(const std::string& token);
    
    // 发送私聊消息
    [[nodiscard]] bool send_private_msg(const std::string& user_id, const Message& message) const;
    
    // 发送群消息
    [[nodiscard]] bool send_group_msg(const std::string& group_id, const Message& message) const;
    
    // 发送图片（私聊）
    [[nodiscard]] bool send_private_image(const std::string& user_id, const std::string& image_data, bool is_base64 = true) const;
    
    // 发送图片（群聊）
    [[nodiscard]] bool send_group_image(const std::string& group_id, const std::string& image_data, bool is_base64 = true) const;
    
    // 获取消息
    [[nodiscard]] ApiResponse get_msg(const std::string& message_id) const;
    
    // 删除消息
    [[nodiscard]] bool delete_msg(const std::string& message_id) const;
    
    // 获取用户信息
    [[nodiscard]] UserInfo get_stranger_info(const std::string& user_id, bool no_cache = false) const;
    
    // 获取群信息
    [[nodiscard]] GroupInfo get_group_info(const std::string& group_id, bool no_cache = false) const;
    
    // 获取群列表
    [[nodiscard]] GroupList get_group_list(bool no_cache = false) const;
    
    // 获取群成员信息
    [[nodiscard]] GroupMemberInfo get_group_member_info(const std::string& group_id, const std::string& user_id, bool no_cache = false) const;
    
    // 获取群成员列表
    [[nodiscard]] GroupMemberList get_group_member_list(const std::string& group_id, bool no_cache = false) const;

private:
    static json message_to_json(const Message& message);
    [[nodiscard]] std::string build_auth_header() const;
    [[nodiscard]] httplib::Headers build_headers() const;
    [[nodiscard]] static bool parse_response(const httplib::Result& res);
    [[nodiscard]] static ApiResponse parse_response_with_data(const httplib::Result& res);
    [[nodiscard]] bool send_api_request(const std::string& action, const json& params) const;
    [[nodiscard]] ApiResponse send_api_request_with_response(const std::string& action, const json& params) const;
    [[nodiscard]] static std::string encode_image_data(const std::string& image_data, bool is_base64);
    
    std::unique_ptr<httplib::Client> client_;
    std::string access_token_;
    std::string base_url_;
};

} // namespace onebot

