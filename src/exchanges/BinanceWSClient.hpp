#pragma once
#include <websocketpp/config/asio_client.hpp>
#include <websocketpp/client.hpp>
#include <string>
#include <memory>
#include <functional>
#include <boost/asio/ssl/context.hpp>

class BinanceWSClient {
public:
    using MessageHandler = std::function<void(const std::string&)>;
    // New constructor for multi-stream
    BinanceWSClient(const std::vector<std::string>& streams, MessageHandler handler);
    // Multi-stream constructor for futures
    BinanceWSClient(const std::vector<std::string>& streams, MessageHandler handler, bool is_futures);
    // Helper to build the multiplexed stream URI
    static std::string get_stream_uri(const std::vector<std::string>& streams);
    // Helper to build the futures multiplexed stream URI
    static std::string get_futures_stream_uri(const std::vector<std::string>& streams);
    BinanceWSClient(const std::string& uri, MessageHandler handler); // keep old for compatibility
    void run();
private:
    using client = websocketpp::client<websocketpp::config::asio_tls_client>;
    client ws_client;
    websocketpp::connection_hdl connection_hdl;
    std::string uri;
    MessageHandler message_handler;
    void on_message(websocketpp::connection_hdl, client::message_ptr msg);
    std::shared_ptr<boost::asio::ssl::context> on_tls_init(websocketpp::connection_hdl);
}; 