#include "OKXHandlers.hpp"
#include "../../core/Engine.hpp"
#include "../../core/ArbitrageEngine.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <algorithm>
#include <mutex>
#include <iomanip>

using json = nlohmann::json;

// OKX Spot Handlers
void handle_okx_orderbook(const std::string& payload, const std::string& symbol) {
    // std::cout << "[OKX HANDLER] Enter handle_okx_orderbook for " << symbol << std::endl;
    try {
        auto j = json::parse(payload);
        // std::cout << "[OKX DEBUG] Orderbook payload for " << symbol << ":\n" << j.dump(2) << std::endl;
        if (!j.contains("arg") || !j.contains("data")) return;
        const auto& data = j["data"];
        if (!data.is_array() || data.empty()) return;
        const auto& obdata = data[0];
        OrderBook ob;
        ob.event_time = obdata.contains("ts") ? std::stoull(obdata["ts"].get<std::string>()) : 0;
        if (obdata.contains("bids") && obdata["bids"].is_array()) {
            int count = 0;
            for (const auto& bid : obdata["bids"]) {
                if (bid.is_array() && bid.size() >= 2)
                    ob.bids.emplace_back(std::stod(bid[0].get<std::string>()), std::stod(bid[1].get<std::string>()));
                if (++count >= 10) break;
            }
        }
        if (obdata.contains("asks") && obdata["asks"].is_array()) {
            int count = 0;
            for (const auto& ask : obdata["asks"]) {
                if (ask.is_array() && ask.size() >= 2)
                    ob.asks.emplace_back(std::stod(ask[0].get<std::string>()), std::stod(ask[1].get<std::string>()));
                if (++count >= 10) break;
            }
        }
        if (!ob.bids.empty() && !ob.asks.empty()) {
            std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
            Engine::instance().orderbooks["okx:" + symbol] = ob;
            std::string data_type = (symbol.find("-swap") != std::string::npos || symbol.find("-25") != std::string::npos) ? "FUTURES" : "SPOT";
            std::cout << "[OKX " << data_type << " ORDERBOOK] " << symbol << " - Best Bid: " << ob.bids[0].first << " (" << ob.bids[0].second << "), Best Ask: " << ob.asks[0].first << " (" << ob.asks[0].second << ")" << std::endl;
        }
    } catch (const std::exception& e) {
        std::cout << "[OKX ERROR] Exception in handle_okx_orderbook for " << symbol << ": " << e.what() << std::endl;
    } catch (...) {
        std::cout << "[OKX ERROR] Unknown exception in handle_okx_orderbook for " << symbol << std::endl;
    }
}

void handle_okx_trade(const std::string& payload, const std::string& symbol) {
    try {
        auto j = json::parse(payload);
        if (!j.contains("arg") || !j.contains("data") || !j["data"].is_array() || j["data"].empty()) return;
        const auto& tdata = j["data"][0];
        if (!tdata.contains("px") || !tdata.contains("sz") || !tdata.contains("side") || !tdata.contains("ts")) return;
        Trade t;
        t.price = std::stod(tdata["px"].get<std::string>());
        t.qty = std::stod(tdata["sz"].get<std::string>());
        t.is_sell = tdata["side"].get<std::string>() == "sell";
        t.time = std::stoull(tdata["ts"].get<std::string>());
        
        // Print real-time trade data
        std::string trade_type = (symbol.find("-swap") != std::string::npos || symbol.find("-25") != std::string::npos) ? "FUTURES" : "SPOT";
        double contract_value = t.price * t.qty;
        std::cout << "[OKX " << trade_type << " TRADE] " << symbol << " - Price: " << t.price 
                  << ", Qty: " << t.qty << ", Side: " << (t.is_sell ? "SELL" : "BUY") 
                  << ", Contract Value: $" << std::fixed << std::setprecision(2) << contract_value
                  << ", Time: " << t.time << std::endl;
        
        std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
        Engine::instance().trades["okx:" + symbol] = t;
    } catch (const std::exception& e) {
        std::cout << "[OKX ERROR] Exception in handle_okx_trade for " << symbol << ": " << e.what() << std::endl;
    } catch (...) {
        std::cout << "[OKX ERROR] Unknown exception in handle_okx_trade for " << symbol << std::endl;
    }
}

void handle_okx_ticker(const std::string& payload, const std::string& symbol) {
    try {
        auto j = json::parse(payload);
        if (!j.contains("arg") || !j.contains("data") || !j["data"].is_array() || j["data"].empty()) return;
        const auto& tdata = j["data"][0];
        if (!tdata.contains("last") || !tdata.contains("open24h") || !tdata.contains("high24h") || !tdata.contains("low24h") || !tdata.contains("vol24h")) return;
        Ticker t;
        t.last = std::stod(tdata["last"].get<std::string>());
        t.change_24h = std::stod(tdata["open24h"].get<std::string>()); // OKX does not provide 24h % change directly
        t.high = std::stod(tdata["high24h"].get<std::string>());
        t.low = std::stod(tdata["low24h"].get<std::string>());
        t.volume = std::stod(tdata["vol24h"].get<std::string>());
        std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
        Engine::instance().tickers["okx:" + symbol] = t;
        std::string data_type = (symbol.find("-swap") != std::string::npos || symbol.find("-25") != std::string::npos) ? "FUTURES" : "SPOT";
        std::cout << "[OKX " << data_type << " TICKER] " << symbol << " - Last: " << t.last << ", High: " << t.high << ", Low: " << t.low << ", Volume: " << t.volume << std::endl;
        
        // Update arbitrage engine with latest price (only for spot)
        if (symbol.find("-swap") == std::string::npos && symbol.find("-25") == std::string::npos) {
            ArbitrageEngine::instance().update_price("OKX", symbol, t.last);
        }
    } catch (const std::exception& e) {
        std::cout << "[OKX ERROR] Exception in handle_okx_ticker for " << symbol << ": " << e.what() << std::endl;
    } catch (...) {
        std::cout << "[OKX ERROR] Unknown exception in handle_okx_ticker for " << symbol << std::endl;
    }
}

void handle_okx_mark_funding(const std::string& payload, const std::string& symbol) {
    std::cout << "[OKX HANDLER DEBUG] handle_okx_mark_funding called for symbol: " << symbol << std::endl;
    try {
        auto j = json::parse(payload);
        if (!j.contains("arg") || !j.contains("data") || !j["data"].is_array() || j["data"].empty()) return;
        const auto& mdata = j["data"][0];
        
        // Only process funding rates for futures symbols
        bool is_futures = (symbol.find("swap") != std::string::npos || symbol.find("25") != std::string::npos);
        
        MarkFunding mf;
        if (mdata.contains("markPx")) mf.mark_price = std::stod(mdata["markPx"].get<std::string>());
        if (mdata.contains("idxPx")) mf.index_price = std::stod(mdata["idxPx"].get<std::string>());
        
        // Only set funding rate for futures symbols
        if (is_futures && mdata.contains("fundingRate")) {
            mf.funding_rate = std::stod(mdata["fundingRate"].get<std::string>());
        } else if (is_futures) {
            // For futures without funding rate, use default
            mf.funding_rate = 0.0001; // Default 0.01%
        }
        
        if (mdata.contains("fundingTime")) mf.next_funding_time = std::stoull(mdata["fundingTime"].get<std::string>());
        
        std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
        std::string key = "okx:" + symbol;
        Engine::instance().mark_fundings[key] = mf;
        
        // Only print for futures symbols
        if (is_futures) {
            std::cout << "[OKX FUTURES MARK/FUNDING] " << symbol 
                      << " - Mark: " << mf.mark_price 
                      << ", Index: " << mf.index_price 
                  << ", Funding: " << std::fixed << std::setprecision(8) << (mf.funding_rate * 100) << "% (raw: " << std::fixed << std::setprecision(8) << mf.funding_rate << ")" 
                  << " - Stored with key: " << key << std::endl;
        }
    } catch (const std::exception& e) {
        std::cout << "[OKX ERROR] Exception in handle_okx_mark_funding for " << symbol << ": " << e.what() << std::endl;
    } catch (...) {
        std::cout << "[OKX ERROR] Unknown exception in handle_okx_mark_funding for " << symbol << std::endl;
    }
}

void handle_okx_index_price(const std::string& payload, const std::string& symbol) {
    try {
        auto j = json::parse(payload);
        if (!j.contains("arg") || !j.contains("data") || !j["data"].is_array() || j["data"].empty()) return;
        const auto& idata = j["data"][0];
        if (!idata.contains("idxPx")) return;
        double idx = std::stod(idata["idxPx"].get<std::string>());
        std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
        Engine::instance().index_prices["okx:" + symbol] = idx;
    } catch (const std::exception& e) {
        std::cout << "[OKX ERROR] Exception in handle_okx_index_price for " << symbol << ": " << e.what() << std::endl;
    } catch (...) {
        std::cout << "[OKX ERROR] Unknown exception in handle_okx_index_price for " << symbol << std::endl;
    }
    // std::cout << "[OKX HANDLER] Exit handle_okx_index_price for " << symbol << std::endl;
} 