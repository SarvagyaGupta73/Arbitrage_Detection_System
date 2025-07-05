#include "OKXFuturesRouter.hpp"
#include "../handlers/OKXHandlers.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <algorithm>

using json = nlohmann::json;

// OKX Futures router for multiplexed messages
void okx_futures_router(const std::string& payload) {
    try {
        auto j = json::parse(payload);
        if (!j.contains("arg") || !j.contains("data")) return;
        std::string channel = j["arg"]["channel"].get<std::string>();
        std::string instId = j["arg"]["instId"].get<std::string>();
        std::string symbol = instId;
        std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::tolower);
        // For futures, we need to preserve SWAP and date suffixes for proper detection
        // Keep the original format but lowercase: BTC-USDT-SWAP -> btc-usdt-swap
        // symbol.erase(std::remove(symbol.begin(), symbol.end(), '-'), symbol.end());
        
        // Debug: Print incoming messages to see what we're receiving
        // std::cout << "[OKX FUTURES DEBUG] Received message - Channel: " << channel << ", Symbol: " << symbol << std::endl;
        
        if (channel == "books") handle_okx_orderbook(payload, symbol);
        else if (channel == "trades" || channel == "trades-1m") handle_okx_trade(payload, symbol);
        else if (channel == "tickers") handle_okx_ticker(payload, symbol);
        else if (channel == "index-tickers") handle_okx_index_price(payload, symbol);
        else if (channel == "mark-price" || channel == "funding-rate") handle_okx_mark_funding(payload, symbol);
    } catch (const std::exception& e) {
        std::cout << "[OKX FUTURES ROUTER ERROR] " << e.what() << std::endl;
    }
} 