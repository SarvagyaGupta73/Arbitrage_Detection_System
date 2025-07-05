#include "BinanceRouter.hpp"
#include "../handlers/BinanceHandlers.hpp"
#include <json.hpp>
#include <iostream>

using json = nlohmann::json;

// Router for Binance multi-stream messages
void binance_router(const std::string& payload) {
    try {
        auto j = nlohmann::json::parse(payload);
        if (!j.contains("stream") || !j.contains("data")) return;
        std::string stream = j["stream"].get<std::string>();
        const std::string& data = j["data"].dump();
        // stream format: <symbol>@<type>
        auto at_pos = stream.find('@');
        if (at_pos == std::string::npos) return;
        std::string symbol = stream.substr(0, at_pos);
        std::string type = stream.substr(at_pos + 1);
        if (type == "depth") handle_binance_orderbook(data, symbol);
        else if (type == "trade") handle_binance_trade(data, symbol);
        else if (type == "ticker") handle_binance_ticker(data, symbol);
        else if (type == "markPrice") handle_binance_mark_funding(data, symbol);
    } catch (const std::exception& e) {
        std::cout << "[BINANCE ROUTER ERROR] " << e.what() << std::endl;
    }
}

 