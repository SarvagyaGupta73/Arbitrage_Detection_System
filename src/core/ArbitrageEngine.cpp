#include "ArbitrageEngine.hpp"
#include "Engine.hpp"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <numeric>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <thread>
#include <chrono>

// External global shutdown flag
extern std::atomic<bool> g_shutdown_requested;

ArbitrageEngine& ArbitrageEngine::instance() {
    static ArbitrageEngine instance;
    return instance;
}

void ArbitrageEngine::update_price(const std::string& exchange, const std::string& symbol, double price) {
    auto start = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(prices_mutex);
    std::string key = exchange + ":" + symbol;
    prices[key] = price;
    // Update rolling price history
    {
        std::lock_guard<std::mutex> hist_lock(price_history_mutex);
        auto& hist = price_history[key];
        hist.push_back(price);
        if (hist.size() > MAX_HISTORY_SIZE) {
            hist.pop_front();
        }
    }
    auto end = std::chrono::steady_clock::now();
    Engine::instance().market_update_count++;
    Engine::instance().record_latency(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
}

double ArbitrageEngine::get_price(const std::string& exchange, const std::string& symbol) {
    std::lock_guard<std::mutex> lock(prices_mutex);
    std::string key = exchange + ":" + symbol;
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
    
    // Calculate total transaction costs
    double buy_fee = buy_price * (trading_fee_percentage / 100.0);
    double sell_fee = sell_price * (trading_fee_percentage / 100.0);
    double buy_slippage = buy_price * (slippage_percentage / 100.0);
    double sell_slippage = sell_price * (slippage_percentage / 100.0);
    double total_costs = buy_fee + sell_fee + buy_slippage + sell_slippage;
    
    // Calculate gross profit
    double gross_profit = sell_price - buy_price;
    
    // Net profit after all costs
    double net_profit = gross_profit - total_costs;
    
    return net_profit >= min_profit_threshold;
}

// Statistical arbitrage helper functions
double ArbitrageEngine::calculate_mean(const std::deque<double>& prices) {
    if (prices.empty()) return 0.0;
    double sum = std::accumulate(prices.begin(), prices.end(), 0.0);
    return sum / prices.size();
}

double ArbitrageEngine::calculate_stddev(const std::deque<double>& prices, double mean) {
    if (prices.size() < 2) return 0.0;
    double variance = 0.0;
    for (double price : prices) {
        variance += (price - mean) * (price - mean);
    }
    variance /= prices.size();
    return std::sqrt(variance);
}

double ArbitrageEngine::calculate_zscore(double current_price, double mean, double stddev) {
    if (stddev == 0.0) return 0.0;
    return (current_price - mean) / stddev;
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
    
    // Print additional arbitrage summaries
    print_triangular_arbitrage_summary();
    print_cross_asset_arbitrage_summary();
    print_synthetic_asset_arbitrage_summary();
    print_price_correlation_arbitrage_summary();
    print_synthetic_vs_real_arbitrage_summary();
    
    std::cout << std::string(80, '=') << std::endl;
}



// Statistical Arbitrage Detection
void ArbitrageEngine::detect_statistical_arbitrage() {
    std::cout << "[STATISTICAL ARBITRAGE] Starting detection..." << std::endl;
    
    std::lock_guard<std::mutex> hist_lock(price_history_mutex);
    
    if (price_history.empty()) {
        std::cout << "[STATISTICAL ARBITRAGE] No price history available yet" << std::endl;
        return;
    }
    
    std::cout << "[STATISTICAL ARBITRAGE] Analyzing " << price_history.size() << " price series..." << std::endl;
    
    const double Z_SCORE_THRESHOLD = 0.00001; // Detect when price deviates >0.00001 standard deviations (extremely sensitive)
    const size_t MIN_HISTORY_SIZE = 5;   // Need at least 5 prices for reliable statistics (lowered from 10)
    const bool BYPASS_TRANSACTION_COSTS = true; // For testing - bypass transaction costs
    
    for (const auto& [key, prices] : price_history) {
        if (prices.size() < MIN_HISTORY_SIZE) {
            std::cout << "[STATISTICAL ARBITRAGE] Skipping " << key << " - only " << prices.size() << " prices (need " << MIN_HISTORY_SIZE << ")" << std::endl;
            continue; // Not enough data for reliable statistics
        }
        
        double current_price = prices.back();
        double mean = calculate_mean(prices);
        double stddev = calculate_stddev(prices, mean);
        double zscore = calculate_zscore(current_price, mean, stddev);
        
        std::cout << "[STATISTICAL ARBITRAGE] " << key 
                  << " | Current: $" << current_price 
                  << " | Mean: $" << mean 
                  << " | StdDev: $" << stddev 
                  << " | Z-Score: " << zscore 
                  << " | Threshold: " << Z_SCORE_THRESHOLD 
                  << " | Abs(Z): " << std::abs(zscore) << std::endl;
        
        if (std::abs(zscore) > Z_SCORE_THRESHOLD) {
            std::cout << "  *** STATISTICAL ARBITRAGE OPPORTUNITY DETECTED! ***" << std::endl;
            
            std::string signal_type = (zscore > 0) ? "OVERBOUGHT" : "OVERSOLD";
            std::string strategy = (zscore > 0) ? "SHORT" : "LONG";
            
            std::cout << "  [SIGNAL] " << signal_type << " (Z-Score: " << zscore << ")" << std::endl;
            std::cout << "  [STRATEGY] " << strategy << " " << key << " (mean reversion expected)" << std::endl;
            
            // Calculate expected profit based on mean reversion
            double expected_reversion = std::abs(current_price - mean);
            double profit_percentage = (expected_reversion / current_price) * 100.0;
            double notional_value = 100000; // $100k position
            double gross_profit = (profit_percentage / 100.0) * notional_value;
            
            // Calculate transaction costs - FIXED: Calculate fees on actual position size
            double position_size = notional_value / current_price; // How many units we're trading
            double buy_fee = BYPASS_TRANSACTION_COSTS ? 0.0 : notional_value * (trading_fee_percentage / 100.0); // Fee on $100k position
            double sell_fee = BYPASS_TRANSACTION_COSTS ? 0.0 : notional_value * (trading_fee_percentage / 100.0); // Fee on $100k position
            double buy_slippage = BYPASS_TRANSACTION_COSTS ? 0.0 : notional_value * (slippage_percentage / 100.0); // Slippage on $100k position
            double sell_slippage = BYPASS_TRANSACTION_COSTS ? 0.0 : notional_value * (slippage_percentage / 100.0); // Slippage on $100k position
            double total_costs = buy_fee + sell_fee + buy_slippage + sell_slippage;
            
            // Calculate net profit after all costs
            double net_profit = gross_profit - total_costs;
            
            std::cout << "  [EXPECTED REVERSION] $" << expected_reversion << " (" << profit_percentage << "%)" << std::endl;
            std::cout << "  [GROSS PROFIT] $" << gross_profit << std::endl;
            std::cout << "  [TRANSACTION COSTS]:" << std::endl;
            std::cout << "    Buy Fee: $" << buy_fee << std::endl;
            std::cout << "    Sell Fee: $" << sell_fee << std::endl;
            std::cout << "    Buy Slippage: $" << buy_slippage << std::endl;
            std::cout << "    Sell Slippage: $" << sell_slippage << std::endl;
            std::cout << "    Total Costs: $" << total_costs << std::endl;
            std::cout << "  [NET PROFIT] $" << net_profit << std::endl;
            
            // Only detect opportunities that are profitable after all costs
            if (net_profit >= min_profit_threshold) {
                // Create arbitrage opportunity
                ArbitrageOpportunity opp(
                    key + "-STAT-ARB",
                    strategy + "-" + key,
                    "MEAN-REVERSION",
                    current_price,
                    mean,
                    profit_percentage,
                    net_profit  // Use net profit instead of gross profit
                );
                
                opportunities.push_back(opp);
                add_to_session_opportunities(opp);
                
                std::cout << "  [ARBITRAGE] Created opportunity: " << opp.symbol 
                          << " | Action: " << opp.buy_exchange 
                          << " | Z-Score: " << zscore
                          << " | Net Profit: $" << opp.potential_profit << std::endl;
            } else {
                std::cout << "  [REJECTED] Opportunity not profitable after costs (Net: $" << net_profit << " < Threshold: $" << min_profit_threshold << ")" << std::endl;
            }
        }
    }
    
    if (opportunities.empty()) {
        std::cout << "[STATISTICAL ARBITRAGE] No statistical arbitrage opportunities found above Z-score threshold " << Z_SCORE_THRESHOLD << std::endl;
    } else {
        std::cout << "[STATISTICAL ARBITRAGE] Found " << opportunities.size() << " statistical arbitrage opportunities!" << std::endl;
    }
}

// Funding Rate Arbitrage Detection
void ArbitrageEngine::detect_funding_rate_arbitrage() {
    std::cout << "[FUNDING RATE ARBITRAGE] Starting detection..." << std::endl;
    
    // Get funding rate data directly from Engine
    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock(engine.data_mutex);
    
    if (engine.mark_fundings.empty()) {
        std::cout << "[FUNDING RATE ARBITRAGE] WARNING: No funding rate data received from exchanges yet" << std::endl;
        return;
    }
    
    std::cout << "[FUNDING RATE ARBITRAGE] Analyzing " << engine.mark_fundings.size() << " funding rate instruments..." << std::endl;
    
    // Print all mark_fundings keys for debugging
    std::cout << "\n[DEBUG] All mark_fundings keys:" << std::endl;
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::cout << "  " << key << " - Funding: " << std::fixed << std::setprecision(8) << (mf.funding_rate * 100) << "% (raw: " << std::fixed << std::setprecision(8) << mf.funding_rate << "), Mark: " << mf.mark_price << ", Index: " << mf.index_price << std::endl;
    }
    // Separate spot and futures data
    std::map<std::string, double> spot_prices;  // symbol -> price
    struct PerpFunding {
        std::string exchange;
        std::string contract;
        double funding_rate;
    };
    std::map<std::string, std::vector<PerpFunding>> perp_funding_rates; // symbol -> [PerpFunding]
    // Process all data to separate spot and futures
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::string key_lc = key;
        std::transform(key_lc.begin(), key_lc.end(), key_lc.begin(), ::tolower);
        std::string symbol;
        if (key_lc.find("btc") != std::string::npos) {
            symbol = "BTC";
        } else if (key_lc.find("eth") != std::string::npos) {
            symbol = "ETH";
        } else {
            continue;
        }
        std::string exchange;
        if (key_lc.find("binance") != std::string::npos) {
            exchange = "BINANCE";
        } else if (key_lc.find("bybit") != std::string::npos) {
            exchange = "BYBIT";
        } else if (key_lc.find("okx") != std::string::npos) {
            exchange = "OKX";
        } else {
            exchange = "UNKNOWN";
        }
        // Identify perpetual contracts robustly
        bool is_perp = false;
        if (exchange == "BINANCE" && key_lc == "binance:btcusdt") is_perp = (symbol == "BTC");
        else if (exchange == "BINANCE" && key_lc == "binance:ethusdt") is_perp = (symbol == "ETH");
        else if (exchange == "BYBIT" && key_lc.find("perp") != std::string::npos) is_perp = true;
        else if (exchange == "OKX" && key_lc.find("swap") != std::string::npos && key_lc.find(symbol == "BTC" ? "btc" : "eth") != std::string::npos) is_perp = true;
        
        if (is_perp) {
            std::cout << "[DEBUG] Found perpetual contract: " << key << " (exchange: " << exchange << ", symbol: " << symbol << ")" << std::endl;
            std::cout << "[DEBUG] Funding rate: " << std::fixed << std::setprecision(8) << mf.funding_rate << " (raw value)" << std::endl;
            if (mf.funding_rate != 0.0) {
                std::cout << "[DEBUG] Adding to perp_funding_rates for " << symbol << std::endl;
                perp_funding_rates[symbol].push_back({exchange, key, mf.funding_rate});
            } else {
                std::cout << "[DEBUG] Funding rate is 0.0, skipping" << std::endl;
            }
        }
        // Spot price (use mark price as spot price)
        if (!is_perp && mf.funding_rate == 0.0) {
            spot_prices[symbol] = mf.mark_price;
        }
    }
    // Also get spot prices from orderbooks if available
    for (const auto& [key, ob] : engine.orderbooks) {
        std::string symbol;
        std::string exchange_name = "UNKNOWN";
        if (key.find("btcusdt") != std::string::npos || key.find("BTC") != std::string::npos) {
            symbol = "BTC";
        } else if (key.find("ethusdt") != std::string::npos || key.find("ETH") != std::string::npos) {
            symbol = "ETH";
        } else {
            continue;
        }
        // Extract exchange name from key (case-insensitive)
        std::string key_lower = key;
        std::transform(key_lower.begin(), key_lower.end(), key_lower.begin(), ::tolower);
        if (key_lower.find("binance") != std::string::npos) {
            exchange_name = "BINANCE";
        } else if (key_lower.find("bybit") != std::string::npos) {
            exchange_name = "BYBIT";
        } else if (key_lower.find("okx") != std::string::npos) {
            exchange_name = "OKX";
        }
        if (!ob.bids.empty() && !ob.asks.empty()) {
            double mid_price = (ob.bids[0].first + ob.asks[0].first) / 2.0;
            spot_prices[symbol] = mid_price;
        }
    }
    std::cout << "\n[FUNDING RATE ARBITRAGE] Available data:" << std::endl;
    for (const auto& [symbol, price] : spot_prices) {
        std::cout << "  " << symbol << " Spot Price: $" << price << std::endl;
    }
    for (const auto& [symbol, rates] : perp_funding_rates) {
        std::cout << "  " << symbol << " Perpetual Funding Rates:" << std::endl;
        for (const auto& pf : rates) {
            std::cout << "    " << pf.exchange << " (" << pf.contract << "): " << std::fixed << std::setprecision(8) << (pf.funding_rate * 100) << "% (raw: " << std::fixed << std::setprecision(8) << pf.funding_rate << ")" << std::endl;
        }
    }
    // Implement proper funding rate arbitrage strategy
    // Strategy: Long Spot + Short Perpetual Futures = Receive funding payments
    const double MIN_FUNDING_RATE = 0.000001; // 0.0001% minimum funding rate to consider (very low threshold)
    for (const auto& [symbol, spot_price] : spot_prices) {
        if (perp_funding_rates.find(symbol) == perp_funding_rates.end()) {
            continue; // No perp data for this symbol
        }
        std::cout << "\n[FUNDING RATE ARBITRAGE] Analyzing " << symbol << " (Spot: $" << spot_price << "):" << std::endl;
        for (const auto& pf : perp_funding_rates[symbol]) {
            if (std::abs(pf.funding_rate) > MIN_FUNDING_RATE) {
                std::cout << "  *** FUNDING RATE ARBITRAGE OPPORTUNITY DETECTED! ***" << std::endl;
                std::string spot_exchange = "SPOT";
                std::string futures_exchange = pf.exchange;
                double funding_rate_pct = pf.funding_rate * 100;
                double notional_value = 100000;
                double profit_per_funding_period = (std::abs(funding_rate_pct) / 100.0) * notional_value;
                double daily_profit = profit_per_funding_period * 3;
                double annual_profit = daily_profit * 365;
                std::cout << "  [STRATEGY] Long " << symbol << " Spot + Short " << symbol << " Perpetual on " << futures_exchange << std::endl;
                std::cout << "  [FUNDING RATE] " << std::fixed << std::setprecision(8) << (funding_rate_pct >= 0 ? "+" : "") << funding_rate_pct << "%" << std::endl;
                std::cout << "  [PROFIT] Per funding period: $" << profit_per_funding_period << std::endl;
                std::cout << "  [PROFIT] Daily: $" << daily_profit << std::endl;
                std::cout << "  [PROFIT] Annual: $" << annual_profit << std::endl;
                ArbitrageOpportunity opp(
                    symbol + "-FUNDING-RATE-ARB",
                    spot_exchange + "-LONG",
                    futures_exchange + "-SHORT",
                    spot_price,
                    spot_price,
                    std::abs(funding_rate_pct),
                    daily_profit
                );
                opportunities.push_back(opp);
                add_to_session_opportunities(opp);
                std::cout << "  [ARBITRAGE] Created opportunity: " << opp.symbol 
                          << " | Long: " << opp.buy_exchange 
                          << " | Short: " << opp.sell_exchange
                                                     << " | Funding Rate: " << std::fixed << std::setprecision(8) << (funding_rate_pct >= 0 ? "+" : "") << funding_rate_pct << "%"
                          << " | Daily Profit: $" << opp.potential_profit << std::endl;
            }
        }
    }
    if (opportunities.empty()) {
        std::cout << "[FUNDING RATE ARBITRAGE] No funding rate arbitrage opportunities found above " << (MIN_FUNDING_RATE * 100) << "% threshold" << std::endl;
    } else {
        std::cout << "[FUNDING RATE ARBITRAGE] Found " << opportunities.size() << " funding rate arbitrage opportunities!" << std::endl;
    }
}

// Basis Arbitrage Detection (Spot vs Futures)
void ArbitrageEngine::detect_basis_arbitrage() {
    std::cout << "[BASIS ARBITRAGE] Starting detection..." << std::endl;
    
    // Get real market data from Engine
    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock(engine.data_mutex);
    
    if (engine.mark_fundings.empty()) {
        std::cout << "[BASIS ARBITRAGE] WARNING: No market data received from exchanges yet" << std::endl;
        return;
    }
    
    std::cout << "[BASIS ARBITRAGE] Analyzing " << engine.mark_fundings.size() << " instruments for basis arbitrage..." << std::endl;
    
    // Separate spot and futures data with exchange information (local to this function)
    std::map<std::string, std::pair<std::string, double>> spot_prices;  // symbol -> (exchange, price)
    std::map<std::string, std::pair<std::string, double>> futures_prices; // symbol -> (exchange, price)
    
    // Process all data to separate spot and futures
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::string symbol;
        bool is_perp = false;
        
        // Extract symbol and determine if it's perpetual
        if (key.find("btcusdt") != std::string::npos || key.find("BTC") != std::string::npos) {
            symbol = "BTC";
            is_perp = (key.find("PERP") != std::string::npos || key.find("perp") != std::string::npos);
        } else if (key.find("ethusdt") != std::string::npos || key.find("ETH") != std::string::npos) {
            symbol = "ETH";
            is_perp = (key.find("PERP") != std::string::npos || key.find("perp") != std::string::npos);
        } else {
            continue;
        }
        
        // Extract exchange name from key (case-insensitive)
        std::string exchange_name = "UNKNOWN";
        std::string key_lower = key;
        std::transform(key_lower.begin(), key_lower.end(), key_lower.begin(), ::tolower);
        if (key_lower.find("binance") != std::string::npos) {
            exchange_name = "BINANCE";
        } else if (key_lower.find("bybit") != std::string::npos) {
            exchange_name = "BYBIT";
        } else if (key_lower.find("okx") != std::string::npos) {
            exchange_name = "OKX";
        } else {
            std::cerr << "[BASIS ARBITRAGE WARNING] Could not detect exchange for key: " << key << std::endl;
        }
        
        // Spot price (use mark price as spot price for non-perp instruments)
        if (!is_perp && mf.funding_rate == 0.0) {
            spot_prices[symbol] = {exchange_name, mf.mark_price};
        }
        
        // Futures price (perpetual contracts)
        if (is_perp) {
            futures_prices[symbol] = {exchange_name, mf.mark_price};
        }
    }
    
    // Also get spot prices from orderbooks if available
    for (const auto& [key, ob] : engine.orderbooks) {
        std::string symbol;
        std::string exchange_name = "UNKNOWN";
        if (key.find("btcusdt") != std::string::npos || key.find("BTC") != std::string::npos) {
            symbol = "BTC";
        } else if (key.find("ethusdt") != std::string::npos || key.find("ETH") != std::string::npos) {
            symbol = "ETH";
        } else {
            continue;
        }
        // Extract exchange name from key (case-insensitive)
        std::string key_lower = key;
        std::transform(key_lower.begin(), key_lower.end(), key_lower.begin(), ::tolower);
        if (key_lower.find("binance") != std::string::npos) {
            exchange_name = "BINANCE";
        } else if (key_lower.find("bybit") != std::string::npos) {
            exchange_name = "BYBIT";
        } else if (key_lower.find("okx") != std::string::npos) {
            exchange_name = "OKX";
        }
        if (!ob.bids.empty() && !ob.asks.empty()) {
            double mid_price = (ob.bids[0].first + ob.asks[0].first) / 2.0;
            spot_prices[symbol] = {exchange_name, mid_price};
        }
    }
    
    std::cout << "\n[BASIS ARBITRAGE] Available data:" << std::endl;
    for (const auto& [symbol, price_info] : spot_prices) {
        std::cout << "  " << symbol << " Spot Price (" << price_info.first << "): $" << price_info.second << std::endl;
    }
    for (const auto& [symbol, price_info] : futures_prices) {
        std::cout << "  " << symbol << " Futures Price (" << price_info.first << "): $" << price_info.second << std::endl;
    }
    
    // Implement basis arbitrage strategy
    // Strategy: Long spot + Short futures when futures > spot (positive basis)
    // Strategy: Short spot + Long futures when spot > futures (negative basis)
    const double MIN_BASIS_THRESHOLD = 0.0001; // 0.01% minimum basis to consider
    
    for (const auto& [symbol, spot_price] : spot_prices) {
        if (futures_prices.find(symbol) == futures_prices.end()) {
            continue; // No futures data for this symbol
        }
        
        auto& futures_info = futures_prices[symbol];
        double futures_price = futures_info.second;
        std::string futures_exchange = futures_info.first;
        double basis = ((futures_price - spot_price.second) / spot_price.second) * 100.0;
        
        std::cout << "\n[BASIS ARBITRAGE] Analyzing " << symbol << ":" << std::endl;
        std::cout << "  Spot Price: $" << spot_price.second << std::endl;
        std::cout << "  Futures Price: $" << futures_price << std::endl;
        std::cout << "  Basis: " << (basis >= 0 ? "+" : "") << basis << "%" << std::endl;
        
        if (std::abs(basis) > MIN_BASIS_THRESHOLD) {
            std::cout << "  *** BASIS ARBITRAGE OPPORTUNITY DETECTED! ***" << std::endl;
            
            std::string long_instrument, short_instrument;
            double profit_per_unit;
            std::string spot_exchange = spot_price.first;
            
            if (basis > 0) {
                // Positive basis: Futures > Spot
                // Strategy: Long Spot + Short Futures
                long_instrument = spot_exchange + "-SPOT-LONG";
                short_instrument = futures_exchange + "-FUTURES-SHORT";
                profit_per_unit = futures_price - spot_price.second;
                std::cout << "  [STRATEGY] Long " << symbol << " Spot (" << spot_exchange << ") + Short " << symbol << " Futures (" << futures_exchange << ")" << std::endl;
            } else {
                // Negative basis: Spot > Futures  
                // Strategy: Short Spot + Long Futures
                long_instrument = futures_exchange + "-FUTURES-LONG";
                short_instrument = spot_exchange + "-SPOT-SHORT";
                profit_per_unit = spot_price.second - futures_price;
                std::cout << "  [STRATEGY] Short " << symbol << " Spot (" << spot_exchange << ") + Long " << symbol << " Futures (" << futures_exchange << ")" << std::endl;
            }
            
            double notional_value = 100000; // $100k position
            double profit = (std::abs(profit_per_unit) / spot_price.second) * notional_value;
            
            std::cout << "  [BASIS] " << (basis >= 0 ? "+" : "") << basis << "%" << std::endl;
            std::cout << "  [PROFIT] Per unit: $" << profit_per_unit << std::endl;
            std::cout << "  [PROFIT] Total: $" << profit << std::endl;
            
            ArbitrageOpportunity opp(
                symbol + "-BASIS-ARB",
                long_instrument,
                short_instrument,
                spot_price.second,
                futures_price,
                std::abs(basis),
                profit
            );
            
            opportunities.push_back(opp);
            add_to_session_opportunities(opp);
            
            std::cout << "  [ARBITRAGE] Created opportunity: " << opp.symbol 
                      << " | Long: " << opp.buy_exchange 
                      << " | Short: " << opp.sell_exchange
                      << " | Basis: " << (basis >= 0 ? "+" : "") << basis << "%"
                      << " | Profit: $" << opp.potential_profit << std::endl;
        } else {
            std::cout << "  No significant basis arbitrage opportunity (below " << (MIN_BASIS_THRESHOLD * 100) << "% threshold)" << std::endl;
        }
    }
    
    if (opportunities.empty()) {
        std::cout << "[BASIS ARBITRAGE] No basis arbitrage opportunities found above " << (MIN_BASIS_THRESHOLD * 100) << "% threshold" << std::endl;
    } else {
        std::cout << "[BASIS ARBITRAGE] Found " << opportunities.size() << " basis arbitrage opportunities!" << std::endl;
    }
}

// Run all arbitrage detection methods
void ArbitrageEngine::run_all_arbitrage_detection() {
    std::cout << "\n=== RUNNING ALL ARBITRAGE DETECTION METHODS ===" << std::endl;
    
    // 1. Cross-exchange arbitrage (current implementation)
    detect_cross_exchange_arbitrage();
    
    // 2. Statistical arbitrage
    detect_statistical_arbitrage();
    
    // 3. Funding rate arbitrage
    detect_funding_rate_arbitrage();
    
    // 4. Basis arbitrage
    detect_basis_arbitrage();
    
    // 5. Synthetic derivatives arbitrage
    detect_synthetic_derivatives_arbitrage();
    
    // 6. Volatility arbitrage (NEW)
    detect_volatility_arbitrage();
    
    // 7. Cross-asset arbitrage (NEW)
    detect_cross_asset_arbitrage();
    
    // 8. Multi-leg arbitrage
    detect_triangular_arbitrage();
    detect_cross_asset_arbitrage();
    detect_synthetic_asset_arbitrage();
    
    // 9. Volatility arbitrage
    detect_price_correlation_arbitrage();
    detect_synthetic_vs_real_arbitrage();
    
    // Synthetic Perpetual Arbitrage Detection
    detect_synthetic_perpetual_arbitrage();
    
    std::cout << "=== ARBITRAGE DETECTION COMPLETE ===\n" << std::endl;
}

// Synthetic Derivatives Arbitrage Detection
void ArbitrageEngine::detect_synthetic_derivatives_arbitrage() {
    std::cout << "[SYNTHETIC DERIVATIVES ARBITRAGE] Starting detection..." << std::endl;
    
    // Check shutdown flag first
    if (g_shutdown_requested.load()) {
        return;
    }
    
    // Simplified synthetic derivatives arbitrage - just analyze funding rate differences directly
    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock(engine.data_mutex);
    
    if (engine.mark_fundings.empty()) {
        std::cout << "[SYNTHETIC DERIVATIVES ARBITRAGE] No market data received yet." << std::endl;
        return;
    }
    
    std::cout << "[SYNTHETIC DERIVATIVES ARBITRAGE] Analyzing " << engine.mark_fundings.size() << " instruments..." << std::endl;
    
    // Group funding rates by symbol
    std::map<std::string, std::vector<std::pair<std::string, double>>> symbol_funding_rates;
    
    for (const auto& [key, mf] : engine.mark_fundings) {
        if (g_shutdown_requested.load()) return;
        
        std::string symbol;
        std::string exchange;
        
        // Parse key to extract symbol and exchange
        std::string key_lc = key;
        std::transform(key_lc.begin(), key_lc.end(), key_lc.begin(), ::tolower);
        
        if (key_lc.find("btc") != std::string::npos) {
            symbol = "BTC";
        } else if (key_lc.find("eth") != std::string::npos) {
            symbol = "ETH";
        } else {
            continue;
        }
        
        if (key_lc.find("binance") != std::string::npos) {
            exchange = "BINANCE";
        } else if (key_lc.find("bybit") != std::string::npos) {
            exchange = "BYBIT";
        } else if (key_lc.find("okx") != std::string::npos) {
            exchange = "OKX";
        } else {
            continue;
        }
        
        if (mf.funding_rate != 0.0) {
            symbol_funding_rates[symbol].push_back({exchange, mf.funding_rate});
        }
    }
    
    // Check for funding rate arbitrage opportunities
    for (const auto& [symbol, rates] : symbol_funding_rates) {
        if (g_shutdown_requested.load()) return;
        
        if (rates.size() < 2) continue;
        
        // Find min and max funding rates
        auto min_it = std::min_element(rates.begin(), rates.end(), 
            [](const auto& a, const auto& b) { return a.second < b.second; });
        auto max_it = std::max_element(rates.begin(), rates.end(), 
            [](const auto& a, const auto& b) { return a.second < b.second; });
        
        double min_rate = min_it->second;
        double max_rate = max_it->second;
        double rate_diff = max_rate - min_rate;
        
        if (rate_diff > 0.000001) { // 0.0001% minimum difference
            std::cout << "[SYNTHETIC DERIVATIVES ARBITRAGE] *** FUNDING RATE ARBITRAGE OPPORTUNITY ***" << std::endl;
            std::cout << "[SYNTHETIC DERIVATIVES ARBITRAGE] " << symbol << " - Long " << min_it->first 
                      << " (funding rate: " << (min_rate * 100) << "%)" << std::endl;
            std::cout << "[SYNTHETIC DERIVATIVES ARBITRAGE] " << symbol << " - Short " << max_it->first 
                      << " (funding rate: " << (max_rate * 100) << "%)" << std::endl;
            std::cout << "[SYNTHETIC DERIVATIVES ARBITRAGE] Expected profit per 8h: " << (rate_diff * 100) << "%" << std::endl;
            
            // Create arbitrage opportunity
            double base_price = 100000.0; // Use a base price for calculation
            ArbitrageOpportunity opp(
                symbol + "-SYNTHETIC-FUNDING-ARB",
                min_it->first + "-LONG",
                max_it->first + "-SHORT",
                base_price,
                base_price * (1 + rate_diff),
                rate_diff * 100,
                rate_diff * 100000 // $100k position
            );
            opportunities.push_back(opp);
            add_to_session_opportunities(opp);
        }
    }
    
    std::cout << "[SYNTHETIC DERIVATIVES ARBITRAGE] Detection complete." << std::endl;
}

void ArbitrageEngine::print_cross_exchange_summary() {
    std::lock_guard<std::mutex> lock(session_mutex);
    int count = 0;
    std::cout << "\n=== CROSS-EXCHANGE ARBITRAGE OPPORTUNITIES SUMMARY ===" << std::endl;
    for (const auto& opp : session_opportunities) {
        if (opp.buy_exchange != "FUNDING_RATE_LONG" && opp.sell_exchange != "FUNDING_RATE_SHORT") {
            ++count;
            std::cout << "[CROSS-EXCHANGE ARB] " << opp.symbol
                      << " | Buy: " << opp.buy_exchange
                      << " | Sell: " << opp.sell_exchange
                      << " | Buy Price: $" << opp.buy_price
                      << " | Sell Price: $" << opp.sell_price
                      << " | Spread: " << opp.spread_percentage << "%"
                      << " | Profit: $" << opp.potential_profit << std::endl;
        }
    }
    std::cout << "[SUMMARY] Total cross-exchange arbitrage opportunities found: " << count << std::endl;
}

void ArbitrageEngine::print_funding_rate_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(session_mutex);
    int count = 0;
    std::cout << "\n=== FUNDING RATE ARBITRAGE OPPORTUNITIES SUMMARY ===" << std::endl;
    for (const auto& opp : session_opportunities) {
        // Check for funding rate arbitrage opportunities by symbol name and exchange patterns
        if (opp.symbol.find("FUNDING-RATE-ARB") != std::string::npos || 
            (opp.buy_exchange == "FUNDING_RATE_LONG" && opp.sell_exchange == "FUNDING_RATE_SHORT") ||
            (opp.buy_exchange.find("SPOT-LONG") != std::string::npos && opp.sell_exchange.find("SHORT") != std::string::npos)) {
            ++count;
            std::cout << "[FUNDING RATE ARB] " << opp.symbol
                      << " | Long: " << opp.buy_exchange
                      << " | Short: " << opp.sell_exchange
                      << " | Buy Price: $" << opp.buy_price
                      << " | Sell Price: $" << opp.sell_price
                      << " | Spread: " << opp.spread_percentage << "%"
                      << " | Profit: $" << opp.potential_profit
                      << " | Timestamp: " << opp.timestamp << std::endl;
        }
    }
    std::cout << "Total funding rate arbitrage opportunities found: " << count << std::endl;
    std::cout << "===============================================\n" << std::endl;
}

void ArbitrageEngine::print_basis_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(session_mutex);
    int count = 0;
    std::cout << "\n=== BASIS ARBITRAGE OPPORTUNITIES SUMMARY ===" << std::endl;
    for (const auto& opp : session_opportunities) {
        // Check for basis arbitrage opportunities by symbol name
        if (opp.symbol.find("BASIS-ARB") != std::string::npos) {
            ++count;
            std::cout << "[BASIS ARB] " << opp.symbol
                      << " | Long: " << opp.buy_exchange
                      << " | Short: " << opp.sell_exchange
                      << " | Spot Price: $" << opp.buy_price
                      << " | Futures Price: $" << opp.sell_price
                      << " | Basis: " << opp.spread_percentage << "%"
                      << " | Profit: $" << opp.potential_profit
                      << " | Timestamp: " << opp.timestamp << std::endl;
        }
    }
    std::cout << "Total basis arbitrage opportunities found: " << count << std::endl;
    std::cout << "==========================================\n" << std::endl;
}

void ArbitrageEngine::print_statistical_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(session_mutex);
    int count = 0;
    std::cout << "\n=== STATISTICAL ARBITRAGE OPPORTUNITIES SUMMARY ===" << std::endl;
    for (const auto& opp : session_opportunities) {
        // Check for statistical arbitrage opportunities by symbol name
        if (opp.symbol.find("STAT-ARB") != std::string::npos) {
            ++count;
            std::cout << "[STAT ARB] " << opp.symbol
                      << " | Action: " << opp.buy_exchange
                      << " | Current Price: $" << opp.buy_price
                      << " | Mean Price: $" << opp.sell_price
                      << " | Deviation: " << opp.spread_percentage << "%"
                      << " | Expected Profit: $" << opp.potential_profit
                      << " | Timestamp: " << opp.timestamp << std::endl;
        }
    }
    std::cout << "Total statistical arbitrage opportunities found: " << count << std::endl;
    std::cout << "================================================\n" << std::endl;
} 

// Volatility Arbitrage Detection Implementation
double ArbitrageEngine::calculate_realized_volatility(const std::deque<double>& prices, int lookback_days) {
    if (prices.size() < 2) return 0.0;
    
    // Calculate log returns
    std::vector<double> log_returns;
    for (size_t i = 1; i < prices.size(); ++i) {
        if (prices[i-1] > 0) {
            double log_return = log(prices[i] / prices[i-1]);
            log_returns.push_back(log_return);
        }
    }
    
    if (log_returns.empty()) return 0.0;
    
    // Calculate mean return
    double mean_return = std::accumulate(log_returns.begin(), log_returns.end(), 0.0) / log_returns.size();
    
    // Calculate variance
    double variance = 0.0;
    for (double ret : log_returns) {
        variance += (ret - mean_return) * (ret - mean_return);
    }
    variance /= log_returns.size();
    
    // Annualized realized volatility (assuming daily data)
    double daily_vol = sqrt(variance);
    double annualized_vol = daily_vol * sqrt(365.0);
    
    return annualized_vol;
}

double ArbitrageEngine::calculate_black_scholes_delta(double spot_price, double strike_price, double time_to_expiry, 
                                                    double risk_free_rate, double volatility, bool is_call) {
    if (volatility <= 0 || time_to_expiry <= 0) return 0.0;
    
    double d1 = (log(spot_price / strike_price) + (risk_free_rate + 0.5 * volatility * volatility) * time_to_expiry) / (volatility * sqrt(time_to_expiry));
    
    // Normal CDF approximation
    double normal_cdf = 0.5 * (1 + erf(d1 / sqrt(2)));
    
    if (is_call) {
        return normal_cdf;
    } else {
        return normal_cdf - 1.0;  // Put delta
    }
}

double ArbitrageEngine::calculate_straddle_premium(double call_premium, double put_premium) {
    return call_premium + put_premium;
}

std::vector<OptionsContract> ArbitrageEngine::create_synthetic_options_data(const std::string& symbol, double spot_price) {
    std::vector<OptionsContract> options;
    
    // Enhanced realistic options pricing with multiple strikes and expiries
    double risk_free_rate = 0.05;  // 5% risk-free rate (more realistic for crypto)
    
    // Multiple time to expiry options (7d, 14d, 30d, 60d, 90d)
    std::vector<double> expiries = {7.0/365.0, 14.0/365.0, 30.0/365.0, 60.0/365.0, 90.0/365.0};
    
    // Multiple strike prices (ITM, ATM, OTM)
    std::vector<double> strike_ratios = {0.85, 0.90, 0.95, 1.0, 1.05, 1.10, 1.15}; // 85% to 115% of spot
    
    // Base volatility varies by expiry (term structure)
    std::vector<double> base_volatilities = {0.75, 0.70, 0.65, 0.60, 0.55}; // Higher vol for shorter expiries
    
    // Exchange-specific volatility adjustments
    std::map<std::string, double> exchange_vol_adjustments = {
        {"BINANCE", 1.0},    // Base
        {"BYBIT", 1.05},     // Slightly higher vol
        {"OKX", 0.98}        // Slightly lower vol
    };
    
    // Market microstructure effects
    auto add_market_noise = [](double price, double iv) -> double {
        // Higher volatility = more noise
        double noise_factor = iv * 0.02; // 2% of IV as noise
        double noise = (rand() % 200 - 100) / 10000.0; // ±1% random noise
        return price * (1.0 + noise * noise_factor);
    };
    
    // Weekend effect (higher volatility on Monday)
    auto apply_weekend_effect = [](double iv) -> double {
        time_t now = time(0);
        struct tm* ltm = localtime(&now);
        if (ltm->tm_wday == 1) { // Monday
            return iv * 1.1; // 10% higher vol on Monday
        }
        return iv;
    };
    
    // Volatility smile parameters (higher vol for OTM and ITM options)
    auto calculate_volatility_smile = [](double strike_ratio, double base_vol, double expiry) -> double {
        double moneyness = std::abs(1.0 - strike_ratio);
        double smile_adjustment = 0.1 * moneyness * (1.0 + expiry * 2.0); // Stronger smile for longer expiries
        return base_vol * (1.0 + smile_adjustment);
    };
    
    // Bid-ask spread simulation
    auto calculate_bid_ask_spread = [](double premium, double iv) -> std::pair<double, double> {
        double spread_pct = 0.05 + (iv * 0.1); // Higher IV = wider spreads
        double mid_price = premium;
        double bid = mid_price * (1.0 - spread_pct * 0.5);
        double ask = mid_price * (1.0 + spread_pct * 0.5);
        return {bid, ask};
    };
    
    for (size_t exp_idx = 0; exp_idx < expiries.size(); ++exp_idx) {
        double time_to_expiry = expiries[exp_idx];
        double base_vol = base_volatilities[exp_idx];
        
        for (double strike_ratio : strike_ratios) {
            double strike_price = spot_price * strike_ratio;
            
            for (const auto& exchange : exchanges) {
                // Calculate exchange-adjusted volatility with smile
                double adjusted_base_vol = base_vol * exchange_vol_adjustments[exchange];
                double call_iv = calculate_volatility_smile(strike_ratio, adjusted_base_vol, time_to_expiry);
                double put_iv = calculate_volatility_smile(strike_ratio, adjusted_base_vol, time_to_expiry);
                
                // Apply weekend effect
                call_iv = apply_weekend_effect(call_iv);
                put_iv = apply_weekend_effect(put_iv);
                
                // Add some realistic noise
                call_iv *= (1.0 + (rand() % 16 - 8) / 1000.0); // ±0.8% noise
                put_iv *= (1.0 + (rand() % 16 - 8) / 1000.0);  // ±0.8% noise
                
                // Calculate option premiums using Black-Scholes
                auto calculate_option_price = [&](double iv, bool is_call) -> double {
                    double d1 = (log(spot_price / strike_price) + (risk_free_rate + 0.5 * iv * iv) * time_to_expiry) / (iv * sqrt(time_to_expiry));
                    double d2 = d1 - iv * sqrt(time_to_expiry);
                    
                    double normal_cdf_d1 = 0.5 * (1 + erf(d1 / sqrt(2)));
                    double normal_cdf_d2 = 0.5 * (1 + erf(d2 / sqrt(2)));
                    
                    if (is_call) {
                        return spot_price * normal_cdf_d1 - strike_price * exp(-risk_free_rate * time_to_expiry) * normal_cdf_d2;
                    } else {
                        return strike_price * exp(-risk_free_rate * time_to_expiry) * (1 - normal_cdf_d2) - spot_price * (1 - normal_cdf_d1);
                    }
                };
                
                double call_premium = calculate_option_price(call_iv, true);
                double put_premium = calculate_option_price(put_iv, false);
                
                // Apply bid-ask spreads
                auto call_spread = calculate_bid_ask_spread(call_premium, call_iv);
                auto put_spread = calculate_bid_ask_spread(put_premium, put_iv);
                
                // Use mid-price for the contract
                call_premium = (call_spread.first + call_spread.second) / 2.0;
                put_premium = (put_spread.first + put_spread.second) / 2.0;
                
                // Add market microstructure noise
                call_premium = add_market_noise(call_premium, call_iv);
                put_premium = add_market_noise(put_premium, put_iv);
                
                // Create call option
                options.emplace_back(symbol, exchange, strike_price, time_to_expiry, 
                                   call_premium, 0.0, call_iv, true);
                
                // Create put option
                options.emplace_back(symbol, exchange, strike_price, time_to_expiry, 
                                   0.0, put_premium, put_iv, false);
            }
        }
    }
    
    // Add liquidity information (higher volume for ATM options)
    for (auto& option : options) {
        double moneyness = std::abs(1.0 - (option.strike_price / spot_price));
        double liquidity_factor = 1.0 - (moneyness * 0.5); // ATM options more liquid
        liquidity_factor = std::max(0.3, liquidity_factor); // Minimum 30% liquidity
        
        // Add volume information to the option (we'll store it in the implied_volatility field for now)
        // In a real implementation, this would be a separate field
        option.implied_volatility *= liquidity_factor;
    }
    
    // Cleaner output - removed verbose debug
    
    return options;
}

void ArbitrageEngine::detect_volatility_arbitrage() {
    // Check shutdown flag first
    if (g_shutdown_requested.load()) {
        return;
    }
    
    // Cleaner output - removed verbose debug
    
    std::lock_guard<std::mutex> vol_lock(volatility_mutex);
    volatility_opportunities.clear();
    
    std::lock_guard<std::mutex> hist_lock(price_history_mutex);
    
    if (price_history.empty()) {
        std::cout << "[VOLATILITY ARBITRAGE] No price history available yet" << std::endl;
        return;
    }
    
    // Debug: Show what price history we have
    std::cout << "[VOLATILITY ARBITRAGE] Available price history:" << std::endl;
    for (const auto& [key, prices] : price_history) {
        std::cout << "  " << key << ": " << prices.size() << " prices (need " << volatility_lookback_days << ")" << std::endl;
    }
    
    // Check each exchange:symbol combination
    for (const auto& exchange : exchanges) {
        // Check shutdown flag periodically
        if (g_shutdown_requested.load()) {
            return;
        }
        
        for (const auto& symbol : symbols) {
            // Check shutdown flag more frequently
            if (g_shutdown_requested.load()) {
                return;
            }
            std::string key = exchange + ":" + symbol;
            
            auto it = price_history.find(key);
            if (it == price_history.end()) {
                continue; // No price history for this exchange:symbol
            }
            
            const auto& prices = it->second;
            if (prices.size() < volatility_lookback_days) {
                std::cout << "[VOLATILITY ARBITRAGE] " << key << " - Insufficient history (" 
                          << prices.size() << " < " << volatility_lookback_days << ")" << std::endl;
                continue;
            }
            
            // Calculate realized volatility
            double realized_vol = calculate_realized_volatility(prices, volatility_lookback_days);
            double current_price = prices.back();
            
            // Get real options data from Engine
            std::vector<OptionsContract> options;
            {
                std::lock_guard<std::mutex> lock(Engine::instance().data_mutex);
                
                // Look for real options data for this symbol
                for (const auto& [option_key, option_data] : Engine::instance().options_data) {
                    if (option_data.symbol == symbol) { // Use symbol without exchange prefix
                        options.push_back(option_data);
                    }
                }
            }
            
            // If no real options data, fall back to synthetic data
            if (options.empty()) {
                options = create_synthetic_options_data(symbol, current_price); // Use symbol without exchange prefix
            }
            
            for (const auto& option : options) {
                // Check shutdown flag in inner loop
                if (g_shutdown_requested.load()) {
                    return;
                }
                
                double implied_vol = option.implied_volatility;
                double vol_spread = std::abs(implied_vol - realized_vol);
                
                if (vol_spread > min_volatility_spread) {
                    std::string strategy;
                    double expected_profit;
                    
                    if (implied_vol > realized_vol) {
                        // Implied volatility is higher than realized - SHORT VOLATILITY
                        strategy = "SHORT_VOL";
                        // Sell straddle strategy
                        double straddle_premium = calculate_straddle_premium(option.call_premium, option.put_premium);
                        expected_profit = straddle_premium * (vol_spread / implied_vol);
                    } else {
                        // Realized volatility is higher than implied - LONG VOLATILITY
                        strategy = "LONG_VOL";
                        // Buy straddle strategy
                        double straddle_premium = calculate_straddle_premium(option.call_premium, option.put_premium);
                        expected_profit = straddle_premium * (vol_spread / realized_vol);
                    }
                    
                    // Calculate delta hedge ratio
                    double call_delta = calculate_black_scholes_delta(current_price, option.strike_price, 
                                                                    option.expiry_time, 0.02, implied_vol, true);
                    double put_delta = calculate_black_scholes_delta(current_price, option.strike_price, 
                                                                   option.expiry_time, 0.02, implied_vol, false);
                    double straddle_delta = call_delta + put_delta;
                    
                    // Create volatility arbitrage opportunity
                    VolatilityArbitrageOpportunity vol_opp(key, strategy, implied_vol, realized_vol, 
                                                          vol_spread, expected_profit);
                    vol_opp.delta_hedge_ratio = straddle_delta;
                    vol_opp.options_legs = options;
                    
                    volatility_opportunities.push_back(vol_opp);
                    
                    // Also create regular arbitrage opportunity for compatibility
                    double straddle_premium = calculate_straddle_premium(option.call_premium, option.put_premium);
                    if (strategy == "SHORT_VOL") {
                        ArbitrageOpportunity opp(
                            key + "-VOL-ARB",
                            "SHORT_VOL-OPTIONS",
                            "DELTA-HEDGE-SPOT",
                            straddle_premium,
                            current_price,  // Delta hedge spot price
                            vol_spread * 100,
                            expected_profit
                        );
                        opportunities.push_back(opp);
                        add_to_session_opportunities(opp);
                    } else {
                        ArbitrageOpportunity opp(
                            key + "-VOL-ARB",
                            "LONG_VOL-OPTIONS",
                            "DELTA-HEDGE-SPOT",
                            current_price,  // Delta hedge spot price
                            straddle_premium,
                            vol_spread * 100,
                            expected_profit
                        );
                        opportunities.push_back(opp);
                        add_to_session_opportunities(opp);
                    }
                }
            }
        }
    }
}

void ArbitrageEngine::print_volatility_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(volatility_mutex);
    
    std::cout << "\n============================================================" << std::endl;
    std::cout << "            VOLATILITY ARBITRAGE SUMMARY" << std::endl;
    std::cout << "============================================================" << std::endl;
    
    if (volatility_opportunities.empty()) {
        std::cout << "❌ No volatility arbitrage opportunities found." << std::endl;
        std::cout << "============================================================\n" << std::endl;
        return;
    }
    
    // Group opportunities by symbol for cleaner display
    std::map<std::string, std::vector<VolatilityArbitrageOpportunity>> grouped_opps;
    for (const auto& opp : volatility_opportunities) {
        grouped_opps[opp.symbol].push_back(opp);
    }
    
    int total_count = 0;
    for (const auto& [symbol, opportunities] : grouped_opps) {
        std::cout << "🔸 " << symbol << " - " << opportunities.size() << " opportunity(ies):" << std::endl;
        
        for (size_t i = 0; i < std::min(size_t(3), opportunities.size()); ++i) {
            const auto& opp = opportunities[i];
            std::cout << "   " << (i + 1) << ". " << opp.strategy 
                      << " | IV: " << std::fixed << std::setprecision(1) << (opp.implied_volatility * 100) << "%"
                      << " | RV: " << std::fixed << std::setprecision(1) << (opp.realized_volatility * 100) << "%"
                      << " | Spread: " << std::fixed << std::setprecision(1) << (opp.volatility_spread * 100) << "%"
                      << " | Profit: $" << std::fixed << std::setprecision(0) << opp.expected_profit << std::endl;
        }
        
        if (opportunities.size() > 3) {
            std::cout << "   ... and " << (opportunities.size() - 3) << " more opportunities" << std::endl;
        }
        
        total_count += opportunities.size();
        std::cout << std::endl;
    }
    
    std::cout << "✅ Found " << total_count << " volatility arbitrage opportunity(ies) total" << std::endl;
    std::cout << "============================================================\n" << std::endl;
} 

// Cross-Asset Arbitrage Detection Implementation
void ArbitrageEngine::detect_cross_asset_arbitrage() {
    // Reduced verbosity for cleaner output
    
    std::lock_guard<std::mutex> lock(cross_asset_mutex);
    cross_asset_opportunities.clear();
    
    // Get available assets with sufficient price history
    std::vector<std::string> available_assets = get_available_assets();
    
    // Debug: Show what assets we found
            // Cleaner output - removed verbose debug
    
    if (available_assets.size() < 2) {
        std::cout << "[CROSS-ASSET ARBITRAGE] Need at least 2 assets with price history" << std::endl;
        return;
    }
    
            // Cleaner output - removed verbose debug
    
    // 1. Pair Trading Strategy (Correlation Breakdown)
    for (size_t i = 0; i < available_assets.size(); ++i) {
        for (size_t j = i + 1; j < available_assets.size(); ++j) {
            std::string asset1 = available_assets[i];
            std::string asset2 = available_assets[j];
            
            // Get price history for both assets
            std::deque<double> prices1, prices2;
            {
                std::lock_guard<std::mutex> hist_lock(price_history_mutex);
                for (const auto& exchange : exchanges) {
                    std::string key1 = exchange + ":" + asset1;
                    std::string key2 = exchange + ":" + asset2;
                    
                    if (price_history.find(key1) != price_history.end() && 
                        price_history.find(key2) != price_history.end()) {
                        prices1 = price_history[key1];
                        prices2 = price_history[key2];
                        break;
                    }
                }
            }
            
            if (prices1.size() < correlation_lookback_days || prices2.size() < correlation_lookback_days) {
                continue;
            }
            
            // Calculate correlation
            double correlation = calculate_correlation(prices1, prices2);
            double current_price1 = prices1.back();
            double current_price2 = prices2.back();
            
            std::cout << "[CROSS-ASSET ARBITRAGE] " << asset1 << "/" << asset2 
                      << " - Correlation: " << std::fixed << std::setprecision(4) << correlation
                      << ", Price1: $" << current_price1 << ", Price2: $" << current_price2 << std::endl;
            
            // Check for correlation breakdown (low correlation)
            if (std::abs(correlation) < min_correlation_threshold) {
                std::cout << "  *** CORRELATION BREAKDOWN DETECTED! ***" << std::endl;
                
                // Calculate pair trading signal
                double signal = calculate_pair_trading_signal(asset1, asset2);
                double expected_profit = std::abs(signal) * 1000.0; // $1000 position size
                
                CrossAssetArbitrageOpportunity opp(
                    asset1, asset2, "EXCHANGE1", "EXCHANGE2",
                    current_price1, current_price2, correlation, expected_profit,
                    "CORRELATION_BREAKDOWN"
                );
                
                cross_asset_opportunities.push_back(opp);
                
                std::cout << "  [STRATEGY] Pair Trading - Long " << (signal > 0 ? asset1 : asset2) 
                          << " + Short " << (signal > 0 ? asset2 : asset1) << std::endl;
                std::cout << "  [SIGNAL] " << std::fixed << std::setprecision(4) << signal << std::endl;
                std::cout << "  [PROFIT] Expected: $" << expected_profit << std::endl;
            }
            
            // Check for high correlation breakdown (when correlation suddenly drops)
            if (std::abs(correlation) > 0.8) {
                // Calculate rolling correlation to detect sudden drops
                if (prices1.size() >= 20 && prices2.size() >= 20) {
                    std::deque<double> recent_prices1(prices1.end() - 10, prices1.end());
                    std::deque<double> recent_prices2(prices2.end() - 10, prices2.end());
                    double recent_correlation = calculate_correlation(recent_prices1, recent_prices2);
                    
                    if (std::abs(recent_correlation) < 0.5 && std::abs(correlation - recent_correlation) > 0.3) {
                        std::cout << "  *** HIGH CORRELATION BREAKDOWN DETECTED! ***" << std::endl;
                        std::cout << "  [HISTORICAL CORRELATION] " << std::fixed << std::setprecision(4) << correlation << std::endl;
                        std::cout << "  [RECENT CORRELATION] " << std::fixed << std::setprecision(4) << recent_correlation << std::endl;
                        
                        double signal = calculate_pair_trading_signal(asset1, asset2);
                        double expected_profit = std::abs(signal) * 1500.0; // Higher profit for high correlation breakdown
                        
                        CrossAssetArbitrageOpportunity opp(
                            asset1, asset2, "EXCHANGE1", "EXCHANGE2",
                            current_price1, current_price2, recent_correlation, expected_profit,
                            "HIGH_CORRELATION_BREAKDOWN"
                        );
                        
                        cross_asset_opportunities.push_back(opp);
                        
                        std::cout << "  [STRATEGY] High Correlation Breakdown - Long " << (signal > 0 ? asset1 : asset2) 
                                  << " + Short " << (signal > 0 ? asset2 : asset1) << std::endl;
                        std::cout << "  [SIGNAL] " << std::fixed << std::setprecision(4) << signal << std::endl;
                        std::cout << "  [PROFIT] Expected: $" << expected_profit << std::endl;
                    }
                }
            }
        }
    }
    
    // 2. Triangular Arbitrage Strategy
            // Cleaner output - removed verbose debug
    for (size_t i = 0; i < available_assets.size() - 2; ++i) {
        for (size_t j = i + 1; j < available_assets.size() - 1; ++j) {
            for (size_t k = j + 1; k < available_assets.size(); ++k) {
                std::string asset1 = available_assets[i];
                std::string asset2 = available_assets[j];
                std::string asset3 = available_assets[k];
                
                double triangular_profit = calculate_triangular_arbitrage(asset1, asset2, asset3);
                
                std::cout << "[TRIANGULAR DEBUG] " << asset1 << " -> " << asset2 << " -> " << asset3 
                          << " -> " << asset1 << " | Profit: " << (triangular_profit * 100) << "% (threshold: " << (min_cross_asset_spread * 100) << "%)" << std::endl;
                
                if (triangular_profit > min_cross_asset_spread) {
                    std::cout << "  *** TRIANGULAR ARBITRAGE DETECTED! ***" << std::endl;
                    std::cout << "  [ASSETS] " << asset1 << " -> " << asset2 << " -> " << asset3 << " -> " << asset1 << std::endl;
                    std::cout << "  [PROFIT] " << (triangular_profit * 100) << "%" << std::endl;
                    
                    // Get current prices from all exchanges
                    double price1 = 0.0, price2 = 0.0, price3 = 0.0;
                    std::string ex1, ex2, ex3;
                    
                    for (const auto& exchange : exchanges) {
                        double p1 = get_price(exchange, asset1);
                        double p2 = get_price(exchange, asset2);
                        double p3 = get_price(exchange, asset3);
                        
                        if (p1 > 0 && (price1 == 0.0 || p1 < price1)) {
                            price1 = p1;
                            ex1 = exchange;
                        }
                        if (p2 > 0 && (price2 == 0.0 || p2 < price2)) {
                            price2 = p2;
                            ex2 = exchange;
                        }
                        if (p3 > 0 && (price3 == 0.0 || p3 < price3)) {
                            price3 = p3;
                            ex3 = exchange;
                        }
                    }
                    
                    CrossAssetArbitrageOpportunity opp(
                        asset1, asset3, ex1, ex3,
                        price1, price3, triangular_profit, triangular_profit * 10000.0,
                        "TRIANGULAR"
                    );
                    
                    cross_asset_opportunities.push_back(opp);
                }
            }
        }
    }
    
    // 3. Cross-Exchange Asset Arbitrage
    for (const auto& asset : available_assets) {
        std::vector<std::pair<std::string, double>> exchange_prices;
        
        for (const auto& exchange : exchanges) {
            double price = get_price(exchange, asset);
            if (price > 0) {
                exchange_prices.push_back({exchange, price});
            }
        }
        
        if (exchange_prices.size() >= 2) {
            // Find min and max prices
            auto min_it = std::min_element(exchange_prices.begin(), exchange_prices.end(),
                [](const auto& a, const auto& b) { return a.second < b.second; });
            auto max_it = std::max_element(exchange_prices.begin(), exchange_prices.end(),
                [](const auto& a, const auto& b) { return a.second < b.second; });
            
            if (min_it != max_it) {
                double spread = ((max_it->second - min_it->second) / min_it->second) * 100.0;
                
                if (spread > min_cross_asset_spread * 100) {
                    std::cout << "  *** CROSS-EXCHANGE ASSET ARBITRAGE DETECTED! ***" << std::endl;
                    std::cout << "  [ASSET] " << asset << std::endl;
                    std::cout << "  [BUY] " << min_it->first << " @ $" << min_it->second << std::endl;
                    std::cout << "  [SELL] " << max_it->first << " @ $" << max_it->second << std::endl;
                    std::cout << "  [SPREAD] " << std::fixed << std::setprecision(4) << spread << "%" << std::endl;
                    
                    double profit = (max_it->second - min_it->second) * 100.0; // $100 position
                    
                    CrossAssetArbitrageOpportunity opp(
                        asset, asset, min_it->first, max_it->first,
                        min_it->second, max_it->second, spread, profit,
                        "CROSS_EXCHANGE_ASSET"
                    );
                    
                    cross_asset_opportunities.push_back(opp);
                }
            }
        }
    }
    
    if (cross_asset_opportunities.empty()) {
        // Cleaner output - removed verbose debug
    } else {
        // Cleaner output - removed verbose debug
    }
}

// Cross-Asset Arbitrage Helper Functions
double ArbitrageEngine::calculate_correlation(const std::deque<double>& prices1, const std::deque<double>& prices2) {
    if (prices1.size() != prices2.size() || prices1.size() < 2) {
        return 0.0;
    }
    
    // Calculate log returns
    std::vector<double> returns1, returns2;
    for (size_t i = 1; i < prices1.size(); ++i) {
        if (prices1[i-1] > 0 && prices2[i-1] > 0) {
            double ret1 = log(prices1[i] / prices1[i-1]);
            double ret2 = log(prices2[i] / prices2[i-1]);
            returns1.push_back(ret1);
            returns2.push_back(ret2);
        }
    }
    
    if (returns1.size() < 2) return 0.0;
    
    // Calculate means
    double mean1 = std::accumulate(returns1.begin(), returns1.end(), 0.0) / returns1.size();
    double mean2 = std::accumulate(returns2.begin(), returns2.end(), 0.0) / returns2.size();
    
    // Calculate correlation
    double numerator = 0.0;
    double denom1 = 0.0;
    double denom2 = 0.0;
    
    for (size_t i = 0; i < returns1.size(); ++i) {
        double diff1 = returns1[i] - mean1;
        double diff2 = returns2[i] - mean2;
        numerator += diff1 * diff2;
        denom1 += diff1 * diff1;
        denom2 += diff2 * diff2;
    }
    
    if (denom1 == 0.0 || denom2 == 0.0) return 0.0;
    
    return numerator / sqrt(denom1 * denom2);
}

double ArbitrageEngine::calculate_pair_trading_signal(const std::string& asset1, const std::string& asset2) {
    // Get price history for both assets
    std::deque<double> prices1, prices2;
    {
        std::lock_guard<std::mutex> hist_lock(price_history_mutex);
        for (const auto& exchange : exchanges) {
            std::string key1 = exchange + ":" + asset1;
            std::string key2 = exchange + ":" + asset2;
            
            if (price_history.find(key1) != price_history.end() && 
                price_history.find(key2) != price_history.end()) {
                prices1 = price_history[key1];
                prices2 = price_history[key2];
                break;
            }
        }
    }
    
    if (prices1.size() < 10 || prices2.size() < 10) return 0.0;
    
    // Calculate z-score of the spread
    std::vector<double> spreads;
    for (size_t i = 0; i < std::min(prices1.size(), prices2.size()); ++i) {
        if (prices2[i] > 0) {
            spreads.push_back(prices1[i] / prices2[i]);
        }
    }
    
    if (spreads.size() < 10) return 0.0;
    
    double mean_spread = std::accumulate(spreads.begin(), spreads.end(), 0.0) / spreads.size();
    double stddev_spread = calculate_stddev(std::deque<double>(spreads.begin(), spreads.end()), mean_spread);
    
    if (stddev_spread == 0.0) return 0.0;
    
    double current_spread = spreads.back();
    double zscore = (current_spread - mean_spread) / stddev_spread;
    
    return zscore;
}

double ArbitrageEngine::calculate_triangular_arbitrage(const std::string& asset1, const std::string& asset2, const std::string& asset3) {
    // Get current prices from all exchanges and find the best prices
    double price1 = 0.0, price2 = 0.0, price3 = 0.0;
    std::string exchange1, exchange2, exchange3;
    
    // Find the best (lowest) price for each asset across all exchanges
    for (const auto& exchange : exchanges) {
        double p1 = get_price(exchange, asset1);
        double p2 = get_price(exchange, asset2);
        double p3 = get_price(exchange, asset3);
        
        if (p1 > 0 && (price1 == 0.0 || p1 < price1)) {
            price1 = p1;
            exchange1 = exchange;
        }
        if (p2 > 0 && (price2 == 0.0 || p2 < price2)) {
            price2 = p2;
            exchange2 = exchange;
        }
        if (p3 > 0 && (price3 == 0.0 || p3 < price3)) {
            price3 = p3;
            exchange3 = exchange;
        }
    }
    
    if (price1 <= 0 || price2 <= 0 || price3 <= 0) {
        std::cout << "[TRIANGULAR DEBUG] Missing prices: " << asset1 << "=" << price1 << " (" << exchange1 << "), " 
                  << asset2 << "=" << price2 << " (" << exchange2 << "), " 
                  << asset3 << "=" << price3 << " (" << exchange3 << ")" << std::endl;
        return 0.0;
    }
    
    // Calculate triangular arbitrage: asset1 -> asset2 -> asset3 -> asset1
    // For triangular arbitrage, we need to use the correct conversion rates
    // Example: BTC -> ETH -> BNB -> BTC
    // Start with 1 BTC
    // Convert 1 BTC to USDT: 1 * price1 = USDT amount
    // Convert USDT to ETH: USDT_amount / price2 = ETH amount  
    // Convert ETH to USDT: ETH_amount * price3 = USDT amount
    // Convert USDT back to BTC: USDT_amount / price1 = BTC amount
    
    double usdt_from_btc = 1.0 * price1;  // How much USDT we get for 1 BTC
    double eth_from_usdt = usdt_from_btc / price2;  // How much ETH we get for USDT
    double usdt_from_eth = eth_from_usdt * price3;  // How much USDT we get for ETH
    double btc_from_usdt = usdt_from_eth / price1;  // How much BTC we get back
    
    double profit = btc_from_usdt - 1.0;  // Profit as a fraction
    
            // Cleaner output - removed verbose debug
    // Cleaner output - removed verbose debug
    
    return profit;
}

std::vector<std::string> ArbitrageEngine::get_available_assets() {
    std::vector<std::string> available;
    
    std::lock_guard<std::mutex> hist_lock(price_history_mutex);
    for (const auto& asset : assets) {
        for (const auto& exchange : exchanges) {
            std::string key = exchange + ":" + asset;
            if (price_history.find(key) != price_history.end() && 
                price_history[key].size() >= 2) {  // Reduced from correlation_lookback_days to 2 for testing
                available.push_back(asset);
                break;
            }
        }
    }
    
    return available;
}

// Multi-Leg Options Arbitrage Detection Implementation
// (Removed duplicate implementation - using comprehensive version below)

// Removed create_butterfly_spread function

// Removed create_iron_condor function

// Removed calculate_strategy_payoff function

void ArbitrageEngine::print_cross_asset_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(cross_asset_mutex);
    
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << "            CROSS-ASSET ARBITRAGE SUMMARY" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    if (cross_asset_opportunities.empty()) {
        std::cout << "❌ No cross-asset arbitrage opportunities found." << std::endl;
        return;
    }
    
    std::cout << "✅ Found " << cross_asset_opportunities.size() << " cross-asset arbitrage opportunity(ies):" << std::endl;
    std::cout << std::endl;
    
    for (size_t i = 0; i < cross_asset_opportunities.size(); ++i) {
        const auto& opp = cross_asset_opportunities[i];
        std::cout << "🔸 OPPORTUNITY #" << (i + 1) << std::endl;
        std::cout << "   Assets: " << opp.asset1 << " ↔ " << opp.asset2 << std::endl;
        std::cout << "   Exchange: " << opp.exchange1 << std::endl;
        std::cout << "   Price 1: $" << std::fixed << std::setprecision(2) << opp.asset1_price << " (" << opp.asset1 << ")" << std::endl;
        std::cout << "   Price 2: $" << std::fixed << std::setprecision(2) << opp.asset2_price << " (" << opp.asset2 << ")" << std::endl;
        std::cout << "   Correlation Breakdown: " << std::fixed << std::setprecision(4) << opp.correlation_breakdown << std::endl;
        std::cout << "   Expected Profit: $" << std::fixed << std::setprecision(2) << opp.expected_profit << std::endl;
        std::cout << "   Strategy: " << opp.strategy_type << std::endl;
        if (i < cross_asset_opportunities.size() - 1) std::cout << std::endl;
    }
}



// Removed old volatility options arbitrage functions

// Removed get_multi_leg_opportunities function



// NEW: True Multi-Leg Arbitrage Detection Functions

void ArbitrageEngine::detect_triangular_arbitrage() {
    std::lock_guard<std::mutex> lock(triangular_mutex);
    
    // Reduced verbosity for cleaner output
    
    for (const auto& triangle : triangular_pairs) {
        if (triangle.size() != 3) continue;
        
        std::string asset1 = triangle[0];
        std::string asset2 = triangle[1];
        std::string asset3 = triangle[2];
        
        // Check if we have prices for all three assets on at least one exchange
        for (const auto& exchange : exchanges) {
            double price1 = get_price(exchange, asset1 + "usdt");
            double price2 = get_price(exchange, asset2 + "usdt");
            double price3 = get_price(exchange, asset3 + "usdt");
            
            // Also check cross-pairs
            double price1_2 = get_price(exchange, asset1 + asset2);
            double price2_3 = get_price(exchange, asset2 + asset3);
            double price1_3 = get_price(exchange, asset1 + asset3);
            
            if (price1 > 0 && price2 > 0 && price3 > 0) {
                // Calculate triangular arbitrage: A → B → C → A
                double start_amount = 1.0; // Start with 1 unit of asset1
                
                // Trade 1: A → B
                double amount_b = start_amount * price1 / price2;
                
                // Trade 2: B → C  
                double amount_c = amount_b * price2 / price3;
                
                // Trade 3: C → A
                double final_amount_a = amount_c * price3 / price1;
                
                double profit = final_amount_a - start_amount;
                double profit_percentage = (profit / start_amount) * 100.0;
                
                if (profit >= min_triangular_profit_threshold) {
                    std::vector<std::string> trade_sequence = {
                        asset1 + "->" + asset2,
                        asset2 + "->" + asset3, 
                        asset3 + "->" + asset1
                    };
                    
                    TriangularArbitrageOpportunity opp(asset1, asset2, asset3, exchange,
                                                      start_amount, amount_b, amount_c,
                                                      final_amount_a, profit, profit_percentage,
                                                      trade_sequence);
                    
                    triangular_opportunities.push_back(opp);
                    
                    std::cout << "[TRIANGULAR ARBITRAGE FOUND] " << exchange << ": "
                              << asset1 << "->" << asset2 << "->" << asset3 << "->" << asset1
                              << " Profit: " << profit_percentage << "% ($" << profit << ")" << std::endl;
                }
            }
        }
    }
}

// Removed duplicate detect_cross_asset_arbitrage function

void ArbitrageEngine::detect_synthetic_asset_arbitrage() {
    std::lock_guard<std::mutex> lock(synthetic_asset_mutex);
    
    // Reduced verbosity for cleaner output
    
    for (const auto& [synthetic_name, components_weights] : synthetic_assets) {
        std::vector<std::string> components = components_weights.first;
        std::vector<double> weights = components_weights.second;
        
        for (const auto& exchange : exchanges) {
            // Calculate synthetic asset price
            double synthetic_price = calculate_synthetic_asset_price(components, weights, exchange);
            
            if (synthetic_price > 0) {
                // Get real asset price (extract from synthetic name)
                std::string real_asset = synthetic_name.substr(synthetic_name.find('_') + 1);
                double real_price = get_price(exchange, real_asset + "usdt");
                
                if (real_price > 0) {
                    double price_diff = std::abs(synthetic_price - real_price);
                    double price_diff_percentage = (price_diff / real_price) * 100.0;
                    double profit = price_diff;
                    
                    if (profit >= min_synthetic_asset_profit_threshold) {
                        std::string strategy_type = "BASKET_SYNTHETIC";
                        
                        SyntheticAssetArbitrageOpportunity opp(synthetic_name, real_asset, exchange,
                                                              synthetic_price, real_price, price_diff,
                                                              price_diff_percentage, components, weights,
                                                              profit, price_diff_percentage, strategy_type);
                        
                        synthetic_asset_opportunities.push_back(opp);
                        
                        std::cout << "[SYNTHETIC ASSET ARBITRAGE FOUND] " << exchange << ": "
                                  << synthetic_name << "($" << synthetic_price << ") vs "
                                  << real_asset << "($" << real_price << ") "
                                  << "Difference: " << price_diff_percentage << "% ($" << profit << ")" << std::endl;
                    }
                }
            }
        }
    }
}

// Helper functions for true multi-leg arbitrage

double ArbitrageEngine::calculate_triangular_profit(const std::string& asset1, const std::string& asset2, 
                                                   const std::string& asset3, const std::string& exchange, 
                                                   double start_amount) {
    double price1 = get_price(exchange, asset1 + "usdt");
    double price2 = get_price(exchange, asset2 + "usdt");
    double price3 = get_price(exchange, asset3 + "usdt");
    
    if (price1 <= 0 || price2 <= 0 || price3 <= 0) return 0.0;
    
    // Calculate triangular arbitrage
    double amount_b = start_amount * price1 / price2;
    double amount_c = amount_b * price2 / price3;
    double final_amount_a = amount_c * price3 / price1;
    
    return final_amount_a - start_amount;
}

double ArbitrageEngine::calculate_cross_asset_correlation(const std::string& asset1, const std::string& asset2) {
    std::lock_guard<std::mutex> hist_lock(price_history_mutex);
    
    auto it1 = price_history.find(asset1 + "usdt");
    auto it2 = price_history.find(asset2 + "usdt");
    
    if (it1 == price_history.end() || it2 == price_history.end()) return 0.0;
    
    const auto& prices1 = it1->second;
    const auto& prices2 = it2->second;
    
    if (prices1.size() < 10 || prices2.size() < 10) return 0.0;
    
    return calculate_correlation(prices1, prices2);
}

double ArbitrageEngine::calculate_synthetic_asset_price(const std::vector<std::string>& components,
                                                       const std::vector<double>& weights, 
                                                       const std::string& exchange) {
    if (components.size() != weights.size()) return 0.0;
    
    double synthetic_price = 0.0;
    for (size_t i = 0; i < components.size(); ++i) {
        double component_price = get_price(exchange, components[i]);
        if (component_price <= 0) return 0.0;
        synthetic_price += component_price * weights[i];
    }
    
    return synthetic_price;
}

std::vector<std::string> ArbitrageEngine::find_triangular_cycles() {
    std::vector<std::string> cycles;
    for (const auto& triangle : triangular_pairs) {
        if (triangle.size() == 3) {
            std::string cycle = triangle[0] + "->" + triangle[1] + "->" + triangle[2] + "->" + triangle[0];
            cycles.push_back(cycle);
        }
    }
    return cycles;
}

std::vector<std::string> ArbitrageEngine::find_cross_asset_pairs() {
    std::vector<std::string> pairs;
    for (const auto& pair : cross_asset_pairs) {
        pairs.push_back(pair.first + "/" + pair.second);
    }
    return pairs;
}

std::vector<std::string> ArbitrageEngine::find_synthetic_asset_opportunities() {
    std::vector<std::string> opportunities;
    for (const auto& [synthetic_name, _] : synthetic_assets) {
        opportunities.push_back(synthetic_name);
    }
    return opportunities;
}

// Getter functions for true multi-leg arbitrage opportunities

std::vector<TriangularArbitrageOpportunity> ArbitrageEngine::get_triangular_opportunities() {
    std::lock_guard<std::mutex> lock(triangular_mutex);
    return triangular_opportunities;
}

std::vector<CrossAssetArbitrageOpportunity> ArbitrageEngine::get_cross_asset_opportunities() {
    std::lock_guard<std::mutex> lock(cross_asset_mutex);
    return cross_asset_opportunities;
}

std::vector<SyntheticAssetArbitrageOpportunity> ArbitrageEngine::get_synthetic_asset_opportunities() {
    std::lock_guard<std::mutex> lock(synthetic_asset_mutex);
    return synthetic_asset_opportunities;
}

// Print functions for true multi-leg arbitrage

void ArbitrageEngine::print_triangular_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(triangular_mutex);
    
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << "           TRIANGULAR ARBITRAGE SUMMARY" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    if (triangular_opportunities.empty()) {
        std::cout << "❌ No triangular arbitrage opportunities found." << std::endl;
        return;
    }
    
    std::cout << "✅ Found " << triangular_opportunities.size() << " triangular arbitrage opportunity(ies):" << std::endl;
    std::cout << std::endl;
    
    for (size_t i = 0; i < triangular_opportunities.size(); ++i) {
        const auto& opp = triangular_opportunities[i];
        std::cout << "🔸 OPPORTUNITY #" << (i + 1) << std::endl;
        std::cout << "   Exchange: " << opp.exchange << std::endl;
        std::cout << "   Cycle: " << opp.asset1 << " → " << opp.asset2 << " → " << opp.asset3 << " → " << opp.asset1 << std::endl;
        std::cout << "   Start: " << std::fixed << std::setprecision(8) << opp.asset1_amount << " " << opp.asset1 << std::endl;
        std::cout << "   Final: " << std::fixed << std::setprecision(8) << opp.final_asset1_amount << " " << opp.asset1 << std::endl;
        std::cout << "   Profit: " << std::fixed << std::setprecision(4) << opp.profit_percentage << "% ($" << std::setprecision(2) << opp.profit_amount << ")" << std::endl;
        std::cout << "   Trades: ";
        for (size_t j = 0; j < opp.trade_sequence.size(); ++j) {
            std::cout << opp.trade_sequence[j];
            if (j < opp.trade_sequence.size() - 1) std::cout << " → ";
        }
        std::cout << std::endl;
        if (i < triangular_opportunities.size() - 1) std::cout << std::endl;
    }
}

// Removed print_cross_exchange_multi_leg_summary function

void ArbitrageEngine::print_synthetic_asset_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(synthetic_asset_mutex);
    
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << "           SYNTHETIC ASSET ARBITRAGE SUMMARY" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    if (synthetic_asset_opportunities.empty()) {
        std::cout << "❌ No synthetic asset arbitrage opportunities found." << std::endl;
        return;
    }
    
    std::cout << "✅ Found " << synthetic_asset_opportunities.size() << " synthetic asset arbitrage opportunity(ies):" << std::endl;
    std::cout << std::endl;
    
    for (size_t i = 0; i < synthetic_asset_opportunities.size(); ++i) {
        const auto& opp = synthetic_asset_opportunities[i];
        std::cout << "🔸 OPPORTUNITY #" << (i + 1) << std::endl;
        std::cout << "   Exchange: " << opp.exchange << std::endl;
        std::cout << "   Synthetic Asset: " << opp.synthetic_asset << std::endl;
        std::cout << "   Real Asset: " << opp.real_asset << std::endl;
        std::cout << "   Synthetic Price: $" << std::fixed << std::setprecision(2) << opp.synthetic_price << std::endl;
        std::cout << "   Real Price: $" << std::fixed << std::setprecision(2) << opp.real_price << std::endl;
        std::cout << "   Price Difference: " << std::fixed << std::setprecision(4) << opp.price_difference_percentage << "% ($" << std::setprecision(2) << opp.price_difference << ")" << std::endl;
        std::cout << "   Strategy: " << opp.strategy_type << std::endl;
        std::cout << "   Components: ";
        for (size_t j = 0; j < opp.synthetic_components.size(); ++j) {
            std::cout << opp.synthetic_components[j] << "(" << std::fixed << std::setprecision(2) << opp.component_weights[j] << ")";
            if (j < opp.synthetic_components.size() - 1) std::cout << " + ";
        }
        std::cout << std::endl;
        if (i < synthetic_asset_opportunities.size() - 1) std::cout << std::endl;
    }
}

// Removed print_volatility_options_arbitrage_summary function

// NEW: Volatility Arbitrage Detection Functions

void ArbitrageEngine::detect_price_correlation_arbitrage() {
    std::lock_guard<std::mutex> lock(price_correlation_mutex);
    
    std::cout << "[PRICE CORRELATION] Starting price correlation arbitrage detection..." << std::endl;
    
    for (const auto& pair : correlation_pairs) {
        std::string asset1 = pair.first;
        std::string asset2 = pair.second;
        
        for (const auto& exchange : exchanges) {
            double price1 = get_price(exchange, asset1 + "usdt");
            double price2 = get_price(exchange, asset2 + "usdt");
            
            if (price1 > 0 && price2 > 0) {
                // Calculate price correlation arbitrage
                double correlation_arbitrage = calculate_price_correlation_arbitrage(asset1, asset2);
                
                if (correlation_arbitrage > min_volatility_spread) {
                    std::string strategy = "LONG_CORRELATION";
                    if (correlation_arbitrage < 0) {
                        strategy = "SHORT_CORRELATION";
                        correlation_arbitrage = std::abs(correlation_arbitrage);
                    }
                    
                    VolatilityArbitrageOpportunity opp(asset1 + "/" + asset2, strategy, 
                                                      correlation_arbitrage, 0.0, correlation_arbitrage, 
                                                      correlation_arbitrage);
                    
                    price_correlation_opportunities.push_back(opp);
                    
                    std::cout << "[PRICE CORRELATION ARBITRAGE FOUND] " << exchange << ": "
                              << asset1 << "/" << asset2 << " "
                              << "Strategy: " << strategy << " "
                              << "Profit: $" << correlation_arbitrage << std::endl;
                }
            }
        }
    }
}

void ArbitrageEngine::detect_synthetic_vs_real_arbitrage() {
    std::lock_guard<std::mutex> lock(synthetic_vs_real_mutex);
    
    std::cout << "[SYNTHETIC VS REAL] Starting synthetic vs real asset arbitrage detection..." << std::endl;
    
    for (const auto& pair : synthetic_real_pairs) {
        std::string synthetic_asset = pair.first;
        std::string real_asset = pair.second;
        
        for (const auto& exchange : exchanges) {
            // Get synthetic asset price
            auto it = synthetic_assets.find(synthetic_asset);
            if (it != synthetic_assets.end()) {
                std::vector<std::string> components = it->second.first;
                std::vector<double> weights = it->second.second;
                
                double synthetic_price = calculate_synthetic_asset_price(components, weights, exchange);
                double real_price = get_price(exchange, real_asset + "usdt");
                
                if (synthetic_price > 0 && real_price > 0) {
                    double synthetic_vs_real_arbitrage = calculate_synthetic_vs_real_arbitrage(synthetic_asset, real_asset);
                    
                    if (synthetic_vs_real_arbitrage > min_volatility_spread) {
                        std::string strategy = "LONG_SYNTHETIC";
                        if (synthetic_vs_real_arbitrage < 0) {
                            strategy = "SHORT_SYNTHETIC";
                            synthetic_vs_real_arbitrage = std::abs(synthetic_vs_real_arbitrage);
                        }
                        
                        VolatilityArbitrageOpportunity opp(synthetic_asset + "/" + real_asset, strategy,
                                                          synthetic_vs_real_arbitrage, 0.0, synthetic_vs_real_arbitrage,
                                                          synthetic_vs_real_arbitrage);
                        
                        synthetic_vs_real_opportunities.push_back(opp);
                        
                        std::cout << "[SYNTHETIC VS REAL ARBITRAGE FOUND] " << exchange << ": "
                                  << synthetic_asset << "($" << synthetic_price << ") vs "
                                  << real_asset << "($" << real_price << ") "
                                  << "Strategy: " << strategy << " "
                                  << "Profit: $" << synthetic_vs_real_arbitrage << std::endl;
                    }
                }
            }
        }
    }
}

// Volatility Arbitrage Helper Functions

double ArbitrageEngine::calculate_price_correlation_arbitrage(const std::string& asset1, const std::string& asset2) {
    // Calculate correlation between two assets
    std::lock_guard<std::mutex> hist_lock(price_history_mutex);
    
    auto it1 = price_history.find(asset1 + "usdt");
    auto it2 = price_history.find(asset2 + "usdt");
    
    if (it1 == price_history.end() || it2 == price_history.end()) return 0.0;
    
    const auto& prices1 = it1->second;
    const auto& prices2 = it2->second;
    
    if (prices1.size() < 10 || prices2.size() < 10) return 0.0;
    
    // Calculate correlation
    double correlation = calculate_correlation(prices1, prices2);
    
    // Return arbitrage opportunity based on correlation breakdown
    double normal_correlation = 0.8; // Expected correlation
    return correlation - normal_correlation;
}

double ArbitrageEngine::calculate_synthetic_vs_real_arbitrage(const std::string& synthetic_asset, const std::string& real_asset) {
    // Calculate price difference between synthetic and real asset
    auto it = synthetic_assets.find(synthetic_asset);
    if (it == synthetic_assets.end()) return 0.0;
    
    std::vector<std::string> components = it->second.first;
    std::vector<double> weights = it->second.second;
    
    double synthetic_price = 0.0;
    double real_price = 0.0;
    
    // Calculate synthetic price across all exchanges
    for (const auto& exchange : exchanges) {
        double synth_price = calculate_synthetic_asset_price(components, weights, exchange);
        double real_price_ex = get_price(exchange, real_asset + "usdt");
        
        if (synth_price > 0 && real_price_ex > 0) {
            synthetic_price = synth_price;
            real_price = real_price_ex;
            break;
        }
    }
    
    if (synthetic_price <= 0 || real_price <= 0) return 0.0;
    
    // Return price difference as arbitrage opportunity
    return synthetic_price - real_price;
}

std::vector<std::string> ArbitrageEngine::find_correlation_pairs() {
    std::vector<std::string> pairs;
    for (const auto& pair : correlation_pairs) {
        pairs.push_back(pair.first + "/" + pair.second);
    }
    return pairs;
}

std::vector<std::string> ArbitrageEngine::find_synthetic_real_pairs() {
    std::vector<std::string> pairs;
    for (const auto& pair : synthetic_real_pairs) {
        pairs.push_back(pair.first + "/" + pair.second);
    }
    return pairs;
}

// Getter functions for volatility arbitrage opportunities

std::vector<VolatilityArbitrageOpportunity> ArbitrageEngine::get_price_correlation_opportunities() {
    std::lock_guard<std::mutex> lock(price_correlation_mutex);
    return price_correlation_opportunities;
}

std::vector<VolatilityArbitrageOpportunity> ArbitrageEngine::get_synthetic_vs_real_opportunities() {
    std::lock_guard<std::mutex> lock(synthetic_vs_real_mutex);
    return synthetic_vs_real_opportunities;
}

// Print functions for volatility arbitrage

void ArbitrageEngine::print_price_correlation_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(price_correlation_mutex);
    
    std::cout << "\n=== PRICE CORRELATION ARBITRAGE SUMMARY ===" << std::endl;
    
    if (price_correlation_opportunities.empty()) {
        std::cout << "No price correlation arbitrage opportunities found." << std::endl;
        return;
    }
    
    for (const auto& opp : price_correlation_opportunities) {
        std::cout << "Symbol: " << opp.symbol << std::endl;
        std::cout << "  Strategy: " << opp.strategy << std::endl;
        std::cout << "  Implied Volatility: " << opp.implied_volatility << std::endl;
        std::cout << "  Volatility Spread: " << opp.volatility_spread << std::endl;
        std::cout << "  Expected Profit: $" << opp.expected_profit << std::endl;
        std::cout << "---" << std::endl;
    }
}

void ArbitrageEngine::print_synthetic_vs_real_arbitrage_summary() {
    std::lock_guard<std::mutex> lock(synthetic_vs_real_mutex);
    
    std::cout << "\n=== SYNTHETIC VS REAL ARBITRAGE SUMMARY ===" << std::endl;
    
    if (synthetic_vs_real_opportunities.empty()) {
        std::cout << "No synthetic vs real arbitrage opportunities found." << std::endl;
        return;
    }
    
    for (const auto& opp : synthetic_vs_real_opportunities) {
        std::cout << "Symbol: " << opp.symbol << std::endl;
        std::cout << "  Strategy: " << opp.strategy << std::endl;
        std::cout << "  Implied Volatility: " << opp.implied_volatility << std::endl;
        std::cout << "  Volatility Spread: " << opp.volatility_spread << std::endl;
        std::cout << "  Expected Profit: $" << opp.expected_profit << std::endl;
        std::cout << "---" << std::endl;
    }
}

void ArbitrageEngine::print_cross_asset_arbitrage_session_summary() {
    std::lock_guard<std::mutex> lock(cross_asset_mutex);
    std::cout << "\n================ CROSS-ASSET ARBITRAGE SESSION SUMMARY ================\n";
    if (cross_asset_opportunities.empty()) {
        std::cout << "❌ No cross-asset arbitrage opportunities found in this session." << std::endl;
        std::cout << "====================================================================\n";
        return;
    }
    std::cout << "✅ Found " << cross_asset_opportunities.size() << " cross-asset arbitrage opportunity(ies):\n\n";
    for (size_t i = 0; i < cross_asset_opportunities.size(); ++i) {
        const auto& opp = cross_asset_opportunities[i];
        std::cout << "🔸 OPPORTUNITY #" << (i + 1) << std::endl;
        std::cout << "   Assets: " << opp.asset1 << " ↔ " << opp.asset2 << std::endl;
        std::cout << "   Exchange 1: " << opp.exchange1 << std::endl;
        std::cout << "   Exchange 2: " << opp.exchange2 << std::endl;
        std::cout << "   Price 1: $" << std::fixed << std::setprecision(2) << opp.asset1_price << " (" << opp.asset1 << ")" << std::endl;
        std::cout << "   Price 2: $" << std::fixed << std::setprecision(2) << opp.asset2_price << " (" << opp.asset2 << ")" << std::endl;
        std::cout << "   Correlation Breakdown: " << std::fixed << std::setprecision(4) << opp.correlation_breakdown << std::endl;
        std::cout << "   Expected Profit: $" << std::fixed << std::setprecision(2) << opp.expected_profit << std::endl;
        std::cout << "   Strategy: " << opp.strategy_type << std::endl;
        if (i < cross_asset_opportunities.size() - 1) std::cout << std::endl;
    }
    std::cout << "====================================================================\n" << std::endl;
}

// Synthetic Perpetual Arbitrage Detection
void ArbitrageEngine::detect_synthetic_perpetual_arbitrage() {
    std::cout << "[SYNTHETIC PERPETUAL ARBITRAGE] Starting detection..." << std::endl;
    if (g_shutdown_requested.load()) return;

    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock(engine.data_mutex);
    
    if (engine.mark_fundings.empty()) {
        std::cout << "[SYNTHETIC PERPETUAL ARBITRAGE] No market data received yet." << std::endl;
        return;
    }
    
    std::cout << "[SYNTHETIC PERP DEBUG] Processing " << engine.mark_fundings.size() << " mark_fundings entries..." << std::endl;
    
    // Extract spot prices and perpetual data
    std::map<std::string, double> spot_prices;
    std::map<std::string, std::vector<std::pair<std::string, std::pair<double, double>>>> perp_data; // symbol -> [(exchange, (price, funding_rate))]
    
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::cout << "[SYNTHETIC PERP DEBUG] Processing key: " << key << " - Mark: " << mf.mark_price << ", Funding: " << (mf.funding_rate * 100) << "%" << std::endl;
        
        std::string key_lc = key;
        std::transform(key_lc.begin(), key_lc.end(), key_lc.begin(), ::tolower);
        
        std::string symbol;
        if (key_lc.find("btc") != std::string::npos) {
            symbol = "BTC";
        } else if (key_lc.find("eth") != std::string::npos) {
            symbol = "ETH";
        } else {
            continue;
        }
        
        std::string exchange;
        if (key_lc.find("binance") != std::string::npos) {
            exchange = "BINANCE";
        } else if (key_lc.find("bybit") != std::string::npos) {
            exchange = "BYBIT";
        } else if (key_lc.find("okx") != std::string::npos) {
            exchange = "OKX";
        } else {
            exchange = "UNKNOWN";
        }
        
        // Check if this is a perpetual (has funding rate > 0)
        if (mf.funding_rate > 0.0) {
            perp_data[symbol].push_back({exchange, {mf.mark_price, mf.funding_rate}});
            std::cout << "[SYNTHETIC PERP DEBUG] Added perp data: " << symbol << " on " << exchange << " - Price: $" << mf.mark_price << ", Funding: " << (mf.funding_rate * 100) << "%" << std::endl;
        } else {
            // This is spot data
            spot_prices[symbol] = mf.mark_price;
            std::cout << "[SYNTHETIC PERP DEBUG] Added spot data: " << symbol << " - Price: $" << mf.mark_price << std::endl;
        }
    }
    
    // Also get spot prices from orderbooks
    for (const auto& [key, ob] : engine.orderbooks) {
        std::string symbol;
        if (key.find("btcusdt") != std::string::npos || key.find("BTC") != std::string::npos) {
            symbol = "BTC";
        } else if (key.find("ethusdt") != std::string::npos || key.find("ETH") != std::string::npos) {
            symbol = "ETH";
        } else {
            continue;
        }
        
        if (!ob.bids.empty() && !ob.asks.empty()) {
            double mid_price = (ob.bids[0].first + ob.asks[0].first) / 2.0;
            spot_prices[symbol] = mid_price;
            std::cout << "[SYNTHETIC PERP DEBUG] Added orderbook spot: " << symbol << " - Price: $" << mid_price << std::endl;
        }
    }
    
    std::cout << "[SYNTHETIC PERP DEBUG] Found " << spot_prices.size() << " spot prices and " << perp_data.size() << " perpetual symbols" << std::endl;
    
    // Parameters for synthetic perpetual construction
    const double funding_periods_per_day = 3.0; // 8h funding periods
    const double holding_days = 1.0; // 1 day holding period
    const double min_spread_threshold = 0.0001; // 0.01% minimum spread
    const double max_spread_threshold = 0.05; // 5% maximum spread (filter out unrealistic spreads)
    
    // For each symbol, construct synthetic perpetual and compare to real perpetual
    for (const auto& [symbol, spot_price] : spot_prices) {
        if (perp_data.find(symbol) == perp_data.end()) {
            std::cout << "[SYNTHETIC PERP DEBUG] No perpetual data for " << symbol << std::endl;
            continue;
        }
        
        std::cout << "[SYNTHETIC PERP DEBUG] Analyzing " << symbol << " - Spot: $" << spot_price << std::endl;
        
        for (const auto& [exchange, perp_info] : perp_data[symbol]) {
            double real_perp_price = perp_info.first;
            double funding_rate = perp_info.second;
            
            // Validate data - skip if prices are invalid
            if (real_perp_price <= 0.0 || spot_price <= 0.0) {
                std::cout << "[SYNTHETIC PERP DEBUG] Skipping " << symbol << " on " << exchange << " - invalid prices (real_perp: $" << real_perp_price << ", spot: $" << spot_price << ")" << std::endl;
                continue;
            }
            
            // Construct synthetic perpetual: spot + expected funding over holding period
            double expected_funding = funding_rate * funding_periods_per_day * holding_days * spot_price;
            double synthetic_perp_price = spot_price + expected_funding;
            
            // Calculate spread between real and synthetic perpetual
            double spread = (real_perp_price - synthetic_perp_price) / synthetic_perp_price;
            
            std::cout << "[SYNTHETIC PERP DEBUG] " << symbol << " on " << exchange << ":" << std::endl;
            std::cout << "  Real perp: $" << real_perp_price << std::endl;
            std::cout << "  Synthetic perp: $" << synthetic_perp_price << " (spot $" << spot_price << " + funding $" << expected_funding << ")" << std::endl;
            std::cout << "  Funding rate: " << (funding_rate * 100) << "%" << std::endl;
            std::cout << "  Spread: " << (spread * 100) << "%" << std::endl;
            
            if (std::abs(spread) > min_spread_threshold && std::abs(spread) < max_spread_threshold) {
                std::cout << "*** SYNTHETIC PERPETUAL ARBITRAGE DETECTED! ***" << std::endl;
                std::cout << "  [SYMBOL] " << symbol << std::endl;
                std::cout << "  [EXCHANGE] " << exchange << std::endl;
                std::cout << "  [SPOT PRICE] $" << spot_price << std::endl;
                std::cout << "  [REAL PERP] $" << real_perp_price << std::endl;
                std::cout << "  [SYNTHETIC PERP] $" << synthetic_perp_price << " (spot + $" << expected_funding << " funding)" << std::endl;
                std::cout << "  [FUNDING RATE] " << (funding_rate * 100) << "%" << std::endl;
                std::cout << "  [SPREAD] " << (spread * 100) << "%" << std::endl;
                
                if (spread > 0) {
                    std::cout << "  [ACTION] Sell real perp @ $" << real_perp_price << ", buy synthetic (spot + funding) @ $" << synthetic_perp_price << std::endl;
                    std::cout << "  [STRATEGY] Long spot + short perp = synthetic short" << std::endl;
                } else {
                    std::cout << "  [ACTION] Buy real perp @ $" << real_perp_price << ", sell synthetic (spot + funding) @ $" << synthetic_perp_price << std::endl;
                    std::cout << "  [STRATEGY] Short spot + long perp = synthetic long" << std::endl;
                }
                std::cout << "---" << std::endl;
                
                // Create arbitrage opportunity
                std::string opp_symbol = symbol + "-SYNTHETIC-PERP-ARB";
                // More realistic profit calculation: spread * position_size
                double position_size = 10000.0; // $10k position size
                double profit = std::abs(spread) * position_size;
                
                ArbitrageOpportunity opp(
                    opp_symbol,
                    exchange + "(real perp)",
                    exchange + "(synthetic perp)",
                    real_perp_price,
                    synthetic_perp_price,
                    std::abs(spread) * 100,
                    profit
                );
                
                opportunities.push_back(opp);
                add_to_session_opportunities(opp);
            } else {
                std::cout << "  [NO ARBITRAGE] Spread " << (spread * 100) << "% below threshold " << (min_spread_threshold * 100) << "%" << std::endl;
            }
        }
    }
    
    std::cout << "[SYNTHETIC PERPETUAL ARBITRAGE] Detection complete." << std::endl;
}

void ArbitrageEngine::print_synthetic_arbitrage_session_summary() {
    std::lock_guard<std::mutex> lock(session_mutex);
    std::cout << "\n================ SYNTHETIC ARBITRAGE SESSION SUMMARY ================\n";
    
    // Count synthetic arbitrage opportunities
    int synthetic_count = 0;
    double total_profit = 0.0;
    
    for (const auto& opp : session_opportunities) {
        if (opp.symbol.find("SYNTHETIC-PERP-ARB") != std::string::npos) {
            synthetic_count++;
            total_profit += opp.potential_profit;
        }
    }
    
    if (synthetic_count == 0) {
        std::cout << "❌ No synthetic arbitrage opportunities found in this session." << std::endl;
        std::cout << "====================================================================\n";
        return;
    }
    
    std::cout << "✅ Found " << synthetic_count << " synthetic arbitrage opportunity(ies):\n\n";
    
    int opp_num = 1;
    for (const auto& opp : session_opportunities) {
        if (opp.symbol.find("SYNTHETIC-PERP-ARB") != std::string::npos) {
            std::cout << "🔸 OPPORTUNITY #" << opp_num << std::endl;
            std::cout << "   Symbol: " << opp.symbol << std::endl;
            std::cout << "   Buy:  " << opp.buy_exchange << " @ $" << std::fixed << std::setprecision(2) << opp.buy_price << std::endl;
            std::cout << "   Sell: " << opp.sell_exchange << " @ $" << std::fixed << std::setprecision(2) << opp.sell_price << std::endl;
            std::cout << "   Spread: " << std::fixed << std::setprecision(3) << opp.spread_percentage << "%" << std::endl;
            std::cout << "   Profit: $" << std::fixed << std::setprecision(2) << opp.potential_profit << std::endl;
            std::cout << "   Timestamp: " << std::fixed << std::setprecision(2) << opp.timestamp << std::endl;
            if (opp_num < synthetic_count) std::cout << "---" << std::endl;
            opp_num++;
        }
    }
    
    std::cout << "\n💰 Total Synthetic Arbitrage Profit: $" << std::fixed << std::setprecision(2) << total_profit << std::endl;
    std::cout << "====================================================================\n" << std::endl;
}

void ArbitrageEngine::print_volatility_arbitrage_session_summary() {
    std::lock_guard<std::mutex> lock(session_mutex);
    std::cout << "\n================ VOLATILITY ARBITRAGE SESSION SUMMARY ================\n";
    
    // Count volatility arbitrage opportunities
    int volatility_count = 0;
    double total_profit = 0.0;
    
    for (const auto& opp : session_opportunities) {
        if (opp.symbol.find("-VOL-ARB") != std::string::npos) {
            volatility_count++;
            total_profit += opp.potential_profit;
        }
    }
    
    if (volatility_count == 0) {
        std::cout << "❌ No volatility arbitrage opportunities found in this session." << std::endl;
        std::cout << "============================================================\n" << std::endl;
        return;
    }
    
    std::cout << "✅ Found " << volatility_count << " volatility arbitrage opportunities in this session!" << std::endl;
    std::cout << "💰 Total Volatility Arbitrage Profit: $" << std::fixed << std::setprecision(2) << total_profit << std::endl;
    std::cout << "\n📊 Session Details:" << std::endl;
    
    // Group by symbol for cleaner display
    std::map<std::string, std::vector<ArbitrageOpportunity>> grouped_opps;
    for (const auto& opp : session_opportunities) {
        if (opp.symbol.find("-VOL-ARB") != std::string::npos) {
            grouped_opps[opp.symbol].push_back(opp);
        }
    }
    
    for (const auto& [symbol, opportunities] : grouped_opps) {
        std::cout << "\n🔸 " << symbol << " - " << opportunities.size() << " opportunity(ies):" << std::endl;
        
        // Show first 3 opportunities for each symbol
        for (size_t i = 0; i < std::min(size_t(3), opportunities.size()); ++i) {
            const auto& opp = opportunities[i];
            std::cout << "   " << (i + 1) << ". Buy: " << opp.buy_exchange << " @ $" << std::fixed << std::setprecision(2) << opp.buy_price
                      << " | Sell: " << opp.sell_exchange << " @ $" << std::fixed << std::setprecision(2) << opp.sell_price
                      << " | Spread: " << std::fixed << std::setprecision(3) << opp.spread_percentage << "%"
                      << " | Profit: $" << std::fixed << std::setprecision(2) << opp.potential_profit
                      << " | Time: " << std::fixed << std::setprecision(2) << opp.timestamp << std::endl;
        }
        
        if (opportunities.size() > 3) {
            std::cout << "   ... and " << (opportunities.size() - 3) << " more opportunities" << std::endl;
        }
    }
    
    std::cout << "\n============================================================\n" << std::endl;
}