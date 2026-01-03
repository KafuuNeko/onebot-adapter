#include "onebot_adapter/http_client.h"
#include <vector>
#include <iostream>
#include <brynet/base/crypto/Base64.hpp>

namespace onebot {

HttpClient::HttpClient() {
    client_ = nullptr;
}

void HttpClient::set_server(const std::string& host, int port) {
    base_url_ = "http://" + host + ":" + std::to_string(port);
    client_ = std::make_unique<httplib::Client>(host, port);
    client_->set_connection_timeout(5, 0);
    client_->set_read_timeout(5, 0);
}

void HttpClient::set_access_token(const std::string& token) {
    access_token_ = token;
}

std::string HttpClient::build_auth_header() const {
    if (access_token_.empty()) {
        return "";
    }
    return "Bearer " + access_token_;
}

json HttpClient::message_to_json(const Message& message) {
    json msg_array = json::array();
    for (const auto& seg : message) {
        msg_array.push_back(seg.to_json());
    }
    return msg_array;
}

httplib::Headers HttpClient::build_headers() const {
    httplib::Headers headers;
    if (!access_token_.empty()) {
        headers.emplace("Authorization", build_auth_header());
    }
    headers.emplace("Content-Type", "application/json");
    return headers;
}

bool HttpClient::parse_response(const httplib::Result& res)
{
    if (!res) {
        std::cerr << "HTTP request failed: network error" << std::endl;
        return false;
    }
    
    if (res->status != 200) {
        std::cerr << "HTTP request failed: status " << res->status << std::endl;
        return false;
    }
    
    try {
        const json response = json::parse(res->body);
        if (const int rc = response.value("retcode", -1); rc != 0) {
            const std::string msg = response.value("msg", "Unknown error");
            std::cerr << "OneBot API error: " << msg << " (code: " << rc << ")" << std::endl;
            return false;
        }
        return true;
    } catch (const json::parse_error& e) {
        std::cerr << "Failed to parse OneBot response: " << e.what() << std::endl;
        return false;
    }
}

ApiResponse HttpClient::parse_response_with_data(const httplib::Result& res)
{
    if (!res) {
        std::cerr << "HTTP request failed: network error" << std::endl;
        return {false, json(), -1, "Network error"};
    }
    
    if (res->status != 200) {
        std::cerr << "HTTP request failed: status " << res->status << std::endl;
        return {false, json(), res->status, "HTTP error"};
    }
    
    try {
        const json response = json::parse(res->body);
        const std::string status = response.value("status", "");
        const int rc = response.value("retcode", -1);
        std::string msg = response.value("msg", "");
        json data = response.value("data", json());

        std::cout << "response: " << response.dump() << std::endl;

        // status: "ok" (retcode=0), "async" (retcode=1), "failed" (retcode!=0且!=1)
        if (status == "ok" || (status.empty() && rc == 0)) {
            // 成功
            return {true, data, rc, msg};
        } else if (status == "async" || rc == 1) {
            // 异步处理，视为成功但无法确定最终结果
            if (msg.empty()) {
                msg = "Request submitted asynchronously";
            }
            return {true, data, rc, msg};
        } else {
            // 失败
            if (msg.empty()) {
                if (rc == 200) {
                    msg = "Unexpected retcode 200 (possibly non-standard implementation)";
                } else {
                    msg = "API request failed";
                }
            }
            std::cerr << "OneBot API error: " << msg;
            if (!status.empty()) {
                std::cerr << " (status: " << status;
            }
            std::cerr << ", code: " << rc << ")" << std::endl;
            return {false, data, rc, msg};
        }
    } catch (const json::parse_error& e) {
        std::cerr << "Failed to parse OneBot response: " << e.what() << std::endl;
        return {false, json(), -1, "Parse error: " + std::string(e.what())};
    }
}

bool HttpClient::send_api_request(const std::string& action, const json& params) const {
    if (!client_) {
        return false;
    }
    
    const httplib::Headers headers = build_headers();
    const auto res = client_->Post("/" + action, headers, params.dump(), "application/json");
    
    return parse_response(res);
}

ApiResponse HttpClient::send_api_request_with_response(const std::string& action, const json& params) const {
    if (!client_) {
        return {false, json(), -1, "Client not initialized"};
    }
    
    const httplib::Headers headers = build_headers();
    const auto res = client_->Post("/" + action, headers, params.dump(), "application/json");
    
    return parse_response_with_data(res);
}

bool HttpClient::send_private_msg(const std::string& user_id, const Message& message) const {
    const json params = {
        {"user_id", user_id},
        {"message", message_to_json(message)}
    };
    return send_api_request("send_private_msg", params);
}

bool HttpClient::send_group_msg(const std::string& group_id, const Message& message) const {
    const json params = {
        {"group_id", group_id},
        {"message", message_to_json(message)}
    };
    return send_api_request("send_group_msg", params);
}

std::string HttpClient::encode_image_data(const std::string& image_data, bool is_base64)
{
    if (is_base64) {
        return "base64://" + image_data;
    }
    return "base64://" + brynet::base::crypto::base64_encode(
        reinterpret_cast<const unsigned char*>(image_data.data()), 
        static_cast<unsigned int>(image_data.size())
    );
}

bool HttpClient::send_private_image(const std::string& user_id, const std::string& image_data, bool is_base64) const {
    const std::string file_data = encode_image_data(image_data, is_base64);
    Message msg;
    msg.push_back(MessageSegment::image(file_data));
    return send_private_msg(user_id, msg);
}

bool HttpClient::send_group_image(const std::string& group_id, const std::string& image_data, bool is_base64) const {
    const std::string file_data = encode_image_data(image_data, is_base64);
    Message msg;
    msg.push_back(MessageSegment::image(file_data));
    return send_group_msg(group_id, msg);
}

ApiResponse HttpClient::get_msg(const std::string& message_id) const {
    const json params = {{"message_id", message_id}};
    return send_api_request_with_response("get_msg", params);
}

bool HttpClient::delete_msg(const std::string& message_id) const {
    const json params = {{"message_id", message_id}};
    return send_api_request("delete_msg", params);
}

namespace {
    // 辅助函数：从JSON解析UserInfo
    UserInfo parse_user_info(const json& data) {
        UserInfo info;
        if (data.contains("user_id")) {
            if (data["user_id"].is_string()) {
                info.user_id = data["user_id"].get<std::string>();
            } else {
                info.user_id = std::to_string(data["user_id"].get<int64_t>());
            }
        }
        info.nickname = data.value("nickname", "");
        info.sex = data.value("sex", "");
        info.age = data.value("age", 0);
        info.raw_data = data;
        return info;
    }

    // 辅助函数：从JSON解析GroupInfo
    GroupInfo parse_group_info(const json& data) {
        GroupInfo info;
        if (data.contains("group_id")) {
            if (data["group_id"].is_string()) {
                info.group_id = data["group_id"].get<std::string>();
            } else {
                info.group_id = std::to_string(data["group_id"].get<int64_t>());
            }
        }
        info.group_name = data.value("group_name", "");
        info.member_count = data.value("member_count", 0);
        info.max_member_count = data.value("max_member_count", 0);
        info.raw_data = data;
        return info;
    }

    // 辅助函数：从JSON解析GroupMemberInfo
    GroupMemberInfo parse_group_member_info(const json& data) {
        GroupMemberInfo info;
        if (data.contains("user_id")) {
            if (data["user_id"].is_string()) {
                info.user_id = data["user_id"].get<std::string>();
            } else {
                info.user_id = std::to_string(data["user_id"].get<int64_t>());
            }
        }
        info.nickname = data.value("nickname", "");
        info.card = data.value("card", "");
        info.role = data.value("role", "");
        info.raw_data = data;
        return info;
    }
}

UserInfo HttpClient::get_stranger_info(const std::string& user_id, bool no_cache) const {
    json params = {{"user_id", user_id}};
    if (no_cache) {
        params["no_cache"] = true;
    }
    const ApiResponse response = send_api_request_with_response("get_stranger_info", params);
    if (!response.success) {
        return UserInfo{}; // 返回空对象
    }
    return parse_user_info(response.data);
}

GroupInfo HttpClient::get_group_info(const std::string& group_id, bool no_cache) const {
    json params = {{"group_id", group_id}};
    if (no_cache) {
        params["no_cache"] = true;
    }
    const ApiResponse response = send_api_request_with_response("get_group_info", params);
    if (!response.success) {
        return GroupInfo{}; // 返回空对象
    }
    return parse_group_info(response.data);
}

GroupList HttpClient::get_group_list(bool no_cache) const {
    json params;
    if (no_cache) {
        params["no_cache"] = true;
    }
    ApiResponse response = send_api_request_with_response("get_group_list", params);
    GroupList result;
    if (!response.success || !response.data.is_array()) {
        return result; // 返回空列表
    }
    for (const auto& item : response.data) {
        result.push_back(parse_group_info(item));
    }
    return result;
}

GroupMemberInfo HttpClient::get_group_member_info(const std::string& group_id, const std::string& user_id, bool no_cache) const {
    json params = {{"group_id", group_id}, {"user_id", user_id}};
    if (no_cache) {
        params["no_cache"] = true;
    }
    const ApiResponse response = send_api_request_with_response("get_group_member_info", params);
    if (!response.success) {
        return GroupMemberInfo{}; // 返回空对象
    }
    return parse_group_member_info(response.data);
}

GroupMemberList HttpClient::get_group_member_list(const std::string& group_id, bool no_cache) const {
    json params = {{"group_id", group_id}};
    if (no_cache) {
        params["no_cache"] = true;
    }
    ApiResponse response = send_api_request_with_response("get_group_member_list", params);
    GroupMemberList result;
    if (!response.success || !response.data.is_array()) {
        return result; // 返回空列表
    }
    for (const auto& item : response.data) {
        result.push_back(parse_group_member_info(item));
    }
    return result;
}

} // namespace onebot

