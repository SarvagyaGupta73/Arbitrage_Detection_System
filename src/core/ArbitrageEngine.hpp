#pragma once
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <chrono>
#include <iostream>
#include "SyntheticPricingEngine.hpp"
#include <iostream>
#include <deque>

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

// Options Contract Structure for Volatility Arbitrage
struct OptionsContract {
    std::string symbol;
    std::string exchange;
    double strike_price;
    double expiry_time;  // Time to expiry in years
    double call_premium;
    double put_premium;
    double implied_volatility;
    bool is_call;
    
    OptionsContract(const std::string& sym, const std::string& exch, double strike, 
                   double expiry, double call_p, double put_p, double iv, bool call)
        : symbol(sym), exchange(exch), strike_price(strike), expiry_time(expiry),
          call_premium(call_p), put_premium(put_p), implied_volatility(iv), is_call(call) {}
    
    // Default constructor for map operations
    OptionsContract() : symbol(""), exchange(""), strike_price(0.0), expiry_time(0.0),
                       call_premium(0.0), put_premium(0.0), implied_volatility(0.0), is_call(false) {}
};

// Volatility Arbitrage Opportunity Structure
struct VolatilityArbitrageOpportunity {
    std::string symbol;
    std::string strategy;  // "LONG_VOL" or "SHORT_VOL"
    double implied_volatility;
    double realized_volatility;
    double volatility_spread;
    double expected_profit;
    double delta_hedge_ratio;
    std::vector<OptionsContract> options_legs;
    double timestamp;
    
    VolatilityArbitrageOpportunity(const std::string& sym, const std::string& strat,
                                  double iv, double rv, double spread, double profit)
        : symbol(sym), strategy(strat), implied_volatility(iv), realized_volatility(rv),
          volatility_spread(spread), expected_profit(profit), delta_hedge_ratio(0.0),
          timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count()) {}
};

// Cross-Asset Arbitrage Opportunity Structure
struct CrossAssetArbitrageOpportunity {
    std::string asset1;
    std::string asset2;
    std::string exchange1;
    std::string exchange2;
    double asset1_price;
    double asset2_price;
    double correlation_breakdown;
    double expected_profit;
    std::string strategy_type;  // "CORRELATION_BREAKDOWN", "PAIR_TRADING", "TRIANGULAR"
    double timestamp;
    
    CrossAssetArbitrageOpportunity(const std::string& a1, const std::string& a2,
                                  const std::string& ex1, const std::string& ex2,
                                  double p1, double p2, double corr, double profit,
                                  const std::string& strat)
        : asset1(a1), asset2(a2), exchange1(ex1), exchange2(ex2),
          asset1_price(p1), asset2_price(p2), correlation_breakdown(corr),
          expected_profit(profit), strategy_type(strat),
          timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count()) {}
};

// Multi-Leg Options Strategy Structure
struct MultiLegOptionsStrategy {
    std::string strategy_name;  // "BUTTERFLY", "IRON_CONDOR", "STRANGLE"
    std::vector<OptionsContract> legs;
    double net_premium;
    double max_profit;
    double max_loss;
    double break_even_points[2];  // For strategies with 2 break-even points
    double timestamp;
    
    MultiLegOptionsStrategy(const std::string& name, const std::vector<OptionsContract>& options_legs)
        : strategy_name(name), legs(options_legs), net_premium(0.0), max_profit(0.0), max_loss(0.0),
          timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count()) {
        break_even_points[0] = 0.0;
        break_even_points[1] = 0.0;
    }
};

// Multi-Leg Arbitrage Opportunity Structure
struct MultiLegArbitrageOpportunity {
    std::string strategy_name;
    std::string underlying_asset;
    std::vector<std::string> exchanges;
    std::vector<OptionsContract> options_legs;
    std::vector<double> spot_legs;  // For spot/futures legs
    double net_premium;
    double expected_profit;
    double max_profit;
    double max_loss;
    double probability_of_profit;
    std::string arbitrage_type;  // "OPTIONS_SPREAD", "SPOT_OPTIONS", "FUTURES_OPTIONS"
    double timestamp;
    
    MultiLegArbitrageOpportunity(const std::string& name, const std::string& asset,
                                const std::vector<std::string>& exs,
                                const std::vector<OptionsContract>& legs,
                                double premium, double profit, double max_p, double max_l,
                                const std::string& type)
        : strategy_name(name), underlying_asset(asset), exchanges(exs), options_legs(legs),
          net_premium(premium), expected_profit(profit), max_profit(max_p), max_loss(max_l),
          probability_of_profit(0.0), arbitrage_type(type),
          timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count()) {}
};

// True Multi-Leg Arbitrage Structures
struct TriangularArbitrageOpportunity {
    std::string asset1;  // e.g., "BTC"
    std::string asset2;  // e.g., "ETH" 
    std::string asset3;  // e.g., "USDT"
    std::string exchange;
    double asset1_amount;  // Starting amount
    double asset2_amount;  // After first trade
    double asset3_amount;  // After second trade
    double final_asset1_amount;  // After third trade
    double profit_amount;
    double profit_percentage;
    std::vector<std::string> trade_sequence;  // ["BTC->ETH", "ETH->USDT", "USDT->BTC"]
    double timestamp;
    
    TriangularArbitrageOpportunity(const std::string& a1, const std::string& a2, const std::string& a3,
                                  const std::string& exch, double a1_amt, double a2_amt, double a3_amt,
                                  double final_amt, double profit, double profit_pct,
                                  const std::vector<std::string>& sequence)
        : asset1(a1), asset2(a2), asset3(a3), exchange(exch), asset1_amount(a1_amt), asset2_amount(a2_amt),
          asset3_amount(a3_amt), final_asset1_amount(final_amt), profit_amount(profit), profit_percentage(profit_pct),
          trade_sequence(sequence), timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count()) {}
};

struct SyntheticAssetArbitrageOpportunity {
    std::string synthetic_asset;  // e.g., "Synthetic_BTC"
    std::string real_asset;       // e.g., "BTC"
    std::string exchange;
    double synthetic_price;
    double real_price;
    double price_difference;
    double price_difference_percentage;
    std::vector<std::string> synthetic_components;  // e.g., ["ETH", "BTC/ETH"]
    std::vector<double> component_weights;
    double profit_amount;
    double profit_percentage;
    std::string strategy_type;  // "SPOT_FUTURES", "OPTIONS_SYNTHETIC", "BASKET_SYNTHETIC"
    double timestamp;
    
    SyntheticAssetArbitrageOpportunity(const std::string& synth_a, const std::string& real_a,
                                      const std::string& exch, double synth_p, double real_p,
                                      double diff, double diff_pct, const std::vector<std::string>& components,
                                      const std::vector<double>& weights, double profit, double profit_pct,
                                      const std::string& strategy)
        : synthetic_asset(synth_a), real_asset(real_a), exchange(exch), synthetic_price(synth_p),
          real_price(real_p), price_difference(diff), price_difference_percentage(diff_pct),
          synthetic_components(components), component_weights(weights), profit_amount(profit),
          profit_percentage(profit_pct), strategy_type(strategy), timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count()) {}
};

class ArbitrageEngine {
public:
    static ArbitrageEngine& instance();
    
    // Configuration
    double min_spread_threshold = 0.001;  // 0.001% minimum spread (very low for testing)
    double min_profit_threshold = 0.0001;  // $0.0001 minimum profit (extremely low threshold)
    double trading_fee_percentage = 0.0001; // 0.0001% trading fee (extremely low for testing)
    double slippage_percentage = 0.0001;  // 0.0001% slippage (extremely low for testing)
    
    // Volatility arbitrage specific configuration
    double min_volatility_spread = 0.001;  // 0.1% minimum volatility spread (very low for testing)
    double volatility_lookback_days = 2;   // 2 days for realized volatility calculation (faster detection)
    
    // Cross-asset arbitrage configuration
    double min_correlation_threshold = 0.7;  // Minimum correlation for pair trading
    double correlation_lookback_days = 10;   // Days for correlation calculation
    double min_cross_asset_spread = 0.00001;   // 0.001% minimum spread for cross-asset/triangular arbitrage (lowered)
    
    // True multi-leg arbitrage configuration
    double min_triangular_profit_threshold = 0.0001;  // Minimum profit for triangular arbitrage
    double min_cross_exchange_profit_threshold = 0.0001;  // Minimum profit for cross-exchange arbitrage
    double min_synthetic_asset_profit_threshold = 0.0001;  // Minimum profit for synthetic asset arbitrage
    
    // Arbitrage detection methods
    void detect_cross_exchange_arbitrage();
    void detect_statistical_arbitrage();
    void detect_funding_rate_arbitrage();
    void detect_basis_arbitrage();
    void detect_synthetic_derivatives_arbitrage();
    void detect_volatility_arbitrage();  // Volatility arbitrage detection
    void detect_synthetic_perpetual_arbitrage();
    
    // Multi-Leg Arbitrage Detection
    void detect_triangular_arbitrage();           // A → B → C → A
    void detect_cross_asset_arbitrage();          // Cross-asset correlation arbitrage
    void detect_synthetic_asset_arbitrage();      // Synthetic vs Real asset
    
    // Volatility Arbitrage Detection
    void detect_price_correlation_arbitrage();    // Asset correlation breakdown arbitrage
    void detect_synthetic_vs_real_arbitrage();    // Synthetic vs real asset arbitrage
    
    void run_all_arbitrage_detection();
    std::vector<ArbitrageOpportunity> get_arbitrage_opportunities();
    
    // Price tracking
    void update_price(const std::string& exchange, const std::string& symbol, double price);
    double get_price(const std::string& exchange, const std::string& symbol);
    
    // Utility functions
    double calculate_spread_percentage(double buy_price, double sell_price);
    double calculate_profit(double buy_price, double sell_price, double quantity = 1.0);
    bool is_profitable_after_fees(double buy_price, double sell_price);
    
    // Statistical arbitrage helper functions
    double calculate_mean(const std::deque<double>& prices);
    double calculate_stddev(const std::deque<double>& prices, double mean);
    double calculate_zscore(double current_price, double mean, double stddev);
    
    // Volatility arbitrage helper functions
    double calculate_realized_volatility(const std::deque<double>& prices, int lookback_days = 30);
    double calculate_black_scholes_delta(double spot_price, double strike_price, double time_to_expiry, 
                                       double risk_free_rate, double volatility, bool is_call);
    double calculate_straddle_premium(double call_premium, double put_premium);
    std::vector<OptionsContract> create_synthetic_options_data(const std::string& symbol, double spot_price);
    
    // Cross-asset arbitrage helper functions
    double calculate_correlation(const std::deque<double>& prices1, const std::deque<double>& prices2);
    double calculate_pair_trading_signal(const std::string& asset1, const std::string& asset2);
    double calculate_triangular_arbitrage(const std::string& asset1, const std::string& asset2, const std::string& asset3);
    std::vector<std::string> get_available_assets();
    
    // Multi-Leg Arbitrage Helper Functions
    double calculate_triangular_profit(const std::string& asset1, const std::string& asset2, const std::string& asset3,
                                     const std::string& exchange, double start_amount);
    double calculate_cross_asset_correlation(const std::string& asset1, const std::string& asset2);
    double calculate_synthetic_asset_price(const std::vector<std::string>& components,
                                         const std::vector<double>& weights, const std::string& exchange);
    std::vector<std::string> find_triangular_cycles();
    std::vector<std::string> find_cross_asset_pairs();
    std::vector<std::string> find_synthetic_asset_opportunities();
    
    // Volatility Arbitrage Helper Functions
    double calculate_price_correlation_arbitrage(const std::string& asset1, const std::string& asset2);
    double calculate_synthetic_vs_real_arbitrage(const std::string& synthetic_asset, const std::string& real_asset);
    std::vector<std::string> find_correlation_pairs();
    std::vector<std::string> find_synthetic_real_pairs();
    
    // Get multi-leg arbitrage opportunities
    std::vector<TriangularArbitrageOpportunity> get_triangular_opportunities();
    std::vector<CrossAssetArbitrageOpportunity> get_cross_asset_opportunities();
    std::vector<SyntheticAssetArbitrageOpportunity> get_synthetic_asset_opportunities();
    
    // Get volatility arbitrage opportunities
    std::vector<VolatilityArbitrageOpportunity> get_price_correlation_opportunities();
    std::vector<VolatilityArbitrageOpportunity> get_synthetic_vs_real_opportunities();
    
    // Print functions
    void print_arbitrage_opportunities();
    void print_session_summary();
    void print_cross_exchange_summary();
    void add_to_session_opportunities(const ArbitrageOpportunity& opp);
    void print_funding_rate_arbitrage_summary();
    void print_basis_arbitrage_summary();
    void print_statistical_arbitrage_summary();
    void print_volatility_arbitrage_summary();
    void print_volatility_arbitrage_session_summary();
    
    // Print multi-leg arbitrage summaries
    void print_triangular_arbitrage_summary();
    void print_cross_asset_arbitrage_summary();
    void print_synthetic_asset_arbitrage_summary();
    void print_cross_asset_arbitrage_session_summary();
    void print_synthetic_arbitrage_session_summary();
    
    // Print volatility arbitrage summaries
    void print_price_correlation_arbitrage_summary();
    void print_synthetic_vs_real_arbitrage_summary();

private:
    ArbitrageEngine() = default;
    ArbitrageEngine(const ArbitrageEngine&) = delete;
    ArbitrageEngine& operator=(const ArbitrageEngine&) = delete;
    
    // Price storage
    std::map<std::string, double> prices;
    std::mutex prices_mutex;
    
    // Price history for statistical analysis
    static constexpr size_t MAX_HISTORY_SIZE = 100;
    std::map<std::string, std::deque<double>> price_history;
    std::mutex price_history_mutex;
    
    // Arbitrage opportunities storage
    std::vector<ArbitrageOpportunity> opportunities;
    std::mutex opportunities_mutex;
    
    // Session tracking
    std::vector<ArbitrageOpportunity> session_opportunities;
    std::mutex session_mutex;
    
    // Volatility arbitrage opportunities
    std::vector<VolatilityArbitrageOpportunity> volatility_opportunities;
    std::mutex volatility_mutex;
    
    // Cross-asset arbitrage opportunities
    std::vector<CrossAssetArbitrageOpportunity> cross_asset_opportunities;
    std::mutex cross_asset_mutex;
    
    // Multi-leg arbitrage opportunities
    std::vector<TriangularArbitrageOpportunity> triangular_opportunities;
    std::mutex triangular_mutex;
    
    std::vector<SyntheticAssetArbitrageOpportunity> synthetic_asset_opportunities;
    std::mutex synthetic_asset_mutex;
    
    // Volatility arbitrage opportunities
    std::vector<VolatilityArbitrageOpportunity> price_correlation_opportunities;
    std::mutex price_correlation_mutex;
    
    std::vector<VolatilityArbitrageOpportunity> synthetic_vs_real_opportunities;
    std::mutex synthetic_vs_real_mutex;
    
    // Available exchanges and symbols
    std::vector<std::string> exchanges = {"BINANCE", "OKX", "BYBIT"};
    std::vector<std::string> symbols = {"btcusdt", "ethusdt", "bnbusdt"};
    
    // Available assets for multi-leg arbitrage
    std::vector<std::string> assets = {"BTC", "ETH", "USDT", "USDC", "BNB", "ADA", "DOT", "LINK", "btcusdt", "ethusdt", "bnbusdt", "btc-usdt-swap", "eth-usdt-swap", "bnb-usdt-swap"};
    
    // Triangular arbitrage pairs
    std::vector<std::vector<std::string>> triangular_pairs = {
        {"BTC", "ETH", "USDT"},
        {"BTC", "BNB", "USDT"},
        {"ETH", "BNB", "USDT"},
        {"BTC", "ADA", "USDT"},
        {"ETH", "ADA", "USDT"}
    };
    
    // Cross-asset correlation pairs
    std::vector<std::pair<std::string, std::string>> cross_asset_pairs = {
        {"BTC", "ETH"},
        {"BTC", "BNB"},
        {"ETH", "BNB"},
        {"BTC", "ADA"},
        {"ETH", "ADA"}
    };
    
    // Synthetic asset definitions
    std::map<std::string, std::pair<std::vector<std::string>, std::vector<double>>> synthetic_assets = {
        {"Synthetic_BTC", {{"ETH", "BTC/ETH"}, {0.5, 0.5}}},
        {"Synthetic_ETH", {{"BTC", "ETH/BTC"}, {0.5, 0.5}}},
        {"Synthetic_USDT", {{"BTC", "USDT/BTC"}, {0.5, 0.5}}}
    };
    
    // Volatility correlation pairs
    std::vector<std::pair<std::string, std::string>> correlation_pairs = {
        {"BTC", "ETH"},
        {"BTC", "BNB"},
        {"ETH", "BNB"}
    };
    
    // Synthetic vs real asset pairs
    std::vector<std::pair<std::string, std::string>> synthetic_real_pairs = {
        {"Synthetic_BTC", "BTC"},
        {"Synthetic_ETH", "ETH"},
        {"Synthetic_USDT", "USDT"}
    };
}; 