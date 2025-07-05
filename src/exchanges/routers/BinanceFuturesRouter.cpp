#include "BinanceFuturesRouter.hpp"
#include "../handlers/BinanceHandlers.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <algorithm>

using json = nlohmann::json;

// Binance Futures router for multiplexed messages
void binance_futures_router(const std::string& payload) {
    try {
        auto j = json::parse(payload);
        if (!j.contains("stream") || !j.contains("data")) return;
        std::string stream = j["stream"].get<std::string>();
        std::string symbol = stream.substr(0, stream.find('@'));
        std::string data_type = stream.substr(stream.find('@') + 1);
        
        // Convert symbol to lowercase for consistency
        std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::tolower);
        
        if (data_type == "depth") handle_binance_orderbook(payload, symbol);
        else if (data_type == "trade") handle_binance_trade(payload, symbol);
        else if (data_type == "ticker") handle_binance_ticker(payload, symbol);
        else if (data_type == "markPrice") handle_binance_mark_funding(payload, symbol);
    } catch (const std::exception& e) {
        std::cout << "[BINANCE FUTURES ROUTER ERROR] " << e.what() << std::endl;
    }
} 