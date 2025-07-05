#include "BinanceWSClient.hpp"
#include <iostream>
#include <websocketpp/config/asio_client.hpp>
#include <websocketpp/client.hpp>
#include <boost/asio/ssl/context.hpp>
#include <json.hpp>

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
        std::cout << "Could not create connection: " << ec.message() << std::endl;
        return;
    }
    connection_hdl = con->get_handle();
    ws_client.connect(con);
    ws_client.run();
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

// Multi-stream constructor
BinanceWSClient::BinanceWSClient(const std::vector<std::string>& streams, MessageHandler handler)
    : BinanceWSClient(get_stream_uri(streams), handler) {} 