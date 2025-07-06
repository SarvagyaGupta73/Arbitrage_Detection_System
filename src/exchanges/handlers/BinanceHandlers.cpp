#include "BinanceHandlers.hpp"
#include "core/Engine.hpp"
#include "core/ArbitrageEngine.hpp"
#include <json.hpp>
#include <iostream>
#include <algorithm>
#include <iomanip> // Required for std::fixed and std::setprecision

using json = nlohmann::json;

void handle_binance_orderbook(const std::string& payload, const std::string& symbol) {
    try {
        auto j = nlohmann::json::parse(payload);
        const auto& data = j.contains("data") ? j["data"] : j;
        OrderBook ob;
        ob.event_time = data.value("E", 0ULL);
        if (data.contains("b")) {
            int count = 0;
            for (const auto& bid : data["b"]) {
                if (bid.is_array() && bid.size() >= 2 && !bid[0].is_null() && !bid[1].is_null() && bid[0] != "" && bid[1] != "") {
                    ob.bids.emplace_back(std::stod(bid[0].get<std::string>()), std::stod(bid[1].get<std::string>()));
                }
                if (++count >= 10) break;
            }
        }
        if (data.contains("a")) {
            int count = 0;
            for (const auto& ask : data["a"]) {
                if (ask.is_array() && ask.size() >= 2 && !ask[0].is_null() && !ask[1].is_null() && ask[0] != "" && ask[1] != "") {
                    ob.asks.emplace_back(std::stod(ask[0].get<std::string>()), std::stod(ask[1].get<std::string>()));
                }
                if (++count >= 10) break;
            }
        }
        if (!ob.bids.empty() || !ob.asks.empty()) {
            std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
            Engine::instance().orderbooks["binance:" + symbol] = ob;
            
            // Print orderbook data
            std::string exchange_type = (symbol.find("_") != std::string::npos) ? "FUTURES" : "SPOT";
            if (!ob.bids.empty() && !ob.asks.empty()) {
                std::cout << "[BINANCE " << exchange_type << " ORDERBOOK] " << symbol 
                          << " - Best Bid: " << ob.bids[0].first << " (" << ob.bids[0].second << "), "
                          << "Best Ask: " << ob.asks[0].first << " (" << ob.asks[0].second << ")" << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cout << "[BINANCE ERROR] Exception in orderbook handler for " << symbol << ": " << e.what() << std::endl;
    }
}

void handle_binance_trade(const std::string& payload, const std::string& symbol) {
    try {
        auto j = nlohmann::json::parse(payload);
        const auto& data = j.contains("data") ? j["data"] : j;
        // Check for nulls before parsing
        if (!data.contains("p") || data["p"].is_null() || !data.contains("q") || data["q"].is_null() ||
            !data.contains("T") || data["T"].is_null() || !data.contains("m") || data["m"].is_null()) {
            return;
        }
        Trade t;
        t.price = std::stod(data["p"].get<std::string>());
        t.qty = std::stod(data["q"].get<std::string>());
        t.is_sell = data["m"].get<bool>();
        t.time = data["T"].get<uint64_t>();
        
        // Print real-time trade data
        std::string trade_type = (symbol.find("_") != std::string::npos) ? "FUTURES" : "SPOT";
        std::cout << "[BINANCE " << trade_type << " TRADE] " << symbol << " - Price: " << t.price 
                  << ", Qty: " << t.qty << ", Side: " << (t.is_sell ? "SELL" : "BUY") 
                  << ", Time: " << t.time << std::endl;
        
        std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
        Engine::instance().trades["binance:" + symbol] = t;
    } catch (const std::exception& e) {
        std::cout << "[BINANCE ERROR] Exception in trade handler for " << symbol << ": " << e.what() << std::endl;
    }
}

void handle_binance_ticker(const std::string& payload, const std::string& symbol) {
    try {
        auto j = nlohmann::json::parse(payload);
        const auto& data = j.contains("data") ? j["data"] : j;
        // Check for nulls before parsing
        if (!data.contains("c") || data["c"].is_null() || !data.contains("v") || data["v"].is_null() ||
            !data.contains("h") || data["h"].is_null() || !data.contains("l") || data["l"].is_null() ||
            !data.contains("o") || data["o"].is_null()) {
            return;
        }
        Ticker t;
        t.last = std::stod(data["c"].get<std::string>());
        t.volume = std::stod(data["v"].get<std::string>());
        t.high = std::stod(data["h"].get<std::string>());
        t.low = std::stod(data["l"].get<std::string>());
        t.change_24h = std::stod(data["o"].get<std::string>());
        std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
        Engine::instance().tickers["binance:" + symbol] = t;
        
        // Update arbitrage engine with latest price
        ArbitrageEngine::instance().update_price("BINANCE", symbol, t.last);
    } catch (const std::exception& e) {
        std::cout << "[BINANCE ERROR] Exception in ticker handler for " << symbol << ": " << e.what() << std::endl;
    }
}

void handle_binance_mark_funding(const std::string& payload, const std::string& symbol) {
    std::cout << "[BINANCE HANDLER DEBUG] handle_binance_mark_funding called for symbol: " << symbol << std::endl;
    try {
        auto j = nlohmann::json::parse(payload);
        const auto& data = j.contains("data") ? j["data"] : j;
        // Check for nulls before parsing
        if (!data.contains("p") || data["p"].is_null()) {
            return;
        }
        MarkFunding mf;
        mf.mark_price = std::stod(data["p"].get<std::string>());
        
        // Try to get real funding rate from data
        if (data.contains("r") && !data["r"].is_null()) {
            mf.funding_rate = std::stod(data["r"].get<std::string>());
        } else if (data.contains("fundingRate") && !data["fundingRate"].is_null()) {
            mf.funding_rate = std::stod(data["fundingRate"].get<std::string>());
        } else {
            // Fallback to fixed rate only if no real data available
            mf.funding_rate = 0.0001; // 0.01% per 8-hour period
        }
        
        // Try to get index price
        if (data.contains("i") && !data["i"].is_null()) {
            mf.index_price = std::stod(data["i"].get<std::string>());
        } else if (data.contains("indexPrice") && !data["indexPrice"].is_null()) {
            mf.index_price = std::stod(data["indexPrice"].get<std::string>());
        }
        
        if (data.contains("T") && !data["T"].is_null()) {
            mf.next_funding_time = data["T"].get<uint64_t>();
        }
        std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
        Engine::instance().mark_fundings["binance:" + symbol] = mf;
        
        // Print mark/funding data
        std::cout << "[BINANCE FUTURES MARK/FUNDING] " << symbol 
                  << " - Mark: " << mf.mark_price 
                  << ", Index: " << mf.index_price
                  << ", Funding: " << (mf.funding_rate * 100) << "%" << std::endl;

        // After updating Engine::instance().mark_fundings[...]
        if (symbol == "btcusdt" || symbol == "ethusdt") {
            std::cout << "[BINANCE FUNDING DEBUG] Stored funding rate for " << symbol << ": " << std::fixed << std::setprecision(8) << (mf.funding_rate * 100) << "% (raw: " << std::fixed << std::setprecision(8) << mf.funding_rate << ")" << std::endl;
        }
    } catch (const std::exception& e) {
        std::cout << "[BINANCE ERROR] Exception in mark/funding handler for " << symbol << ": " << e.what() << std::endl;
    }
} 