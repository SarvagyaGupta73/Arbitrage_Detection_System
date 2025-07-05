#pragma once
#include <string>
#include <nlohmann/json.hpp>

// Bybit Spot Handlers
void handle_bybit_spot_orderbook(const std::string& payload, const std::string& symbol);
void handle_bybit_spot_trade(const std::string& payload, const std::string& symbol);
void handle_bybit_spot_ticker(const std::string& payload, const std::string& symbol);

// Bybit Perpetual Handlers
void handle_bybit_perp_orderbook(const std::string& payload, const std::string& symbol);
void handle_bybit_perp_trade(const std::string& payload, const std::string& symbol);
void handle_bybit_perp_ticker(const std::string& payload, const std::string& symbol);
void handle_bybit_perp_funding(const std::string& payload, const std::string& symbol);

 