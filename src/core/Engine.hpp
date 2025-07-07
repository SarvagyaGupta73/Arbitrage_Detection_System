#pragma once
#include <map>
#include <string>
#include <mutex>
#include <iostream>
#include "data/OrderBook.hpp"
#include "data/Trade.hpp"
#include "data/Ticker.hpp"
#include "data/MarkFunding.hpp"
#include "core/ArbitrageEngine.hpp"  // For OptionsContract structure
#include <atomic>
#include <chrono>

class Engine {
public:
    static Engine& instance();
    // Data storage
    std::map<std::string, OrderBook> orderbooks;
    std::map<std::string, Trade> trades;
    std::map<std::string, Ticker> tickers;
    std::map<std::string, MarkFunding> mark_fundings;
    std::map<std::string, double> index_prices;
    std::map<std::string, OptionsContract> options_data;  // Real-time options data
    std::mutex data_mutex;
    
    // Performance metrics
    std::atomic<uint64_t> market_update_count{0};
    std::atomic<uint64_t> last_logged_update_count{0};
    std::atomic<uint64_t> total_latency_ns{0};
    std::atomic<uint64_t> latency_sample_count{0};
    std::chrono::steady_clock::time_point last_throughput_log = std::chrono::steady_clock::now();
    void log_throughput_and_latency();
    void record_latency(uint64_t latency_ns);
    void reset_metrics();
    
    // Data verification method
    void printDataStatus() {
        std::lock_guard<std::mutex> lock(data_mutex);
        std::cout << "\n=== DATA STORAGE STATUS ===" << std::endl;
        std::cout << "OrderBooks: " << orderbooks.size() << " entries" << std::endl;
        for (const auto& [key, ob] : orderbooks) {
            std::cout << "  " << key << ": " << ob.bids.size() << " bids, " << ob.asks.size() << " asks";
            if (!ob.bids.empty() && !ob.asks.empty()) {
                std::cout << " (Best: " << ob.bids[0].first << "/" << ob.asks[0].first << ")";
            }
            std::cout << std::endl;
        }
        
        std::cout << "Trades: " << trades.size() << " entries" << std::endl;
        for (const auto& [key, trade] : trades) {
            std::cout << "  " << key << ": " << trade.price << " @ " << trade.qty << " (" << (trade.is_sell ? "SELL" : "BUY") << ")" << std::endl;
        }
        
        std::cout << "Tickers: " << tickers.size() << " entries" << std::endl;
        for (const auto& [key, ticker] : tickers) {
            std::cout << "  " << key << ": " << ticker.last << " (24h: " << ticker.change_24h << ")" << std::endl;
        }
        
        std::cout << "Mark/Funding: " << mark_fundings.size() << " entries" << std::endl;
        for (const auto& [key, mf] : mark_fundings) {
            std::cout << "  " << key << ": Mark=" << mf.mark_price << ", Index=" << mf.index_price << ", Funding=" << mf.funding_rate << std::endl;
        }
        
        std::cout << "Index Prices: " << index_prices.size() << " entries" << std::endl;
        for (const auto& [key, price] : index_prices) {
            std::cout << "  " << key << ": " << price << std::endl;
        }
        
        std::cout << "Options Data: " << options_data.size() << " entries" << std::endl;
        for (const auto& [key, option] : options_data) {
            std::cout << "  " << key << ": " << option.symbol << " " << (option.is_call ? "CALL" : "PUT")
                      << " @ $" << option.strike_price << " (IV: " << (option.implied_volatility * 100) << "%)" << std::endl;
        }
        std::cout << "==========================\n" << std::endl;
    }
    
private:
    Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
}; 