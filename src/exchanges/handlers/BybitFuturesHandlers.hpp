#pragma once
#include <string>

// Bybit Futures Handlers
void handle_bybit_futures_orderbook(const std::string& payload, const std::string& symbol);
void handle_bybit_futures_trade(const std::string& payload, const std::string& symbol);
void handle_bybit_futures_ticker(const std::string& payload, const std::string& symbol);
void handle_bybit_futures_funding(const std::string& payload, const std::string& symbol); 