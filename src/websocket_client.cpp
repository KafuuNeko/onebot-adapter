#include "onebot_adapter/websocket_client.h"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <thread>
#include <chrono>
#include <random>
#include <brynet/base/crypto/Base64.hpp>
#include <brynet/net/http/HttpParser.hpp>
#include <brynet/net/http/WebSocketFormat.hpp>

namespace onebot {

WebSocketClient::WebSocketClient()
    : connected_(false)
    , running_(false)
{
}

WebSocketClient::~WebSocketClient() {
    disconnect();
}

bool WebSocketClient::validate_url_format(const std::string& url_lower) {
    const bool is_ssl = (url_lower.find("wss://") == 0);
    const bool is_ws = (url_lower.find("ws://") == 0);
    return is_ws || is_ssl;
}

size_t WebSocketClient::get_url_start_position(const std::string& url_lower) {
    const bool is_ssl = (url_lower.find("wss://") == 0);
    return is_ssl ? 6 : 5;
}

void WebSocketClient::parse_host(const std::string& url, size_t start, size_t colon_pos, 
                                  size_t slash_pos, size_t query_pos, std::string& host) {
    size_t host_end = colon_pos;
    if (colon_pos == std::string::npos || (slash_pos != std::string::npos && colon_pos >= slash_pos)) {
        host_end = slash_pos;
    }
    if (host_end == std::string::npos) {
        host_end = query_pos;
    }
    if (host_end == std::string::npos) {
        host_end = url.length();
    }
    host = url.substr(start, host_end - start);
}

void WebSocketClient::parse_port(const std::string& url, size_t colon_pos, size_t slash_pos,
                                  size_t query_pos, bool is_ssl, std::string& port) {
    if (colon_pos != std::string::npos && (slash_pos == std::string::npos || colon_pos < slash_pos)) {
        size_t port_end = slash_pos;
        if (port_end == std::string::npos) {
            port_end = query_pos;
        }
        if (port_end == std::string::npos) {
            port_end = url.length();
        }
        port = url.substr(colon_pos + 1, port_end - colon_pos - 1);
    } else {
        port = is_ssl ? "443" : "80";
    }
}

void WebSocketClient::parse_path(const std::string& url, size_t slash_pos, size_t query_pos, std::string& path) {
    if (slash_pos != std::string::npos) {
        path = url.substr(slash_pos);
    } else if (query_pos != std::string::npos) {
        path = "/" + url.substr(query_pos);
    } else {
        path = "/";
    }
}

void WebSocketClient::parse_url(const std::string& url, std::string& host, std::string& port, std::string& path) {
    std::string url_lower = url;
    std::ranges::transform(url_lower, url_lower.begin(), ::tolower);

    if (!validate_url_format(url_lower)) {
        return;
    }

    const bool is_ssl = (url_lower.find("wss://") == 0);
    const size_t start = get_url_start_position(url_lower);
    const size_t colon_pos = url.find(':', start);
    const size_t slash_pos = url.find('/', start);
    const size_t query_pos = url.find('?', start);

    parse_host(url, start, colon_pos, slash_pos, query_pos, host);
    parse_port(url, colon_pos, slash_pos, query_pos, is_ssl, port);
    parse_path(url, slash_pos, query_pos, path);
}

bool WebSocketClient::connect(const std::string& url, const std::string& access_token) {
    if (connected_) {
        return false;
    }

    parse_url(url, host_, port_, path_);
    access_token_ = access_token;

    if (host_.empty()) {
        if (error_callback_) {
            error_callback_("Invalid WebSocket URL");
        }
        return false;
    }

    running_ = true;
    worker_thread_ = std::thread(&WebSocketClient::run_loop, this);

    return true;
}

void WebSocketClient::setup_tcp_service() {
    tcp_service_ = brynet::net::IOThreadTcpService::Create();
    tcp_service_->startWorkerThread(1);
}

void WebSocketClient::setup_connector() {
    connector_ = brynet::net::AsyncConnector::Create();
    if (!connector_) {
        if (error_callback_) {
            error_callback_("Failed to create AsyncConnector");
        }
        return;
    }
    connector_->startWorkerThread();
}

void WebSocketClient::setup_session_callbacks(const brynet::net::TcpConnection::Ptr& session) {
    std::lock_guard<std::mutex> lock(mutex_);
    connection_ = session;
    
    session->setDataCallback([this](brynet::base::BasePacketReader& reader) {
        if (const size_t len = reader.getLeft(); len > 0) {
            const std::string data(reader.currentBuffer(), len);
            reader.consumeAll();
            handle_message(data);
        }
    });

    session->setDisConnectCallback([this](const brynet::net::TcpConnection::Ptr&) {
        connected_ = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            connection_.reset();
        }
        if (error_callback_) {
            error_callback_("WebSocket connection closed");
        }
    });
}

std::string WebSocketClient::generate_websocket_key() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 255);
    unsigned char key_bytes[16];
    for (unsigned char & key_byte : key_bytes) {
        key_byte = static_cast<unsigned char>(dis(gen));
    }
    return brynet::base::crypto::base64_encode(key_bytes, 16);
}

std::string WebSocketClient::build_handshake_request() {
    std::string request_path = path_;
    std::string query_string;
    if (const size_t query_pos = path_.find('?'); query_pos != std::string::npos) {
        request_path = path_.substr(0, query_pos);
        query_string = path_.substr(query_pos);
    }

    const std::string ws_key = generate_websocket_key();

    std::stringstream ss;
    ss << "GET " << request_path << query_string << " HTTP/1.1\r\n";
    ss << "Host: " << host_ << ":" << port_ << "\r\n";
    ss << "Upgrade: websocket\r\n";
    ss << "Connection: Upgrade\r\n";
    ss << "Sec-WebSocket-Key: " << ws_key << "\r\n";
    ss << "Sec-WebSocket-Version: 13\r\n";
    if (!access_token_.empty()) {
        ss << "Authorization: Bearer " << access_token_ << "\r\n";
    }
    ss << "\r\n";

    return ss.str();
}

void WebSocketClient::cleanup_resources() {
    if (tcp_service_) {
        tcp_service_->stopWorkerThread();
        tcp_service_.reset();
    }
    if (connector_) {
        connector_->stopWorkerThread();
        connector_.reset();
    }
}

void WebSocketClient::disconnect() {
    if (!running_) {
        return;
    }

    running_ = false;
    connected_ = false;

    // 先停止工作线程，再清理连接
    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (connection_) {
        connection_->postDisConnect();
        connection_.reset();
    }
}

bool WebSocketClient::send(const std::string& message) {
    std::shared_ptr<brynet::net::TcpConnection> conn;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!connected_ || !connection_) {
            return false;
        }
        // 增加引用计数
        conn = connection_;
    }

    // 在锁外使用
    std::string frame;
    brynet::net::http::WebSocketFormat::wsFrameBuild(
        message.c_str(),
        message.size(),
        frame,
        brynet::net::http::WebSocketFormat::WebSocketFrameType::TEXT_FRAME,
        true,
        false
    );
    conn->send(frame.c_str(), frame.size());
    return true;
}

void WebSocketClient::run_loop() {
    try {
        setup_tcp_service();
        setup_connector();
        if (!connector_) {
            return;
        }

        auto enter_callback = [this](const brynet::net::TcpConnection::Ptr& session) {
            setup_session_callbacks(session);
            const std::string handshake = build_handshake_request();
            session->send(handshake.c_str(), handshake.size());
        };

        brynet::net::ConnectionOption conn_option;
        conn_option.maxRecvBufferSize = 1024 * 1024; // 1MB
        conn_option.enterCallback.emplace_back(enter_callback);

        auto completed_callback = [this, conn_option](brynet::net::TcpSocket::Ptr socket) mutable {
            tcp_service_->addTcpConnection(std::move(socket), std::move(conn_option));
        };

        auto failed_callback = [this]() {
            connected_ = false;
            if (error_callback_) {
                error_callback_("Failed to connect to WebSocket server");
            }
        };

        brynet::net::ConnectOption option;
        option.ip = host_;
        option.port = std::stoi(port_);
        option.completedCallback = completed_callback;
        option.failedCallback = failed_callback;
        connector_->asyncConnect(option);

        while (running_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        cleanup_resources();

    } catch (const std::exception& e) {
        connected_ = false;
        if (error_callback_) {
            error_callback_(std::string("WebSocket error: ") + e.what());
        }
    }
}

void WebSocketClient::handle_handshake_response(const std::string& data) {
    if (data.find("101") != std::string::npos) {
        connected_ = true;
        frame_buffer_.clear();
        if (connect_callback_) {
            connect_callback_();
        }
    }
}

void WebSocketClient::handle_control_frame(brynet::net::http::WebSocketFormat::WebSocketFrameType opcode,
                                            const std::string& payload) {
    if (opcode == brynet::net::http::WebSocketFormat::WebSocketFrameType::PING_FRAME) {
        send_pong_frame(payload);
    } else if (opcode == brynet::net::http::WebSocketFormat::WebSocketFrameType::CLOSE_FRAME) {
        connected_ = false;
        if (error_callback_) {
            error_callback_("WebSocket close frame received");
        }
    }
}

void WebSocketClient::send_pong_frame(const std::string& payload) {
    std::string pong_frame;
    brynet::net::http::WebSocketFormat::wsFrameBuild(
        payload.c_str(),
        payload.size(),
        pong_frame,
        brynet::net::http::WebSocketFormat::WebSocketFrameType::PONG_FRAME,
        true,
        false
    );
    std::lock_guard<std::mutex> lock(mutex_);
    if (connection_) {
        connection_->send(pong_frame.c_str(), pong_frame.size());
    }
}

void WebSocketClient::handle_data_frame(const brynet::net::http::WebSocketFormat::WebSocketFrameType opcode,
                                         const std::string& payload, bool isFin) const
{
    const bool is_text = (opcode == brynet::net::http::WebSocketFormat::WebSocketFrameType::TEXT_FRAME);
    const bool is_binary = (opcode == brynet::net::http::WebSocketFormat::WebSocketFrameType::BINARY_FRAME);
    if ((is_text || is_binary) && isFin && message_callback_) {
        message_callback_(payload);
    }
}

bool WebSocketClient::extract_frame(std::string& payload, 
                                     brynet::net::http::WebSocketFormat::WebSocketFrameType& opcode,
                                     size_t& frameSize, bool& isFin) const
{
    return brynet::net::http::WebSocketFormat::wsFrameExtractBuffer(
        frame_buffer_.c_str(),
        frame_buffer_.size(),
        payload,
        opcode,
        frameSize,
        isFin
    );
}

void WebSocketClient::process_frames() {
    while (!frame_buffer_.empty()) {
        std::string payload;
        brynet::net::http::WebSocketFormat::WebSocketFrameType opcode;
        size_t frameSize;
        bool isFin;

        if (!extract_frame(payload, opcode, frameSize, isFin)) {
            break;
        }

        frame_buffer_.erase(0, frameSize);

        const bool is_control = (opcode == brynet::net::http::WebSocketFormat::WebSocketFrameType::PING_FRAME ||
                                 opcode == brynet::net::http::WebSocketFormat::WebSocketFrameType::PONG_FRAME ||
                                 opcode == brynet::net::http::WebSocketFormat::WebSocketFrameType::CLOSE_FRAME);

        if (is_control && opcode != brynet::net::http::WebSocketFormat::WebSocketFrameType::PONG_FRAME) {
            handle_control_frame(opcode, payload);
            continue;
        }

        if (!is_control) {
            handle_data_frame(opcode, payload, isFin);
        }
    }
}

void WebSocketClient::handle_message(const std::string& data) {
    if (data.find("HTTP/1.1") != std::string::npos) {
        handle_handshake_response(data);
        return;
    }

    if (!connected_) return;

    frame_buffer_ += data;
    process_frames();
}

} // namespace onebot

