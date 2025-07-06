#include "BybitHandlers.hpp"
#include "../../core/Engine.hpp"
#include "../../core/ArbitrageEngine.hpp"
#include <iostream>
#include <algorithm>

using json = nlohmann::json;

// Bybit Spot Handlers
void handle_bybit_spot_orderbook(const std::string& payload, const std::string& symbol) {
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
                Engine::instance().orderbooks["bybit:" + symbol_lower] = orderbook;
                std::cout << "[BYBIT SPOT] Received orderbook for " << symbol_lower << " - Top Bid: " << (orderbook.bids.empty() ? "N/A" : std::to_string(orderbook.bids[0].first)) << ", Top Ask: " << (orderbook.asks.empty() ? "N/A" : std::to_string(orderbook.asks[0].first)) << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT SPOT] Error parsing orderbook: " << e.what() << std::endl;
    }
}

void handle_bybit_spot_trade(const std::string& payload, const std::string& symbol) {
    try {
        json data = json::parse(payload);
        std::cout << "[BYBIT SPOT DEBUG] Received trade payload for " << symbol << ":\n" << data.dump(2) << std::endl;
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
                Engine::instance().trades["bybit:" + symbol_lower] = trade_obj;
                std::cout << "[BYBIT SPOT] Received trade for " << symbol_lower << " - Price: " << trade_obj.price << ", Qty: " << trade_obj.qty << ", Side: " << (trade_obj.is_sell ? "SELL" : "BUY") << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT SPOT] Error parsing trade: " << e.what() << std::endl;
    }
}

void handle_bybit_spot_ticker(const std::string& payload, const std::string& symbol) {
    try {
        json data = json::parse(payload);
        if (data.contains("data")) {
            auto& ticker_data = data["data"];
            std::string symbol_lower = symbol;
            std::transform(symbol_lower.begin(), symbol_lower.end(), symbol_lower.begin(), ::tolower);
            
            Ticker ticker;
            
            // Handle potential null values or missing fields
            if (ticker_data.contains("lastPrice") && !ticker_data["lastPrice"].is_null()) {
                ticker.last = std::stod(ticker_data["lastPrice"].get<std::string>());
            }
            if (ticker_data.contains("price24hPcnt") && !ticker_data["price24hPcnt"].is_null()) {
                ticker.change_24h = std::stod(ticker_data["price24hPcnt"].get<std::string>());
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
            Engine::instance().tickers["bybit:" + symbol_lower] = ticker;
            std::cout << "[BYBIT SPOT] Received ticker for " << symbol_lower << " - Last: " << ticker.last << ", 24h%: " << ticker.change_24h << std::endl;
            
            // Update arbitrage engine with latest price
            if (ticker.last > 0) {
                ArbitrageEngine::instance().update_price("BYBIT", symbol, ticker.last);
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT SPOT] Error parsing ticker: " << e.what() << std::endl;
    }
}

// Bybit Perpetual Handlers
void handle_bybit_perp_orderbook(const std::string& payload, const std::string& symbol) {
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
                Engine::instance().orderbooks["BYBIT_PERP_" + symbol_lower] = orderbook;
                if (!orderbook.bids.empty() && !orderbook.asks.empty()) {
                    std::cout << "[BYBIT PERP ORDERBOOK] " << symbol_lower << " - Best Bid: " << orderbook.bids[0].first << " (" << orderbook.bids[0].second << "), Best Ask: " << orderbook.asks[0].first << " (" << orderbook.asks[0].second << ")" << std::endl;
                }
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT PERP] Error parsing orderbook: " << e.what() << std::endl;
    }
}

void handle_bybit_perp_trade(const std::string& payload, const std::string& symbol) {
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
                Engine::instance().trades["BYBIT_PERP_" + symbol_lower] = trade_obj;
                double contract_value = trade_obj.price * trade_obj.qty;
                std::cout << "[BYBIT PERP TRADE] " << symbol_lower << " - Price: " << trade_obj.price << ", Qty: " << trade_obj.qty << ", Side: " << (trade_obj.is_sell ? "SELL" : "BUY") << ", Contract Value: $" << contract_value << ", Time: " << trade_obj.time << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT PERP] Error parsing trade: " << e.what() << std::endl;
    }
}

void handle_bybit_perp_ticker(const std::string& payload, const std::string& symbol) {
    try {
        json data = json::parse(payload);
        if (data.contains("data")) {
            auto& ticker_data = data["data"];
            std::string symbol_lower = symbol;
            std::transform(symbol_lower.begin(), symbol_lower.end(), symbol_lower.begin(), ::tolower);
            
            Ticker ticker;
            // Handle potential null values or missing fields more robustly
            if (ticker_data.contains("lastPrice") && !ticker_data["lastPrice"].is_null() && !ticker_data["lastPrice"].get<std::string>().empty()) {
                ticker.last = std::stod(ticker_data["lastPrice"].get<std::string>());
            }
            if (ticker_data.contains("price24hPcnt") && !ticker_data["price24hPcnt"].is_null() && !ticker_data["price24hPcnt"].get<std::string>().empty()) {
                ticker.change_24h = std::stod(ticker_data["price24hPcnt"].get<std::string>());
            }
            if (ticker_data.contains("highPrice24h") && !ticker_data["highPrice24h"].is_null() && !ticker_data["highPrice24h"].get<std::string>().empty()) {
                ticker.high = std::stod(ticker_data["highPrice24h"].get<std::string>());
            }
            if (ticker_data.contains("lowPrice24h") && !ticker_data["lowPrice24h"].is_null() && !ticker_data["lowPrice24h"].get<std::string>().empty()) {
                ticker.low = std::stod(ticker_data["lowPrice24h"].get<std::string>());
            }
            if (ticker_data.contains("turnover24h") && !ticker_data["turnover24h"].is_null() && !ticker_data["turnover24h"].get<std::string>().empty()) {
                ticker.volume = std::stod(ticker_data["turnover24h"].get<std::string>());
            }
            
            std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
            Engine::instance().tickers["BYBIT_PERP_" + symbol_lower] = ticker;
            
            // Only print if we have at least some valid data
            if (ticker.last > 0 || ticker.high > 0 || ticker.low > 0 || ticker.volume > 0) {
                std::cout << "[BYBIT PERP TICKER] " << symbol_lower << " - Last: " << (ticker.last > 0 ? std::to_string(ticker.last) : "N/A") 
                          << ", High: " << (ticker.high > 0 ? std::to_string(ticker.high) : "N/A") 
                          << ", Low: " << (ticker.low > 0 ? std::to_string(ticker.low) : "N/A") 
                          << ", Volume: " << (ticker.volume > 0 ? std::to_string(ticker.volume) : "N/A") << std::endl;
            } else {
                std::cout << "[BYBIT PERP TICKER] " << symbol_lower << " - All fields null/missing (normal for Bybit)" << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT PERP] Error parsing ticker: " << e.what() << std::endl;
    }
}

void handle_bybit_perp_funding(const std::string& payload, const std::string& symbol) {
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
                // Bybit typically uses similar fixed rates to Binance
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
            Engine::instance().mark_fundings["BYBIT_PERP_" + symbol_lower] = mark_funding;
            std::cout << "[BYBIT PERP FUNDING] " << symbol_lower 
                      << " - Mark: " << mark_funding.mark_price 
                      << ", Funding: " << (mark_funding.funding_rate * 100) << "%" << std::endl;
        }
    } catch (const std::exception& e) {
        std::cerr << "[BYBIT PERP] Error parsing funding: " << e.what() << std::endl;
    }
}

 