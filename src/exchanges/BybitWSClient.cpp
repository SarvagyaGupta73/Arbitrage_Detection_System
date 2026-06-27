#include "BybitWSClient.hpp"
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

BybitWSClient::BybitWSClient(const std::string& uri, MessageHandler handler, const std::vector<std::string>& subscribe_args)
    : uri(uri), message_handler(handler), subscribe_args(subscribe_args) {
    ws_client.init_asio();
    ws_client.set_message_handler([this](websocketpp::connection_hdl hdl, client::message_ptr msg) {
        this->on_message(hdl, msg);
    });
    ws_client.set_tls_init_handler([this](websocketpp::connection_hdl hdl) {
        return this->on_tls_init(hdl);
    });
    ws_client.set_open_handler([this](websocketpp::connection_hdl hdl) {
        this->on_open(hdl);
    });
}

void BybitWSClient::run() {
    websocketpp::lib::error_code ec;
    auto con = ws_client.get_connection(uri, ec);
    if (ec) {
        std::cout << "[BybitWSClient] Could not create connection: " << ec.message() << std::endl;
        return;
    }
    connection_hdl = con->get_handle();
    ws_client.connect(con);
    
    // Run with shutdown check
    while (!g_shutdown_requested) {
        ws_client.poll(); // Non-blocking poll instead of blocking run
        boost::this_thread::sleep_for(boost::chrono::milliseconds(1)); // Very small delay for faster shutdown response
    }
    
    // Close connection on shutdown
    try {
        if (connection_hdl.lock()) {
            ws_client.close(connection_hdl, websocketpp::close::status::normal, "Shutdown");
        }
    } catch (const std::exception& e) {
        std::cout << "[BYBIT] Warning: Exception during shutdown: " << e.what() << std::endl;
    }
}

void BybitWSClient::on_message(websocketpp::connection_hdl, client::message_ptr msg) {
    std::cout << "[BYBIT WS DEBUG] Received message: " << msg->get_payload().substr(0, 200) << "..." << std::endl;
    if (message_handler) message_handler(msg->get_payload());
}

std::shared_ptr<boost::asio::ssl::context> BybitWSClient::on_tls_init(websocketpp::connection_hdl) {
    auto ctx = std::make_shared<boost::asio::ssl::context>(boost::asio::ssl::context::tlsv12_client);
    ctx->set_options(boost::asio::ssl::context::default_workarounds);
    return ctx;
}

void BybitWSClient::on_open(websocketpp::connection_hdl hdl) {
    send_subscribe_message();
}

void BybitWSClient::send_subscribe_message() {
    if (subscribe_args.empty()) return;
    json sub_msg = {
        {"op", "subscribe"},
        {"args", subscribe_args}
    };
    std::string msg = sub_msg.dump();
    ws_client.send(connection_hdl, msg, websocketpp::frame::opcode::text);
    std::cout << "[BybitWSClient] Sent subscribe message: " << msg << std::endl;
} 