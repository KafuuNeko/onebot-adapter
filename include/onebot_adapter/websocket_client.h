#pragma once

#include <string>
#include <functional>
#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include <brynet/net/TcpConnection.hpp>
#include <brynet/net/TcpService.hpp>
#include <brynet/net/AsyncConnector.hpp>
#include <brynet/net/http/HttpParser.hpp>
#include <brynet/net/http/WebSocketFormat.hpp>
#include "types.h"

namespace onebot {

class WebSocketClient {
public:
    using MessageCallback = std::function<void(const std::string&)>;
    using ErrorCallback = std::function<void(const std::string&)>;
    using ConnectCallback = std::function<void()>;

    WebSocketClient();
    ~WebSocketClient();

    // 禁止拷贝
    WebSocketClient(const WebSocketClient&) = delete;
    WebSocketClient& operator=(const WebSocketClient&) = delete;

    // 连接 WebSocket
    bool connect(const std::string& url, const std::string& access_token = "");
    
    // 断开连接
    void disconnect();
    
    // 发送消息
    bool send(const std::string& message);
    
    // 是否已连接
    bool is_connected() const { return connected_; }
    
    // 设置回调
    void set_message_callback(MessageCallback cb) { message_callback_ = cb; }
    void set_error_callback(ErrorCallback cb) { error_callback_ = cb; }
    void set_connect_callback(ConnectCallback cb) { connect_callback_ = cb; }

private:
    static void parse_url(const std::string& url, std::string& host, std::string& port, std::string& path);
    static bool validate_url_format(const std::string& url_lower);
    static size_t get_url_start_position(const std::string& url_lower);
    static void parse_host(const std::string& url, size_t start, size_t colon_pos,
                           size_t slash_pos, size_t query_pos, std::string& host);
    static void parse_port(const std::string& url, size_t colon_pos, size_t slash_pos,
                           size_t query_pos, bool is_ssl, std::string& port);
    static void parse_path(const std::string& url, size_t slash_pos, size_t query_pos, std::string& path);
    
    void run_loop();
    void setup_tcp_service();
    void setup_connector();
    void setup_session_callbacks(const brynet::net::TcpConnection::Ptr& session);
    static std::string generate_websocket_key();
    std::string build_handshake_request();
    void cleanup_resources();
    
    void handle_message(const std::string& data);
    void handle_handshake_response(const std::string& data);
    void handle_control_frame(brynet::net::http::WebSocketFormat::WebSocketFrameType opcode,
                              const std::string& payload);
    void send_pong_frame(const std::string& payload);
    void handle_data_frame(brynet::net::http::WebSocketFormat::WebSocketFrameType opcode,
                           const std::string& payload, bool isFin) const;
    bool extract_frame(std::string& payload,
                       brynet::net::http::WebSocketFormat::WebSocketFrameType& opcode,
                       size_t& frameSize, bool& isFin) const;
    void process_frames();
    
    brynet::net::AsyncConnector::Ptr connector_;
    brynet::net::IOThreadTcpService::Ptr tcp_service_;
    std::shared_ptr<brynet::net::TcpConnection> connection_;
    std::thread worker_thread_;
    
    std::atomic<bool> connected_;
    std::atomic<bool> running_;
    
    std::string host_;
    std::string port_;
    std::string path_;
    std::string access_token_;
    
    MessageCallback message_callback_;
    ErrorCallback error_callback_;
    ConnectCallback connect_callback_;
    
    std::mutex mutex_;
    // 用于累积分片帧
    std::string frame_buffer_;
};

} // namespace onebot

