#pragma once
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <chrono>
#include <iostream>

struct ArbitrageOpportunity {
    std::string symbol;           // e.g., "BTCUSDT"
    std::string buy_exchange;     // e.g., "OKX"
    std::string sell_exchange;    // e.g., "Bybit"
    double buy_price;             // e.g., 49950.0
    double sell_price;            // e.g., 50100.0
    double spread_percentage;     // e.g., 0.3%
    double potential_profit;      // e.g., 150.0
    double timestamp;
    
    // Constructor
    ArbitrageOpportunity(const std::string& sym, const std::string& buy_ex, const std::string& sell_ex, 
                        double buy_p, double sell_p, double spread, double profit)
        : symbol(sym), buy_exchange(buy_ex), sell_exchange(sell_ex), 
          buy_price(buy_p), sell_price(sell_p), spread_percentage(spread), 
          potential_profit(profit), timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count()) {}
};

class ArbitrageEngine {
public:
    static ArbitrageEngine& instance();
    
    // Configuration
    double min_spread_threshold = 0.1; // 0.1% minimum spread for realistic arbitrage
    double trading_fee_percentage = 0.1; // 0.1% trading fee per trade
    double min_profit_threshold = 1.0;  // $1 minimum profit after fees
    
    // Arbitrage detection
    void detect_cross_exchange_arbitrage();
    std::vector<ArbitrageOpportunity> get_arbitrage_opportunities();
    
    // Price tracking
    void update_price(const std::string& exchange, const std::string& symbol, double price);
    double get_price(const std::string& exchange, const std::string& symbol);
    
    // Utility functions
    double calculate_spread_percentage(double buy_price, double sell_price);
    double calculate_profit(double buy_price, double sell_price, double quantity = 1.0);
    bool is_profitable_after_fees(double buy_price, double sell_price);
    
    // Print current opportunities
    void print_arbitrage_opportunities();
    
    // Session tracking and summary
    void print_session_summary();
    void add_to_session_opportunities(const ArbitrageOpportunity& opp);
    
private:
    ArbitrageEngine() = default;
    ArbitrageEngine(const ArbitrageEngine&) = delete;
    ArbitrageEngine& operator=(const ArbitrageEngine&) = delete;
    
    // Price storage: exchange_symbol -> price
    std::map<std::string, double> prices;
    std::mutex prices_mutex;
    
    // Current arbitrage opportunities
    std::vector<ArbitrageOpportunity> opportunities;
    std::mutex opportunities_mutex;
    
    // All opportunities found during the session
    std::vector<ArbitrageOpportunity> session_opportunities;
    std::mutex session_mutex;
    
    // Supported exchanges and symbols
    std::vector<std::string> exchanges = {"BINANCE", "BYBIT", "OKX"};
    std::vector<std::string> symbols = {"btcusdt", "ethusdt"};
}; 