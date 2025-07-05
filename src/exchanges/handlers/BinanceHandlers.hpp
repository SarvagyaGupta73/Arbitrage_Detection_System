#pragma once
#include <string>
#include "data/OrderBook.hpp"
#include "data/Trade.hpp"
#include "data/Ticker.hpp"
#include "data/MarkFunding.hpp"

// Binance data handlers
void handle_binance_orderbook(const std::string& payload, const std::string& symbol);
void handle_binance_trade(const std::string& payload, const std::string& symbol);
void handle_binance_ticker(const std::string& payload, const std::string& symbol);
void handle_binance_mark_funding(const std::string& payload, const std::string& symbol); 