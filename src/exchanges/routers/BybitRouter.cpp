#include "BybitRouter.hpp"
#include "../handlers/BybitHandlers.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <algorithm>

using json = nlohmann::json;

void bybit_spot_router(const std::string& payload) {
    try {
        json data = json::parse(payload);
        if (data.contains("topic")) {
            std::string topic = data["topic"];
            
            // Extract symbol from topic (e.g., "orderbook.50.BTCUSDT" -> "BTCUSDT")
            std::string symbol = "";
            size_t last_dot = topic.find_last_of('.');
            if (last_dot != std::string::npos) {
                symbol = topic.substr(last_dot + 1);
            }
            
            if (topic.find("orderbook") != std::string::npos) {
                handle_bybit_spot_orderbook(payload, symbol);
            } else if (topic.find("publicTrade") != std::string::npos) {
                handle_bybit_spot_trade(payload, symbol);
            } else if (topic.find("tickers") != std::string::npos) {
                handle_bybit_spot_ticker(payload, symbol);
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT SPOT ROUTER] Error: " << e.what() << std::endl;
    }
}

void bybit_perp_router(const std::string& payload) {
    try {
        json data = json::parse(payload);
        if (data.contains("topic")) {
            std::string topic = data["topic"];
            std::string symbol = data.value("data", json::object()).value("s", "");
            
            // Debug: Print all topics to see what we're receiving
            std::cout << "[BYBIT PERP DEBUG] Received topic: " << topic << " for symbol: " << symbol << std::endl;
            
            // Debug: Print raw payload for trade topics to see what we're missing
            if (topic.find("publicTrade") != std::string::npos) {
                std::cout << "[BYBIT PERP DEBUG] TRADE PAYLOAD: " << payload << std::endl;
            }
            
            if (topic.find("orderbook") != std::string::npos) {
                handle_bybit_perp_orderbook(payload, symbol);
            } else if (topic.find("publicTrade") != std::string::npos) {
                handle_bybit_perp_trade(payload, symbol);
            } else if (topic.find("tickers") != std::string::npos) {
                handle_bybit_perp_ticker(payload, symbol);
            } else if (topic.find("funding.rate") != std::string::npos) {
                std::cout << "[BYBIT FUNDING RATE] Received funding rate data for " << symbol << ": " << payload.substr(0, 200) << "..." << std::endl;
                handle_bybit_perp_funding(payload, symbol);
            } else if (topic.find("funding.") != std::string::npos) {
                std::cout << "[BYBIT FUNDING] Received funding data for " << symbol << ": " << payload.substr(0, 200) << "..." << std::endl;
                handle_bybit_perp_funding(payload, symbol);
            } else {
                std::cout << "[BYBIT PERP DEBUG] Unhandled topic: " << topic << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT PERP ROUTER] Error: " << e.what() << std::endl;
    }
}

 