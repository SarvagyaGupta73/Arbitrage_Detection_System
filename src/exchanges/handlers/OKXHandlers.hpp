#pragma once
#include <string>

// OKX Spot Handlers
void handle_okx_orderbook(const std::string& payload, const std::string& symbol);
void handle_okx_trade(const std::string& payload, const std::string& symbol);
void handle_okx_ticker(const std::string& payload, const std::string& symbol);
void handle_okx_mark_funding(const std::string& payload, const std::string& symbol);
void handle_okx_index_price(const std::string& payload, const std::string& symbol); 