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

bool HttpClient::send_api_request(const std::string& action, const json& params) const {
    if (!client_) {
        return false;
    }
    
    const httplib::Headers headers = build_headers();
    const auto res = client_->Post("/" + action, headers, params.dump(), "application/json");
    
    return parse_response(res);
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

} // namespace onebot

