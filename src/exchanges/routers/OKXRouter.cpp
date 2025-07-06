#include "OKXRouter.hpp"
#include "../handlers/OKXHandlers.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <algorithm>

using json = nlohmann::json;

// OKX router for multiplexed messages
void okx_router(const std::string& payload) {
    try {
        auto j = json::parse(payload);
        if (!j.contains("arg") || !j.contains("data")) return;
        std::string channel = j["arg"]["channel"].get<std::string>();
        std::string instId = j["arg"]["instId"].get<std::string>();
        std::string symbol = instId;
        std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::tolower);
        // Remove dashes and suffixes for consistency (e.g., BTC-USDT -> btcusdt)
        symbol.erase(std::remove(symbol.begin(), symbol.end(), '-'), symbol.end());
        
        // Debug: Print all incoming messages to see what we're receiving
        // std::cout << "[OKX DEBUG] Received message - Channel: " << channel << ", Symbol: " << symbol << std::endl;
        
        if (channel == "books") handle_okx_orderbook(payload, symbol);
        else if (channel == "trades" || channel == "trades-1m") {
            // std::cout << "[OKX DEBUG] Processing trade message for " << symbol << std::endl;
            handle_okx_trade(payload, symbol);
        }
        else if (channel == "tickers") handle_okx_ticker(payload, symbol);
        else if (channel == "index-tickers") handle_okx_index_price(payload, symbol);
        else if (channel == "mark-price" || channel == "funding-rate") {
            // Only process mark/funding for futures symbols
            if (symbol.find("swap") != std::string::npos || symbol.find("25") != std::string::npos) {
                handle_okx_mark_funding(payload, symbol);
            }
        }
    } catch (const std::exception& e) {
        std::cout << "[OKX ROUTER ERROR] " << e.what() << std::endl;
    }
} 