#include "ArbitrageEngine.hpp"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <numeric>

ArbitrageEngine& ArbitrageEngine::instance() {
    static ArbitrageEngine instance;
    return instance;
}

void ArbitrageEngine::update_price(const std::string& exchange, const std::string& symbol, double price) {
    std::lock_guard<std::mutex> lock(prices_mutex);
    std::string key = exchange + "_" + symbol;
    prices[key] = price;
    std::cout << "[PRICE UPDATE] " << key << " = $" << price << std::endl;
}

double ArbitrageEngine::get_price(const std::string& exchange, const std::string& symbol) {
    std::lock_guard<std::mutex> lock(prices_mutex);
    std::string key = exchange + "_" + symbol;
    auto it = prices.find(key);
    return (it != prices.end()) ? it->second : 0.0;
}

double ArbitrageEngine::calculate_spread_percentage(double buy_price, double sell_price) {
    if (buy_price <= 0 || sell_price <= 0) return 0.0;
    return ((sell_price - buy_price) / buy_price) * 100.0;
}

double ArbitrageEngine::calculate_profit(double buy_price, double sell_price, double quantity) {
    if (buy_price <= 0 || sell_price <= 0) return 0.0;
    return (sell_price - buy_price) * quantity;
}

bool ArbitrageEngine::is_profitable_after_fees(double buy_price, double sell_price) {
    if (buy_price <= 0 || sell_price <= 0) return false;
    
    // Calculate total fees (buy + sell)
    double buy_fee = buy_price * (trading_fee_percentage / 100.0);
    double sell_fee = sell_price * (trading_fee_percentage / 100.0);
    double total_fees = buy_fee + sell_fee;
    
    // Calculate gross profit
    double gross_profit = sell_price - buy_price;
    
    // Net profit after fees
    double net_profit = gross_profit - total_fees;
    
    return net_profit >= min_profit_threshold;
}

void ArbitrageEngine::add_to_session_opportunities(const ArbitrageOpportunity& opp) {
    std::lock_guard<std::mutex> lock(session_mutex);
    session_opportunities.push_back(opp);
}

void ArbitrageEngine::detect_cross_exchange_arbitrage() {
    std::lock_guard<std::mutex> lock(opportunities_mutex);
    // Do NOT clear opportunities here; accumulate for session summary
    // opportunities.clear();
    
    // Debug: Show all stored prices
    std::cout << "[ARBITRAGE DEBUG] All stored prices:" << std::endl;
    {
        std::lock_guard<std::mutex> lock(prices_mutex);
        for (const auto& [key, price] : prices) {
            std::cout << "  " << key << " = $" << price << std::endl;
        }
    }
    
    for (const auto& symbol : symbols) {
        std::vector<std::pair<std::string, double>> exchange_prices;
        
        // Collect all available prices for this symbol
        for (const auto& exchange : exchanges) {
            double price = get_price(exchange, symbol);
            if (price > 0) {
                exchange_prices.push_back({exchange, price});
            }
        }
        
        // Need at least 2 exchanges to find arbitrage
        if (exchange_prices.size() < 2) continue;
        
        // Debug: Print all prices for this symbol
        std::cout << "[ARBITRAGE DEBUG] " << symbol << " prices: ";
        for (const auto& ep : exchange_prices) {
            std::cout << ep.first << "=$" << ep.second << " ";
        }
        std::cout << std::endl;
        
        // Debug: Show spread calculations
        std::cout << "[ARBITRAGE DEBUG] Checking spreads for " << symbol << ":" << std::endl;
        
        // Compare all pairs
        for (size_t i = 0; i < exchange_prices.size(); ++i) {
            for (size_t j = 0; j < exchange_prices.size(); ++j) {
                if (i == j) continue;
                const auto& buy = exchange_prices[i];
                const auto& sell = exchange_prices[j];
                double spread = calculate_spread_percentage(buy.second, sell.second);
                double profit = calculate_profit(buy.second, sell.second);
                std::cout << "[ARBITRAGE DEBUG] " << symbol << ": " << buy.first << "($" << buy.second << ") -> " << sell.first << "($" << sell.second << ") = " << spread << "% spread, profit: $" << profit << " (thresholds: spread>=" << min_spread_threshold << "%, profit>=$" << min_profit_threshold << ")" << std::endl;
                if (spread >= min_spread_threshold && profit >= min_profit_threshold) {
                    ArbitrageOpportunity opp(symbol, buy.first, sell.first, buy.second, sell.second, spread, profit);
                    opportunities.push_back(opp);
                    add_to_session_opportunities(opp); // Add to session tracking
                    std::cout << "[ARBITRAGE FOUND] " << symbol << ": " << buy.first << "($" << buy.second << ") -> " << sell.first << "($" << sell.second << ") = " << spread << "% spread, profit: $" << profit << std::endl;
                }
            }
        }
    }
}

std::vector<ArbitrageOpportunity> ArbitrageEngine::get_arbitrage_opportunities() {
    std::lock_guard<std::mutex> lock(opportunities_mutex);
    return opportunities;
}

void ArbitrageEngine::print_arbitrage_opportunities() {
    std::lock_guard<std::mutex> lock(opportunities_mutex);
    
    if (opportunities.empty()) {
        std::cout << "[ARBITRAGE] No profitable opportunities found" << std::endl;
        return;
    }
    
    std::cout << "\n=== ARBITRAGE OPPORTUNITIES ===" << std::endl;
    for (const auto& opp : opportunities) {
        std::cout << "Symbol: " << opp.symbol << std::endl;
        std::cout << "  Buy:  " << opp.buy_exchange << " @ $" << std::fixed << std::setprecision(2) << opp.buy_price << std::endl;
        std::cout << "  Sell: " << opp.sell_exchange << " @ $" << std::fixed << std::setprecision(2) << opp.sell_price << std::endl;
        std::cout << "  Spread: " << std::fixed << std::setprecision(3) << opp.spread_percentage << "%" << std::endl;
        std::cout << "  Profit: $" << std::fixed << std::setprecision(2) << opp.potential_profit << std::endl;
        std::cout << "  Timestamp: " << opp.timestamp << std::endl;
        std::cout << "---" << std::endl;
    }
    std::cout << "===============================\n" << std::endl;
}

void ArbitrageEngine::print_session_summary() {
    std::lock_guard<std::mutex> lock(session_mutex);
    
    std::cout << "\n" << std::string(80, '=') << std::endl;
    std::cout << "                    ARBITRAGE SESSION SUMMARY" << std::endl;
    std::cout << std::string(80, '=') << std::endl;
    
    if (session_opportunities.empty()) {
        std::cout << "No arbitrage opportunities were detected during this session." << std::endl;
        std::cout << std::string(80, '=') << std::endl;
        return;
    }
    
    // Calculate statistics
    size_t total_opportunities = session_opportunities.size();
    double total_profit = std::accumulate(session_opportunities.begin(), session_opportunities.end(), 
                                        0.0, [](double sum, const ArbitrageOpportunity& opp) { 
                                            return sum + opp.potential_profit; 
                                        });
    double avg_profit = total_profit / total_opportunities;
    double max_profit = std::max_element(session_opportunities.begin(), session_opportunities.end(),
                                       [](const ArbitrageOpportunity& a, const ArbitrageOpportunity& b) {
                                           return a.potential_profit < b.potential_profit;
                                       })->potential_profit;
    
    // Count by symbol
    std::map<std::string, size_t> symbol_counts;
    for (const auto& opp : session_opportunities) {
        symbol_counts[opp.symbol]++;
    }
    
    // Count by exchange pair
    std::map<std::string, size_t> exchange_pair_counts;
    for (const auto& opp : session_opportunities) {
        std::string pair = opp.buy_exchange + "->" + opp.sell_exchange;
        exchange_pair_counts[pair]++;
    }
    
    // Print summary statistics
    std::cout << "Total Arbitrage Opportunities Found: " << total_opportunities << std::endl;
    std::cout << "Total Potential Profit: $" << std::fixed << std::setprecision(2) << total_profit << std::endl;
    std::cout << "Average Profit per Opportunity: $" << std::fixed << std::setprecision(2) << avg_profit << std::endl;
    std::cout << "Maximum Single Opportunity Profit: $" << std::fixed << std::setprecision(2) << max_profit << std::endl;
    
    std::cout << "\nOpportunities by Symbol:" << std::endl;
    for (const auto& [symbol, count] : symbol_counts) {
        std::cout << "  " << symbol << ": " << count << " opportunities" << std::endl;
    }
    
    std::cout << "\nOpportunities by Exchange Pair:" << std::endl;
    for (const auto& [pair, count] : exchange_pair_counts) {
        std::cout << "  " << pair << ": " << count << " opportunities" << std::endl;
    }
    
    std::cout << "\nDetailed Opportunity List:" << std::endl;
    std::cout << std::string(80, '-') << std::endl;
    for (size_t i = 0; i < session_opportunities.size(); ++i) {
        const auto& opp = session_opportunities[i];
        std::cout << "#" << (i + 1) << " | " << opp.symbol << " | " 
                  << opp.buy_exchange << " @ $" << std::fixed << std::setprecision(2) << opp.buy_price
                  << " -> " << opp.sell_exchange << " @ $" << std::fixed << std::setprecision(2) << opp.sell_price
                  << " | Spread: " << std::fixed << std::setprecision(3) << opp.spread_percentage << "%"
                  << " | Profit: $" << std::fixed << std::setprecision(2) << opp.potential_profit << std::endl;
    }
    
    std::cout << std::string(80, '=') << std::endl;
} 