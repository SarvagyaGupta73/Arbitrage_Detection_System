#pragma once
#include <websocketpp/config/asio_client.hpp>
#include <websocketpp/client.hpp>
#include <string>
#include <memory>
#include <functional>
#include <boost/asio/ssl/context.hpp>
#include <vector>

class BybitWSClient {
public:
    using MessageHandler = std::function<void(const std::string&)>;
    BybitWSClient(const std::string& uri, MessageHandler handler, const std::vector<std::string>& subscribe_args);
    void run();
private:
    using client = websocketpp::client<websocketpp::config::asio_tls_client>;
    client ws_client;
    websocketpp::connection_hdl connection_hdl;
    std::string uri;
    MessageHandler message_handler;
    std::vector<std::string> subscribe_args;
    void on_message(websocketpp::connection_hdl, client::message_ptr msg);
    std::shared_ptr<boost::asio::ssl::context> on_tls_init(websocketpp::connection_hdl);
    void on_open(websocketpp::connection_hdl);
    void send_subscribe_message();
}; 