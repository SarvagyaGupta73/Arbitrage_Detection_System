#include "BybitFuturesRouter.hpp"
#include "../handlers/BybitFuturesHandlers.hpp"
#include <nlohmann/json.hpp>
#include <iostream>

using json = nlohmann::json;

void bybit_futures_router(const std::string& payload) {
    try {
        json data = json::parse(payload);
        std::cout << "[BYBIT FUTURES DEBUG] Received message: " << data.dump(2) << std::endl;
        
        if (data.contains("topic")) {
            std::string topic = data["topic"];
            std::string symbol = data.value("data", json::object()).value("s", "");
            
            std::cout << "[BYBIT FUTURES DEBUG] Topic: " << topic << ", Symbol: " << symbol << std::endl;
            
            if (topic.find("orderbook") != std::string::npos) {
                handle_bybit_futures_orderbook(payload, symbol);
            } else if (topic.find("publicTrade") != std::string::npos) {
                handle_bybit_futures_trade(payload, symbol);
            } else if (topic.find("tickers") != std::string::npos) {
                handle_bybit_futures_ticker(payload, symbol);
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT FUTURES ROUTER] Error: " << e.what() << std::endl;
    }
} 