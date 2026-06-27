#include "BinanceWSClient.hpp"
#include <iostream>
#include <websocketpp/config/asio_client.hpp>
#include <websocketpp/client.hpp>
#include <boost/asio/ssl/context.hpp>
#include <json.hpp>
#include <atomic>
#include <boost/thread/thread.hpp>
#include <boost/chrono.hpp>

using json = nlohmann::json;

BinanceWSClient::BinanceWSClient(const std::string& uri, MessageHandler handler)
    : uri(uri), message_handler(handler) {
    ws_client.init_asio();
    ws_client.set_message_handler([this](websocketpp::connection_hdl hdl, client::message_ptr msg) {
        this->on_message(hdl, msg);
    });
    ws_client.set_tls_init_handler([this](websocketpp::connection_hdl hdl) {
        return this->on_tls_init(hdl);
    });
}

void BinanceWSClient::run() {
    websocketpp::lib::error_code ec;
    auto con = ws_client.get_connection(uri, ec);
    if (ec) {
        std::cout << "[BINANCE WS] Could not create connection: " << ec.message() << std::endl;
        return;
    }
    
    // Add connection event handlers for better debugging
    con->set_open_handler([](websocketpp::connection_hdl hdl) {
        std::cout << "[BINANCE WS] Connection opened successfully" << std::endl;
    });
    
    con->set_fail_handler([](websocketpp::connection_hdl hdl) {
        std::cout << "[BINANCE WS] Connection failed" << std::endl;
    });
    
    con->set_close_handler([](websocketpp::connection_hdl hdl) {
        std::cout << "[BINANCE WS] Connection closed" << std::endl;
    });
    
    connection_hdl = con->get_handle();
    
    std::cout << "[BINANCE WS] Attempting to connect to: " << uri << std::endl;
    ws_client.connect(con);
    
    extern std::atomic<bool> g_shutdown_requested;
    while (!g_shutdown_requested) {
        ws_client.poll();
        boost::this_thread::sleep_for(boost::chrono::milliseconds(1));
    }
    try {
        if (connection_hdl.lock()) {
            ws_client.close(connection_hdl, websocketpp::close::status::normal, "Shutdown");
        }
    } catch (const std::exception& e) {
        std::cout << "[BINANCE] Warning: Exception during shutdown: " << e.what() << std::endl;
    }
}

void BinanceWSClient::on_message(websocketpp::connection_hdl, client::message_ptr msg) {
    if (message_handler) {
        message_handler(msg->get_payload());
    }
}

std::shared_ptr<boost::asio::ssl::context> BinanceWSClient::on_tls_init(websocketpp::connection_hdl) {
    namespace asio = boost::asio;
    auto ctx = std::make_shared<asio::ssl::context>(asio::ssl::context::tlsv12_client);
    try {
        ctx->set_options(asio::ssl::context::default_workarounds |
                         asio::ssl::context::no_sslv2 |
                         asio::ssl::context::no_sslv3 |
                         asio::ssl::context::single_dh_use);
    } catch (std::exception& e) {
        std::cout << "Error in TLS initialization: " << e.what() << std::endl;
    }
    return ctx;
}

// Helper to build the multiplexed stream URI
std::string BinanceWSClient::get_stream_uri(const std::vector<std::string>& streams) {
    std::string uri = "wss://stream.binance.com:9443/stream?streams=";
    for (size_t i = 0; i < streams.size(); ++i) {
        uri += streams[i];
        if (i + 1 < streams.size()) uri += "/";
    }
    return uri;
}

// Helper to build the futures multiplexed stream URI
std::string BinanceWSClient::get_futures_stream_uri(const std::vector<std::string>& streams) {
    std::string uri = "wss://fstream.binance.com/stream?streams=";
    for (size_t i = 0; i < streams.size(); ++i) {
        uri += streams[i];
        if (i + 1 < streams.size()) uri += "/";
    }
    std::cout << "[BINANCE FUTURES] Built futures URI: " << uri << std::endl;
    return uri;
}

// Multi-stream constructor
BinanceWSClient::BinanceWSClient(const std::vector<std::string>& streams, MessageHandler handler)
    : BinanceWSClient(get_stream_uri(streams), handler) {} 

// Multi-stream constructor for futures
BinanceWSClient::BinanceWSClient(const std::vector<std::string>& streams, MessageHandler handler, bool is_futures)
    : BinanceWSClient(is_futures ? get_futures_stream_uri(streams) : get_stream_uri(streams), handler) {} 