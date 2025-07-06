#include "BybitFuturesHandlers.hpp"
#include "../../core/Engine.hpp"
#include "../../data/MarkFunding.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <algorithm>
#include <mutex>

using json = nlohmann::json;

// Bybit Futures Handlers
void handle_bybit_futures_orderbook(const std::string& payload, const std::string& symbol) {
    try {
        json data = json::parse(payload);
        if (data.contains("data")) {
            auto& orderbook_data = data["data"];
            if (orderbook_data.contains("a") && orderbook_data.contains("b")) {
                std::string symbol_lower = symbol;
                std::transform(symbol_lower.begin(), symbol_lower.end(), symbol_lower.begin(), ::tolower);
                
                OrderBook orderbook;
                orderbook.event_time = orderbook_data.value("ts", 0);
                
                // Process asks
                for (const auto& ask : orderbook_data["a"]) {
                    if (ask.size() >= 2) {
                        orderbook.asks.push_back({std::stod(ask[0].get<std::string>()), std::stod(ask[1].get<std::string>())});
                    }
                }
                
                // Process bids
                for (const auto& bid : orderbook_data["b"]) {
                    if (bid.size() >= 2) {
                        orderbook.bids.push_back({std::stod(bid[0].get<std::string>()), std::stod(bid[1].get<std::string>())});
                    }
                }
                
                std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
                Engine::instance().orderbooks["BYBIT_FUTURES_" + symbol_lower] = orderbook;
                if (!orderbook.bids.empty() && !orderbook.asks.empty()) {
                    std::cout << "[BYBIT FUTURES ORDERBOOK] " << symbol_lower << " - Best Bid: " << orderbook.bids[0].first << " (" << orderbook.bids[0].second << "), Best Ask: " << orderbook.asks[0].first << " (" << orderbook.asks[0].second << ")" << std::endl;
                }
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT FUTURES] Error parsing orderbook: " << e.what() << std::endl;
    }
}

void handle_bybit_futures_trade(const std::string& payload, const std::string& symbol) {
    try {
        json data = json::parse(payload);
        if (data.contains("data")) {
            auto& trade_data = data["data"];
            if (trade_data.is_array() && !trade_data.empty()) {
                auto& trade = trade_data[0];
                std::string symbol_lower = symbol;
                std::transform(symbol_lower.begin(), symbol_lower.end(), symbol_lower.begin(), ::tolower);
                
                Trade trade_obj;
                trade_obj.price = std::stod(trade["p"].get<std::string>());
                trade_obj.qty = std::stod(trade["v"].get<std::string>());
                trade_obj.time = trade.value("T", 0);
                trade_obj.is_sell = trade["S"].get<std::string>() == "Sell";
                
                std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
                Engine::instance().trades["BYBIT_FUTURES_" + symbol_lower] = trade_obj;
                double contract_value = trade_obj.price * trade_obj.qty;
                std::cout << "[BYBIT FUTURES TRADE] " << symbol_lower << " - Price: " << trade_obj.price << ", Qty: " << trade_obj.qty << ", Side: " << (trade_obj.is_sell ? "SELL" : "BUY") << ", Contract Value: $" << contract_value << ", Time: " << trade_obj.time << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT FUTURES] Error parsing trade: " << e.what() << std::endl;
    }
}

void handle_bybit_futures_ticker(const std::string& payload, const std::string& symbol) {
    try {
        json data = json::parse(payload);
        if (data.contains("data")) {
            auto& ticker_data = data["data"];
            std::string symbol_lower = symbol;
            std::transform(symbol_lower.begin(), symbol_lower.end(), symbol_lower.begin(), ::tolower);
            
            Ticker ticker;
            
            // Handle different ticker data formats for futures
            if (ticker_data.contains("markPrice") && !ticker_data["markPrice"].is_null()) {
                ticker.last = std::stod(ticker_data["markPrice"].get<std::string>());
            }
            if (ticker_data.contains("indexPrice") && !ticker_data["indexPrice"].is_null()) {
                // Store index price in a different field or use it as reference
                double index_price = std::stod(ticker_data["indexPrice"].get<std::string>());
                ticker.high = index_price; // Using high field to store index price temporarily
            }
            if (ticker_data.contains("basis") && !ticker_data["basis"].is_null()) {
                ticker.low = std::stod(ticker_data["basis"].get<std::string>());
            }
            if (ticker_data.contains("basisRate") && !ticker_data["basisRate"].is_null()) {
                ticker.change_24h = std::stod(ticker_data["basisRate"].get<std::string>());
            }
            if (ticker_data.contains("openInterestValue") && !ticker_data["openInterestValue"].is_null()) {
                ticker.volume = std::stod(ticker_data["openInterestValue"].get<std::string>());
            }
            
            // Also handle regular ticker fields if they exist
            if (ticker_data.contains("lastPrice") && !ticker_data["lastPrice"].is_null()) {
                ticker.last = std::stod(ticker_data["lastPrice"].get<std::string>());
            }
            if (ticker_data.contains("highPrice24h") && !ticker_data["highPrice24h"].is_null()) {
                ticker.high = std::stod(ticker_data["highPrice24h"].get<std::string>());
            }
            if (ticker_data.contains("lowPrice24h") && !ticker_data["lowPrice24h"].is_null()) {
                ticker.low = std::stod(ticker_data["lowPrice24h"].get<std::string>());
            }
            if (ticker_data.contains("turnover24h") && !ticker_data["turnover24h"].is_null()) {
                ticker.volume = std::stod(ticker_data["turnover24h"].get<std::string>());
            }
            
            std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
            Engine::instance().tickers["BYBIT_FUTURES_" + symbol_lower] = ticker;
            
            // Also store mark price and index price in mark_fundings for synthetic arbitrage
            if (ticker_data.contains("markPrice") && !ticker_data["markPrice"].is_null()) {
                MarkFunding mf;
                mf.mark_price = std::stod(ticker_data["markPrice"].get<std::string>());
                
                if (ticker_data.contains("indexPrice") && !ticker_data["indexPrice"].is_null()) {
                    mf.index_price = std::stod(ticker_data["indexPrice"].get<std::string>());
                }
                
                // Use default funding rate for futures (not perpetuals)
                mf.funding_rate = 0.0001; // Default 0.01%
                
                Engine::instance().mark_fundings["BYBIT_FUTURES_" + symbol_lower] = mf;
            }
            
            // Enhanced printing for futures data
            std::cout << "[BYBIT FUTURES TICKER] " << symbol_lower;
            if (ticker.last > 0) std::cout << " - Mark Price: " << ticker.last;
            if (ticker.high > 0) std::cout << ", Index Price: " << ticker.high;
            if (ticker.low > 0) std::cout << ", Basis: " << ticker.low;
            if (ticker.change_24h != 0) std::cout << ", Basis Rate: " << ticker.change_24h;
            if (ticker.volume > 0) std::cout << ", OI Value: " << ticker.volume;
            std::cout << std::endl;
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT FUTURES] Error parsing ticker: " << e.what() << std::endl;
    }
}

void handle_bybit_futures_funding(const std::string& payload, const std::string& symbol) {
    try {
        json data = json::parse(payload);
        if (data.contains("data")) {
            auto& funding_data = data["data"];
            std::string symbol_lower = symbol;
            std::transform(symbol_lower.begin(), symbol_lower.end(), symbol_lower.begin(), ::tolower);
            
            MarkFunding mark_funding;
            
            // Try to get funding rate from data first, fallback to fixed rate
            if (funding_data.contains("fundingRate") && !funding_data["fundingRate"].is_null()) {
                mark_funding.funding_rate = std::stod(funding_data["fundingRate"].get<std::string>());
            } else {
                // Bybit Futures typically uses similar fixed rates
                // Using 0.01% per 8-hour period as default (0.0001 in decimal)
                mark_funding.funding_rate = 0.0001; // Fixed rate fallback
            }
            
            if (funding_data.contains("markPrice") && !funding_data["markPrice"].is_null()) {
                mark_funding.mark_price = std::stod(funding_data["markPrice"].get<std::string>());
            }
            if (funding_data.contains("indexPrice") && !funding_data["indexPrice"].is_null()) {
                mark_funding.index_price = std::stod(funding_data["indexPrice"].get<std::string>());
            }
            mark_funding.next_funding_time = funding_data.value("nextFundingTime", 0);
            
            std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
            Engine::instance().mark_fundings["BYBIT_FUTURES_" + symbol_lower] = mark_funding;
            std::cout << "[BYBIT FUTURES FUNDING] " << symbol_lower 
                      << " - Mark: " << mark_funding.mark_price 
                      << ", Funding: " << std::fixed << std::setprecision(8) << (mark_funding.funding_rate * 100) << "% (raw: " << std::fixed << std::setprecision(8) << mark_funding.funding_rate << ")" << std::endl;
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT FUTURES] Error parsing funding: " << e.what() << std::endl;
    }
} 