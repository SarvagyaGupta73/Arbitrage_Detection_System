#include "OKXWSClient.hpp"
#include <iostream>
#include <websocketpp/config/asio_client.hpp>
#include <websocketpp/client.hpp>
#include <boost/asio/ssl/context.hpp>
#include <boost/thread/thread.hpp>
#include <boost/chrono.hpp>
#include <json.hpp>

// External global shutdown flag
extern std::atomic<bool> g_shutdown_requested;

using json = nlohmann::json;

OKXWSClient::OKXWSClient(const std::string& uri, MessageHandler handler, const std::vector<std::string>& subscribe_args)
    : uri(uri), message_handler(handler), subscribe_args(subscribe_args) {
    // std::cout << "[OKXWSClient] Constructor called for URI: " << uri << std::endl;
    ws_client.init_asio();
    ws_client.set_message_handler([this](websocketpp::connection_hdl hdl, client::message_ptr msg) {
        // std::cout << "[OKXWSClient] set_message_handler triggered" << std::endl;
        this->on_message(hdl, msg);
    });
    ws_client.set_tls_init_handler([this](websocketpp::connection_hdl hdl) {
        // std::cout << "[OKXWSClient] set_tls_init_handler triggered" << std::endl;
        return this->on_tls_init(hdl);
    });
    ws_client.set_open_handler([this](websocketpp::connection_hdl hdl) {
        // std::cout << "[OKXWSClient] set_open_handler triggered" << std::endl;
        this->on_open(hdl);
    });
    // std::cout << "[OKXWSClient] Constructor finished" << std::endl;
}

void OKXWSClient::run() {
    // std::cout << "[OKXWSClient] run() called" << std::endl;
    websocketpp::lib::error_code ec;
    auto con = ws_client.get_connection(uri, ec);
    if (ec) {
        std::cout << "[OKXWSClient] Could not create connection: " << ec.message() << std::endl;
        return;
    }
    connection_hdl = con->get_handle();
    ws_client.connect(con);
    
    // Run with shutdown check
    while (!g_shutdown_requested) {
        ws_client.poll(); // Non-blocking poll instead of blocking run
        boost::this_thread::sleep_for(boost::chrono::milliseconds(1)); // Small delay
    }
    
    // Close connection on shutdown
    try {
        if (connection_hdl.lock()) {
            ws_client.close(connection_hdl, websocketpp::close::status::normal, "Shutdown");
        }
    } catch (const std::exception& e) {
        std::cout << "[OKX] Warning: Exception during shutdown: " << e.what() << std::endl;
    }
}

void OKXWSClient::on_message(websocketpp::connection_hdl, client::message_ptr msg) {
    // std::cout << "[OKXWSClient] on_message called" << std::endl;
    try {
        if (message_handler) message_handler(msg->get_payload());
    } catch (const std::exception& e) {
        std::cout << "[OKXWSClient] Exception in message_handler: " << e.what() << std::endl;
    } catch (...) {
        std::cout << "[OKXWSClient] Unknown exception in message_handler!" << std::endl;
    }
    // std::cout << "[OKXWSClient] on_message finished" << std::endl;
}

std::shared_ptr<boost::asio::ssl::context> OKXWSClient::on_tls_init(websocketpp::connection_hdl) {
    // std::cout << "[OKXWSClient] on_tls_init called" << std::endl;
    auto ctx = std::make_shared<boost::asio::ssl::context>(boost::asio::ssl::context::tlsv12_client);
    ctx->set_options(boost::asio::ssl::context::default_workarounds);
    // std::cout << "[OKXWSClient] on_tls_init finished" << std::endl;
    return ctx;
}

void OKXWSClient::on_open(websocketpp::connection_hdl hdl) {
    // std::cout << "[OKXWSClient] on_open called" << std::endl;
    send_subscribe_message();
    // std::cout << "[OKXWSClient] on_open finished" << std::endl;
}

void OKXWSClient::send_subscribe_message() {
    // std::cout << "[OKXWSClient] send_subscribe_message called" << std::endl;
    if (subscribe_args.empty()) {
        std::cout << "[OKXWSClient] subscribe_args is empty" << std::endl;
        return;
    }
    // OKX expects a JSON array of subscription objects
    json sub_msg = json::array();
    for (const auto& arg : subscribe_args) {
        try {
            sub_msg.push_back(json::parse(arg));
        } catch (const std::exception& e) {
            std::cout << "[OKXWSClient] Exception parsing subscribe_arg: " << arg << " | " << e.what() << std::endl;
        }
    }
    json msg = {
        {"op", "subscribe"},
        {"args", sub_msg}
    };
    std::string out = msg.dump();
    // std::cout << "[OKXWSClient] Final subscribe message to send: " << out << std::endl;
    try {
        ws_client.send(connection_hdl, out, websocketpp::frame::opcode::text);
        // std::cout << "[OKXWSClient] Sent subscribe message: " << out << std::endl;
    } catch (const std::exception& e) {
        std::cout << "[OKXWSClient] Exception sending subscribe message: " << e.what() << std::endl;
    }
    // std::cout << "[OKXWSClient] send_subscribe_message finished" << std::endl;
} 