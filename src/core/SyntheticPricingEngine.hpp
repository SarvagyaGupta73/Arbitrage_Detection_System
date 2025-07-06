#pragma once
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <chrono>
#include <iostream>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <memory>

// Forward declarations
struct SyntheticInstrument;
struct PricingModel;
struct ArbitrageLeg;
struct MispricingSignal;

// Synthetic Instrument Types
enum class SyntheticType {
    PERPETUAL_SWAP,
    FUTURES_CONTRACT,
    OPTIONS_CONTRACT,
    BASKET_PORTFOLIO,
    RATIO_SPREAD,
    CROSS_EXCHANGE_SYNTHETIC
};

// Pricing Model Types
enum class PricingModelType {
    FUNDING_RATE_MODEL,
    COST_OF_CARRY_MODEL,
    BLACK_SCHOLES_MODEL,
    STATISTICAL_MODEL,
    BASIS_MODEL
};

// Synthetic Instrument Structure
struct SyntheticInstrument {
    std::string id;
    std::string name;
    SyntheticType type;
    std::vector<std::string> underlying_assets;
    std::vector<double> weights;
    double current_price;
    double theoretical_price;
    double mispricing_amount;
    double mispricing_percentage;
    std::chrono::system_clock::time_point last_update;
    
    // Perpetual swap specific fields
    double funding_rate;
    double mark_price;
    double index_price;
    
    // Futures specific fields
    double cost_of_carry;
    double time_to_expiry;
    double risk_free_rate;
    
    // Options specific fields
    double implied_volatility;
    double strike_price;
    double time_value;
    double intrinsic_value;
    
    // Default constructor
    SyntheticInstrument()
        : id(), name(), type(SyntheticType::PERPETUAL_SWAP), current_price(0.0), theoretical_price(0.0),
          mispricing_amount(0.0), mispricing_percentage(0.0), funding_rate(0.0), mark_price(0.0),
          index_price(0.0), cost_of_carry(0.0), time_to_expiry(0.0), risk_free_rate(0.02),
          implied_volatility(0.0), strike_price(0.0), time_value(0.0), intrinsic_value(0.0),
          last_update(std::chrono::system_clock::now()) {}
    
    SyntheticInstrument(const std::string& instrument_id, const std::string& instrument_name, 
                       SyntheticType instrument_type)
        : id(instrument_id), name(instrument_name), type(instrument_type), 
          current_price(0.0), theoretical_price(0.0), mispricing_amount(0.0), 
          mispricing_percentage(0.0), funding_rate(0.0), mark_price(0.0), 
          index_price(0.0), cost_of_carry(0.0), time_to_expiry(0.0), 
          risk_free_rate(0.02), implied_volatility(0.0), strike_price(0.0),
          time_value(0.0), intrinsic_value(0.0), last_update(std::chrono::system_clock::now()) {}
};

// Pricing Model Structure
struct PricingModel {
    std::string id;
    PricingModelType type;
    std::map<std::string, double> parameters;
    double last_calculation_time;
    
    PricingModel(const std::string& model_id, PricingModelType model_type)
        : id(model_id), type(model_type), last_calculation_time(0.0) {}
    
    virtual double calculate_theoretical_price(const SyntheticInstrument& instrument) = 0;
    virtual ~PricingModel() = default;
};

// Arbitrage Leg Structure
struct ArbitrageLeg {
    std::string instrument_id;
    std::string exchange;
    double quantity;
    double price;
    bool is_long;
    double notional_value;
    double margin_requirement;
    double transaction_cost;
    
    ArbitrageLeg(const std::string& inst_id, const std::string& exch, 
                 double qty, double prc, bool long_position)
        : instrument_id(inst_id), exchange(exch), quantity(qty), price(prc), 
          is_long(long_position), notional_value(qty * prc), margin_requirement(0.0), 
          transaction_cost(0.0) {}
};

// Mispricing Signal Structure
struct MispricingSignal {
    std::string synthetic_id;
    std::string signal_type;
    double mispricing_amount;
    double mispricing_percentage;
    double confidence_score;
    std::vector<ArbitrageLeg> optimal_legs;
    double expected_profit;
    double max_drawdown;
    double sharpe_ratio;
    std::chrono::system_clock::time_point signal_time;
    
    MispricingSignal(const std::string& synth_id, const std::string& type, 
                     double amount, double percentage)
        : synthetic_id(synth_id), signal_type(type), mispricing_amount(amount),
          mispricing_percentage(percentage), confidence_score(0.0), expected_profit(0.0),
          max_drawdown(0.0), sharpe_ratio(0.0) {}
};

// Funding Rate Pricing Model
class FundingRateModel : public PricingModel {
public:
    FundingRateModel() : PricingModel("funding_rate_model", PricingModelType::FUNDING_RATE_MODEL) {}
    
    double calculate_theoretical_price(const SyntheticInstrument& instrument) override {
        if (instrument.type != SyntheticType::PERPETUAL_SWAP) return 0.0;
        
        // Perpetual swap pricing: Spot + Funding Rate Adjustment
        double spot_price = instrument.index_price;
        double funding_rate = instrument.funding_rate;
        double time_to_funding = 8.0 / 24.0; // Assuming 8 hours to next funding
        
        // Theoretical price = Spot * (1 + funding_rate * time_to_funding)
        return spot_price * (1 + funding_rate * time_to_funding);
    }
};

// Cost of Carry Pricing Model
class CostOfCarryModel : public PricingModel {
public:
    CostOfCarryModel() : PricingModel("cost_of_carry_model", PricingModelType::COST_OF_CARRY_MODEL) {}
    
    double calculate_theoretical_price(const SyntheticInstrument& instrument) override {
        if (instrument.type != SyntheticType::FUTURES_CONTRACT) return 0.0;
        
        // Futures pricing: Spot * e^(r*t) - Cost of Carry
        double spot_price = instrument.index_price;
        double risk_free_rate = instrument.risk_free_rate;
        double time_to_expiry = instrument.time_to_expiry;
        double cost_of_carry = instrument.cost_of_carry;
        
        // Theoretical price = Spot * e^((r - c)*t)
        return spot_price * exp((risk_free_rate - cost_of_carry) * time_to_expiry);
    }
};

// Black-Scholes Options Pricing Model
class BlackScholesModel : public PricingModel {
public:
    BlackScholesModel() : PricingModel("black_scholes_model", PricingModelType::BLACK_SCHOLES_MODEL) {}
    
    double calculate_theoretical_price(const SyntheticInstrument& instrument) override {
        if (instrument.type != SyntheticType::OPTIONS_CONTRACT) return 0.0;
        
        // Black-Scholes options pricing
        double spot_price = instrument.index_price;
        double strike_price = instrument.strike_price;
        double time_to_expiry = instrument.time_to_expiry;
        double risk_free_rate = instrument.risk_free_rate;
        double volatility = instrument.implied_volatility;
        
        // Simplified Black-Scholes for call option
        double d1 = (log(spot_price / strike_price) + (risk_free_rate + 0.5 * volatility * volatility) * time_to_expiry) / (volatility * sqrt(time_to_expiry));
        double d2 = d1 - volatility * sqrt(time_to_expiry);
        
        // Call option price
        double call_price = spot_price * normal_cdf(d1) - strike_price * exp(-risk_free_rate * time_to_expiry) * normal_cdf(d2);
        
        return call_price;
    }
    
private:
    double normal_cdf(double x) {
        return 0.5 * (1 + erf(x / sqrt(2)));
    }
};

// Main Synthetic Derivatives Engine Class
class SyntheticDerivativesEngine {
public:
    static SyntheticDerivativesEngine& instance();
    
    // Configuration
    double min_mispricing_threshold = 0.1; // 0.1% minimum mispricing
    double max_position_size = 100000.0; // $100k max position
    double risk_free_rate = 0.02; // 2% risk-free rate
    double volatility_lookback_days = 30; // 30 days for volatility calculation
    
    // Synthetic Instrument Management
    void create_synthetic_instrument(const std::string& id, const std::string& name, 
                                   SyntheticType type, const std::vector<std::string>& assets = {},
                                   const std::vector<double>& weights = {});
    void update_synthetic_price(const std::string& id, double price);
    void update_funding_rate(const std::string& id, double funding_rate);
    void update_mark_price(const std::string& id, double mark_price);
    void update_index_price(const std::string& id, double index_price);
    
    // Pricing Model Management
    void register_pricing_model(const std::string& synthetic_id, std::shared_ptr<PricingModel> model);
    double calculate_theoretical_price(const std::string& synthetic_id);
    
    // Real Market Data Integration
    void update_from_real_market_data();
    void sync_funding_rates_from_exchanges();
    void sync_mark_prices_from_exchanges();
    void sync_index_prices_from_exchanges();
    
    // Funding Rate Arbitrage
    void detect_funding_rate_arbitrage();
    std::vector<MispricingSignal> get_funding_rate_signals();
    double calculate_funding_rate_profit(const std::string& exchange1, const std::string& exchange2, const std::string& symbol);
    
    // Mispricing Detection
    void detect_mispricing();
    std::vector<MispricingSignal> get_mispricing_signals();
    void analyze_cross_exchange_synthetic_pricing();
    
    // Arbitrage Leg Optimization
    std::vector<ArbitrageLeg> optimize_arbitrage_legs(const MispricingSignal& signal);
    double calculate_optimal_position_size(const MispricingSignal& signal);
    double calculate_risk_adjusted_return(const std::vector<ArbitrageLeg>& legs);
    
    // Statistical Arbitrage
    void generate_statistical_signals();
    double calculate_basis_spread(const std::string& synthetic_id);
    double calculate_funding_rate_arbitrage(const std::string& synthetic_id);
    
    // Reporting and Analysis
    void print_synthetic_instruments();
    void print_mispricing_signals();
    void print_arbitrage_opportunities();
    void generate_performance_report();
    
private:
    SyntheticDerivativesEngine() = default;
    SyntheticDerivativesEngine(const SyntheticDerivativesEngine&) = delete;
    SyntheticDerivativesEngine& operator=(const SyntheticDerivativesEngine&) = delete;
    
    // Data storage
    std::map<std::string, SyntheticInstrument> synthetic_instruments;
    std::map<std::string, std::shared_ptr<PricingModel>> pricing_models;
    std::vector<MispricingSignal> mispricing_signals;
    std::vector<MispricingSignal> historical_signals;
    
    // Mutex for thread safety
    std::mutex instruments_mutex;
    std::mutex signals_mutex;
    std::mutex models_mutex;
    
    // Utility functions
    double calculate_volatility(const std::string& asset_id, int lookback_days = 30);
    double calculate_correlation(const std::string& asset1, const std::string& asset2);
    double calculate_sharpe_ratio(const std::vector<double>& returns);
    double calculate_max_drawdown(const std::vector<double>& equity_curve);
}; 