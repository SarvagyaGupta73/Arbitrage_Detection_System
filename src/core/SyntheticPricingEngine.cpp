#include "SyntheticPricingEngine.hpp"
#include <iomanip>
#include <sstream>
#include <random>
#include <memory>
#include <atomic>
#include "core/Engine.hpp"

// External global shutdown flag
extern std::atomic<bool> g_shutdown_requested;

SyntheticDerivativesEngine& SyntheticDerivativesEngine::instance() {
    static SyntheticDerivativesEngine instance;
    return instance;
}

// Synthetic Instrument Management
void SyntheticDerivativesEngine::create_synthetic_instrument(const std::string& id, const std::string& name, 
                                                           SyntheticType type, const std::vector<std::string>& assets,
                                                           const std::vector<double>& weights) {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    SyntheticInstrument instrument(id, name, type);
    instrument.underlying_assets = assets;
    instrument.weights = weights;
    instrument.last_update = std::chrono::system_clock::now();
    
    synthetic_instruments[id] = instrument;
    
    std::cout << "[SYNTHETIC ENGINE] Created synthetic instrument: " << name << " (ID: " << id << ")" << std::endl;
}

void SyntheticDerivativesEngine::update_synthetic_price(const std::string& id, double price) {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto it = synthetic_instruments.find(id);
    if (it != synthetic_instruments.end()) {
        it->second.current_price = price;
        it->second.last_update = std::chrono::system_clock::now();
        
        // Calculate theoretical price and mispricing
        double theoretical = calculate_theoretical_price(id);
        it->second.theoretical_price = theoretical;
        it->second.mispricing_amount = price - theoretical;
        it->second.mispricing_percentage = (theoretical > 0) ? (it->second.mispricing_amount / theoretical) * 100.0 : 0.0;
        
        std::cout << "[SYNTHETIC ENGINE] Updated " << id << " price: $" << price 
                  << " (theoretical: $" << theoretical << ", mispricing: " << it->second.mispricing_percentage << "%)" << std::endl;
    }
}

void SyntheticDerivativesEngine::update_funding_rate(const std::string& id, double funding_rate) {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto it = synthetic_instruments.find(id);
    if (it != synthetic_instruments.end()) {
        it->second.funding_rate = funding_rate;
        std::cout << "[SYNTHETIC ENGINE] Updated " << id << " funding rate: " << (funding_rate * 100) << "%" << std::endl;
    }
}

void SyntheticDerivativesEngine::update_mark_price(const std::string& id, double mark_price) {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto it = synthetic_instruments.find(id);
    if (it != synthetic_instruments.end()) {
        it->second.mark_price = mark_price;
        std::cout << "[SYNTHETIC ENGINE] Updated " << id << " mark price: $" << mark_price << std::endl;
    }
}

void SyntheticDerivativesEngine::update_index_price(const std::string& id, double index_price) {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto it = synthetic_instruments.find(id);
    if (it != synthetic_instruments.end()) {
        it->second.index_price = index_price;
        std::cout << "[SYNTHETIC ENGINE] Updated " << id << " index price: $" << index_price << std::endl;
    }
}

// Pricing Model Management
void SyntheticDerivativesEngine::register_pricing_model(const std::string& synthetic_id, std::shared_ptr<PricingModel> model) {
    std::lock_guard<std::mutex> lock(models_mutex);
    
    pricing_models[synthetic_id] = model;
    std::cout << "[SYNTHETIC ENGINE] Registered pricing model for " << synthetic_id << std::endl;
}

double SyntheticDerivativesEngine::calculate_theoretical_price(const std::string& synthetic_id) {
    std::lock_guard<std::mutex> lock(models_mutex);
    
    auto model_it = pricing_models.find(synthetic_id);
    if (model_it == pricing_models.end()) {
        return 0.0;
    }
    
    std::lock_guard<std::mutex> lock_instruments(instruments_mutex);
    auto instrument_it = synthetic_instruments.find(synthetic_id);
    if (instrument_it == synthetic_instruments.end()) {
        return 0.0;
    }
    
    return model_it->second->calculate_theoretical_price(instrument_it->second);
}

// Mispricing Detection
void SyntheticDerivativesEngine::detect_mispricing() {
    // Check shutdown flag first
    if (g_shutdown_requested.load()) {
        return;
    }
    
    std::lock_guard<std::mutex> lock_signals(signals_mutex);
    std::lock_guard<std::mutex> lock_instruments(instruments_mutex);
    
    mispricing_signals.clear();
    
    for (const auto& [id, instrument] : synthetic_instruments) {
        // Check shutdown flag in the loop
        if (g_shutdown_requested.load()) {
            return;
        }
        
        if (std::abs(instrument.mispricing_percentage) >= min_mispricing_threshold) {
            std::string signal_type = (instrument.mispricing_amount > 0) ? "OVERPRICED" : "UNDERPRICED";
            
            MispricingSignal signal(id, signal_type, instrument.mispricing_amount, 
                                   instrument.mispricing_percentage);
            signal.signal_time = std::chrono::system_clock::now();
            
            // Calculate confidence score based on mispricing magnitude
            signal.confidence_score = std::min(1.0, std::abs(instrument.mispricing_percentage) / 1.0);
            
            // Optimize arbitrage legs
            signal.optimal_legs = optimize_arbitrage_legs(signal);
            
            // Calculate expected profit and risk metrics
            signal.expected_profit = calculate_optimal_position_size(signal);
            signal.sharpe_ratio = calculate_risk_adjusted_return(signal.optimal_legs);
            
            mispricing_signals.push_back(signal);
            
            std::cout << "[SYNTHETIC ENGINE] Mispricing detected: " << id << " is " << signal_type 
                      << " by " << std::abs(instrument.mispricing_percentage) << "% (confidence: " 
                      << (signal.confidence_score * 100) << "%)" << std::endl;
        }
    }
    
    // Store in historical signals
    historical_signals.insert(historical_signals.end(), mispricing_signals.begin(), mispricing_signals.end());
}

std::vector<MispricingSignal> SyntheticDerivativesEngine::get_mispricing_signals() {
    std::lock_guard<std::mutex> lock(signals_mutex);
    return mispricing_signals;
}

void SyntheticDerivativesEngine::analyze_cross_exchange_synthetic_pricing() {
    // Check shutdown flag first
    if (g_shutdown_requested.load()) {
        return;
    }
    
    std::cout << "[SYNTHETIC ENGINE] Analyzing cross-exchange synthetic pricing..." << std::endl;
    
    // This would analyze synthetic instruments across different exchanges
    // For now, we'll create some example synthetic instruments and analyze them
    
    // Create synthetic perpetual swaps for BTC and ETH
    create_synthetic_instrument("BTC-PERP-BINANCE", "BTC Perpetual Swap (Binance)", 
                               SyntheticType::PERPETUAL_SWAP, {"BTCUSDT"});
    
    // Check shutdown flag after each operation
    if (g_shutdown_requested.load()) {
        return;
    }
    
    create_synthetic_instrument("BTC-PERP-BYBIT", "BTC Perpetual Swap (Bybit)", 
                               SyntheticType::PERPETUAL_SWAP, {"BTCUSDT"});
    
    if (g_shutdown_requested.load()) {
        return;
    }
    
    create_synthetic_instrument("BTC-PERP-OKX", "BTC Perpetual Swap (OKX)", 
                               SyntheticType::PERPETUAL_SWAP, {"BTCUSDT"});
    
    if (g_shutdown_requested.load()) {
        return;
    }
    
    // Register pricing models
    register_pricing_model("BTC-PERP-BINANCE", std::make_shared<FundingRateModel>());
    register_pricing_model("BTC-PERP-BYBIT", std::make_shared<FundingRateModel>());
    register_pricing_model("BTC-PERP-OKX", std::make_shared<FundingRateModel>());
    
    if (g_shutdown_requested.load()) {
        return;
    }
    
    // Update with sample data (in real implementation, this would come from exchanges)
    update_index_price("BTC-PERP-BINANCE", 108000.0);
    update_funding_rate("BTC-PERP-BINANCE", 0.0001); // 0.01% funding rate
    update_synthetic_price("BTC-PERP-BINANCE", 108010.0);
    
    if (g_shutdown_requested.load()) {
        return;
    }
    
    update_index_price("BTC-PERP-BYBIT", 108000.0);
    update_funding_rate("BTC-PERP-BYBIT", 0.0002); // 0.02% funding rate
    update_synthetic_price("BTC-PERP-BYBIT", 108020.0);
    
    if (g_shutdown_requested.load()) {
        return;
    }
    
    update_index_price("BTC-PERP-OKX", 108000.0);
    update_funding_rate("BTC-PERP-OKX", 0.00015); // 0.015% funding rate
    update_synthetic_price("BTC-PERP-OKX", 108015.0);
    
    if (g_shutdown_requested.load()) {
        return;
    }
    
    // Detect mispricing
    detect_mispricing();
}

// Arbitrage Leg Optimization
std::vector<ArbitrageLeg> SyntheticDerivativesEngine::optimize_arbitrage_legs(const MispricingSignal& signal) {
    std::vector<ArbitrageLeg> legs;
    
    // For a synthetic perpetual swap arbitrage, we need:
    // 1. Long/short the synthetic instrument
    // 2. Offset with spot position
    // 3. Consider funding rate payments
    
    std::lock_guard<std::mutex> lock(instruments_mutex);
    auto it = synthetic_instruments.find(signal.synthetic_id);
    if (it == synthetic_instruments.end()) {
        return legs;
    }
    
    const auto& instrument = it->second;
    
    if (instrument.type == SyntheticType::PERPETUAL_SWAP) {
        // Perpetual swap arbitrage: Long spot, short perpetual (if overpriced)
        // or Short spot, long perpetual (if underpriced)
        
        double position_size = calculate_optimal_position_size(signal);
        
        if (signal.mispricing_amount > 0) {
            // Overpriced: Short synthetic, long spot
            legs.emplace_back(signal.synthetic_id, "SYNTHETIC", position_size, 
                             instrument.current_price, false);
            legs.emplace_back("BTCUSDT", "SPOT", position_size, 
                             instrument.index_price, true);
        } else {
            // Underpriced: Long synthetic, short spot
            legs.emplace_back(signal.synthetic_id, "SYNTHETIC", position_size, 
                             instrument.current_price, true);
            legs.emplace_back("BTCUSDT", "SPOT", position_size, 
                             instrument.index_price, false);
        }
    }
    
    return legs;
}

double SyntheticDerivativesEngine::calculate_optimal_position_size(const MispricingSignal& signal) {
    // Kelly Criterion for position sizing
    double win_rate = signal.confidence_score;
    double avg_win = std::abs(signal.mispricing_amount);
    double avg_loss = avg_win * 0.5; // Assume average loss is 50% of potential gain
    
    double kelly_fraction = (win_rate * avg_win - (1 - win_rate) * avg_loss) / avg_win;
    kelly_fraction = std::max(0.0, std::min(kelly_fraction, 0.25)); // Cap at 25%
    
    return max_position_size * kelly_fraction;
}

double SyntheticDerivativesEngine::calculate_risk_adjusted_return(const std::vector<ArbitrageLeg>& legs) {
    if (legs.empty()) return 0.0;
    
    // Calculate total notional value
    double total_notional = 0.0;
    for (const auto& leg : legs) {
        total_notional += leg.notional_value;
    }
    
    // Calculate expected return (simplified)
    double expected_return = 0.02; // 2% expected return
    double volatility = 0.15; // 15% volatility
    
    return expected_return / volatility; // Simplified Sharpe ratio
}

// Statistical Arbitrage
void SyntheticDerivativesEngine::generate_statistical_signals() {
    // Check shutdown flag first
    if (g_shutdown_requested.load()) {
        return;
    }
    
    std::cout << "[SYNTHETIC ENGINE] Generating statistical arbitrage signals..." << std::endl;
    
    // This would implement mean reversion, momentum, and other statistical signals
    // For now, we'll create some example signals
    
    std::lock_guard<std::mutex> lock_instruments(instruments_mutex);
    
    for (const auto& [id, instrument] : synthetic_instruments) {
        // Check shutdown flag in the loop
        if (g_shutdown_requested.load()) {
            return;
        }
        
        // Calculate basis spread
        double basis_spread = calculate_basis_spread(id);
        
        // Calculate funding rate arbitrage
        double funding_arb = calculate_funding_rate_arbitrage(id);
        
        if (std::abs(basis_spread) > 0.05 || std::abs(funding_arb) > 0.01) {
            std::cout << "[SYNTHETIC ENGINE] Statistical signal for " << id 
                      << ": basis=" << basis_spread << "%, funding_arb=" << funding_arb << "%" << std::endl;
        }
    }
}

double SyntheticDerivativesEngine::calculate_basis_spread(const std::string& synthetic_id) {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto it = synthetic_instruments.find(synthetic_id);
    if (it == synthetic_instruments.end()) return 0.0;
    
    const auto& instrument = it->second;
    
    if (instrument.index_price > 0) {
        return ((instrument.current_price - instrument.index_price) / instrument.index_price) * 100.0;
    }
    
    return 0.0;
}

double SyntheticDerivativesEngine::calculate_funding_rate_arbitrage(const std::string& synthetic_id) {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto it = synthetic_instruments.find(synthetic_id);
    if (it == synthetic_instruments.end()) return 0.0;
    
    const auto& instrument = it->second;
    
    // Calculate funding rate arbitrage opportunity
    // This would compare funding rates across exchanges
    return instrument.funding_rate * 100.0; // Convert to percentage
}

// Reporting and Analysis
void SyntheticDerivativesEngine::print_synthetic_instruments() {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    std::cout << "\n=== SYNTHETIC INSTRUMENTS ===" << std::endl;
    for (const auto& [id, instrument] : synthetic_instruments) {
        std::cout << "ID: " << id << std::endl;
        std::cout << "  Name: " << instrument.name << std::endl;
        std::cout << "  Type: " << static_cast<int>(instrument.type) << std::endl;
        std::cout << "  Current Price: $" << std::fixed << std::setprecision(2) << instrument.current_price << std::endl;
        std::cout << "  Theoretical Price: $" << std::fixed << std::setprecision(2) << instrument.theoretical_price << std::endl;
        std::cout << "  Mispricing: $" << std::fixed << std::setprecision(2) << instrument.mispricing_amount 
                  << " (" << std::fixed << std::setprecision(3) << instrument.mispricing_percentage << "%)" << std::endl;
        std::cout << "  Funding Rate: " << (instrument.funding_rate * 100) << "%" << std::endl;
        std::cout << "---" << std::endl;
    }
    std::cout << "=============================\n" << std::endl;
}

void SyntheticDerivativesEngine::print_mispricing_signals() {
    std::lock_guard<std::mutex> lock(signals_mutex);
    
    std::cout << "\n=== MISPRICING SIGNALS ===" << std::endl;
    for (const auto& signal : mispricing_signals) {
        std::cout << "Synthetic ID: " << signal.synthetic_id << std::endl;
        std::cout << "  Signal Type: " << signal.signal_type << std::endl;
        std::cout << "  Mispricing: $" << std::fixed << std::setprecision(2) << signal.mispricing_amount 
                  << " (" << std::fixed << std::setprecision(3) << signal.mispricing_percentage << "%)" << std::endl;
        std::cout << "  Confidence: " << (signal.confidence_score * 100) << "%" << std::endl;
        std::cout << "  Expected Profit: $" << std::fixed << std::setprecision(2) << signal.expected_profit << std::endl;
        std::cout << "  Sharpe Ratio: " << std::fixed << std::setprecision(3) << signal.sharpe_ratio << std::endl;
        std::cout << "  Optimal Legs: " << signal.optimal_legs.size() << " legs" << std::endl;
        std::cout << "---" << std::endl;
    }
    std::cout << "==========================\n" << std::endl;
}

void SyntheticDerivativesEngine::print_arbitrage_opportunities() {
    std::cout << "\n=== SYNTHETIC ARBITRAGE OPPORTUNITIES ===" << std::endl;
    
    std::lock_guard<std::mutex> lock(signals_mutex);
    
    if (mispricing_signals.empty()) {
        std::cout << "No synthetic arbitrage opportunities detected." << std::endl;
    } else {
        for (const auto& signal : mispricing_signals) {
            std::cout << "Opportunity: " << signal.synthetic_id << " (" << signal.signal_type << ")" << std::endl;
            std::cout << "  Mispricing: " << std::abs(signal.mispricing_percentage) << "%" << std::endl;
            std::cout << "  Expected Profit: $" << signal.expected_profit << std::endl;
            std::cout << "  Risk-Adjusted Return: " << signal.sharpe_ratio << std::endl;
            
            std::cout << "  Legs:" << std::endl;
            for (const auto& leg : signal.optimal_legs) {
                std::cout << "    " << (leg.is_long ? "LONG" : "SHORT") << " " << leg.instrument_id 
                          << " @ " << leg.exchange << " - Qty: " << leg.quantity 
                          << ", Price: $" << leg.price << std::endl;
            }
            std::cout << "---" << std::endl;
        }
    }
    std::cout << "==========================================\n" << std::endl;
}

void SyntheticDerivativesEngine::generate_performance_report() {
    std::cout << "\n=== SYNTHETIC DERIVATIVES ENGINE PERFORMANCE REPORT ===" << std::endl;
    
    std::lock_guard<std::mutex> lock_signals(signals_mutex);
    std::lock_guard<std::mutex> lock_instruments(instruments_mutex);
    
    std::cout << "Total Synthetic Instruments: " << synthetic_instruments.size() << std::endl;
    std::cout << "Active Mispricing Signals: " << mispricing_signals.size() << std::endl;
    std::cout << "Historical Signals: " << historical_signals.size() << std::endl;
    
    if (!historical_signals.empty()) {
        double total_profit = 0.0;
        double total_confidence = 0.0;
        
        for (const auto& signal : historical_signals) {
            total_profit += signal.expected_profit;
            total_confidence += signal.confidence_score;
        }
        
        double avg_profit = total_profit / historical_signals.size();
        double avg_confidence = total_confidence / historical_signals.size();
        
        std::cout << "Average Expected Profit per Signal: $" << std::fixed << std::setprecision(2) << avg_profit << std::endl;
        std::cout << "Average Confidence Score: " << (avg_confidence * 100) << "%" << std::endl;
        std::cout << "Total Expected Profit: $" << std::fixed << std::setprecision(2) << total_profit << std::endl;
    }
    
    std::cout << "======================================================\n" << std::endl;
}

// Utility functions (simplified implementations)
double SyntheticDerivativesEngine::calculate_volatility(const std::string& asset_id, int lookback_days) {
    // Simplified volatility calculation
    return 0.15; // 15% volatility
}

double SyntheticDerivativesEngine::calculate_correlation(const std::string& asset1, const std::string& asset2) {
    // Simplified correlation calculation
    return 0.8; // 80% correlation between BTC and ETH
}

double SyntheticDerivativesEngine::calculate_sharpe_ratio(const std::vector<double>& returns) {
    if (returns.empty()) return 0.0;
    
    double mean_return = std::accumulate(returns.begin(), returns.end(), 0.0) / returns.size();
    
    double variance = 0.0;
    for (double ret : returns) {
        variance += (ret - mean_return) * (ret - mean_return);
    }
    variance /= returns.size();
    
    double std_dev = sqrt(variance);
    
    return (std_dev > 0) ? mean_return / std_dev : 0.0;
}

double SyntheticDerivativesEngine::calculate_max_drawdown(const std::vector<double>& equity_curve) {
    if (equity_curve.empty()) return 0.0;
    
    double max_dd = 0.0;
    double peak = equity_curve[0];
    
    for (double value : equity_curve) {
        if (value > peak) {
            peak = value;
        }
        double drawdown = (peak - value) / peak;
        max_dd = std::max(max_dd, drawdown);
    }
    
    return max_dd;
} 

// Real Market Data Integration
void SyntheticDerivativesEngine::update_from_real_market_data() {
    // Check shutdown flag first
    if (g_shutdown_requested.load()) {
        return;
    }
    
    std::cout << "[SYNTHETIC ENGINE] Updating from real market data..." << std::endl;
    
    sync_funding_rates_from_exchanges();
    sync_mark_prices_from_exchanges();
    sync_index_prices_from_exchanges();
    
    // Recalculate theoretical prices with real data
    detect_mispricing();
}

void SyntheticDerivativesEngine::sync_funding_rates_from_exchanges() {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock_engine(engine.data_mutex);
    
    std::cout << "[SYNTHETIC ENGINE] Syncing funding rates from " << engine.mark_fundings.size() << " mark/funding entries..." << std::endl;
    
    // Debug: Print all keys in mark_fundings
    std::cout << "[DEBUG] All mark_fundings keys:" << std::endl;
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::cout << "  " << key << " - Funding: " << (mf.funding_rate * 100) << "%, Mark: " << mf.mark_price << ", Index: " << mf.index_price << std::endl;
    }
    
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::cout << "[SYNTHETIC ENGINE] Processing key: " << key << " - Funding: " << (mf.funding_rate * 100) 
                  << "%, Mark: " << mf.mark_price << ", Index: " << mf.index_price << std::endl;
        
        std::string exchange, symbol;
        
        // Parse the actual key formats used by exchanges:
        // 1. "binance:btcusdt" -> exchange="binance", symbol="btcusdt"
        // 2. "BYBIT_PERP_btcusdt" -> exchange="BYBIT_PERP", symbol="btcusdt"
        // 3. "BYBIT_FUTURES_btcusdt" -> exchange="BYBIT_FUTURES", symbol="btcusdt"
        // 4. "okx:btcusdt" -> exchange="okx", symbol="btcusdt"
        
        size_t colon_pos = key.find(':');
        if (colon_pos != std::string::npos) {
            // Format: "exchange:symbol" (binance, okx)
            exchange = key.substr(0, colon_pos);
            symbol = key.substr(colon_pos + 1);
            std::cout << "[SYNTHETIC ENGINE] Parsed colon format - Exchange: " << exchange << ", Symbol: " << symbol << std::endl;
        } else {
            // Format: "EXCHANGE_TYPE_symbol" (BYBIT_PERP, BYBIT_FUTURES)
            size_t first_underscore = key.find('_');
            if (first_underscore != std::string::npos) {
                size_t second_underscore = key.find('_', first_underscore + 1);
                if (second_underscore != std::string::npos) {
                    // Format: "EXCHANGE_TYPE_symbol" (BYBIT_PERP_btcusdt, BYBIT_FUTURES_btcusdt)
                    exchange = key.substr(0, second_underscore); // "BYBIT_PERP" or "BYBIT_FUTURES"
                    symbol = key.substr(second_underscore + 1);
                    std::cout << "[SYNTHETIC ENGINE] Parsed double underscore format - Exchange: " << exchange << ", Symbol: " << symbol << std::endl;
                } else {
                    std::cout << "[SYNTHETIC ENGINE] Could not parse key format: " << key << std::endl;
                    continue; // Skip if we can't parse the key
                }
            } else {
                std::cout << "[SYNTHETIC ENGINE] Could not parse key format: " << key << std::endl;
                continue; // Skip if we can't parse the key
            }
        }
        
        // Convert symbol to uppercase for consistency
        std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::toupper);
        
        // Create synthetic instrument ID
        // Normalize exchange names for consistency
        std::string exchange_name = exchange;
        if (exchange.find("BYBIT_PERP") != std::string::npos || exchange.find("BYBIT_FUTURES") != std::string::npos) {
            exchange_name = "BYBIT";
        } else if (exchange == "binance") {
            exchange_name = "BINANCE";
        } else if (exchange == "okx") {
            exchange_name = "OKX";
        }
        // Convert to uppercase for consistency
        std::transform(exchange_name.begin(), exchange_name.end(), exchange_name.begin(), ::toupper);
        
        std::string synthetic_id = symbol + "-PERP-" + exchange_name;
        std::cout << "[SYNTHETIC ENGINE] Created synthetic ID: " << synthetic_id << std::endl;
        
        // Update funding rate
        auto it = synthetic_instruments.find(synthetic_id);
        if (it != synthetic_instruments.end()) {
            it->second.funding_rate = mf.funding_rate;
            std::cout << "[SYNTHETIC ENGINE] Updated " << synthetic_id 
                      << " funding rate from " << exchange << ": " 
                      << (mf.funding_rate * 100) << "%" << std::endl;
        } else {
            // Create new synthetic instrument if it doesn't exist
            create_synthetic_instrument(synthetic_id, symbol + " Perpetual (" + exchange + ")", 
                                      SyntheticType::PERPETUAL_SWAP, {symbol});
            synthetic_instruments[synthetic_id].funding_rate = mf.funding_rate;
            std::cout << "[SYNTHETIC ENGINE] Created " << synthetic_id 
                      << " with funding rate: " << (mf.funding_rate * 100) << "%" << std::endl;
        }
    }
    
    std::cout << "[SYNTHETIC ENGINE] Total synthetic instruments after sync: " << synthetic_instruments.size() << std::endl;
}

void SyntheticDerivativesEngine::sync_mark_prices_from_exchanges() {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock_engine(engine.data_mutex);
    
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::string exchange, symbol;
        
        // Parse the actual key formats used by exchanges
        size_t colon_pos = key.find(':');
        if (colon_pos != std::string::npos) {
            // Format: "exchange:symbol" (binance, okx)
            exchange = key.substr(0, colon_pos);
            symbol = key.substr(colon_pos + 1);
        } else {
            // Format: "EXCHANGE_TYPE_symbol" (BYBIT_PERP, BYBIT_FUTURES)
            size_t first_underscore = key.find('_');
            if (first_underscore != std::string::npos) {
                size_t second_underscore = key.find('_', first_underscore + 1);
                if (second_underscore != std::string::npos) {
                    exchange = key.substr(0, second_underscore);
                    symbol = key.substr(second_underscore + 1);
                } else {
                    continue; // Skip if we can't parse the key
                }
            } else {
                continue; // Skip if we can't parse the key
            }
        }
        
        std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::toupper);
        
        // Normalize exchange names for consistency
        std::string exchange_name = exchange;
        if (exchange.find("BYBIT_PERP") != std::string::npos || exchange.find("BYBIT_FUTURES") != std::string::npos) {
            exchange_name = "BYBIT";
        } else if (exchange == "binance") {
            exchange_name = "BINANCE";
        } else if (exchange == "okx") {
            exchange_name = "OKX";
        }
        // Convert to uppercase for consistency
        std::transform(exchange_name.begin(), exchange_name.end(), exchange_name.begin(), ::toupper);
        
        std::string synthetic_id = symbol + "-PERP-" + exchange_name;
        
        auto it = synthetic_instruments.find(synthetic_id);
        if (it != synthetic_instruments.end()) {
            it->second.mark_price = mf.mark_price;
            it->second.current_price = mf.mark_price; // Use mark price as current price
        }
    }
}

void SyntheticDerivativesEngine::sync_index_prices_from_exchanges() {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock_engine(engine.data_mutex);
    
    // First, try to get index prices from mark_fundings
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::string exchange, symbol;
        
        // Parse the actual key formats used by exchanges
        size_t colon_pos = key.find(':');
        if (colon_pos != std::string::npos) {
            // Format: "exchange:symbol" (binance, okx)
            exchange = key.substr(0, colon_pos);
            symbol = key.substr(colon_pos + 1);
        } else {
            // Format: "EXCHANGE_TYPE_symbol" (BYBIT_PERP, BYBIT_FUTURES)
            size_t first_underscore = key.find('_');
            if (first_underscore != std::string::npos) {
                size_t second_underscore = key.find('_', first_underscore + 1);
                if (second_underscore != std::string::npos) {
                    exchange = key.substr(0, second_underscore);
                    symbol = key.substr(second_underscore + 1);
                } else {
                    continue; // Skip if we can't parse the key
                }
            } else {
                continue; // Skip if we can't parse the key
            }
        }
        
        std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::toupper);
        
        // Normalize exchange names for consistency
        std::string exchange_name = exchange;
        if (exchange.find("BYBIT_PERP") != std::string::npos || exchange.find("BYBIT_FUTURES") != std::string::npos) {
            exchange_name = "BYBIT";
        } else if (exchange == "binance") {
            exchange_name = "BINANCE";
        } else if (exchange == "okx") {
            exchange_name = "OKX";
        }
        // Convert to uppercase for consistency
        std::transform(exchange_name.begin(), exchange_name.end(), exchange_name.begin(), ::toupper);
        
        std::string synthetic_id = symbol + "-PERP-" + exchange_name;
        
        auto it = synthetic_instruments.find(synthetic_id);
        if (it != synthetic_instruments.end() && mf.index_price > 0) {
            it->second.index_price = mf.index_price;
            std::cout << "[SYNTHETIC ENGINE] Updated " << synthetic_id 
                      << " index price from mark_fundings: " << mf.index_price << std::endl;
        }
    }
    
    // Also try to get index prices from the separate index_prices storage
    for (const auto& [key, index_price] : engine.index_prices) {
        std::string exchange, symbol;
        
        // Parse the actual key formats used by exchanges
        size_t colon_pos = key.find(':');
        if (colon_pos != std::string::npos) {
            // Format: "exchange:symbol" (binance, okx)
            exchange = key.substr(0, colon_pos);
            symbol = key.substr(colon_pos + 1);
        } else {
            // Format: "EXCHANGE_TYPE_symbol" (BYBIT_PERP, BYBIT_FUTURES)
            size_t first_underscore = key.find('_');
            if (first_underscore != std::string::npos) {
                size_t second_underscore = key.find('_', first_underscore + 1);
                if (second_underscore != std::string::npos) {
                    exchange = key.substr(0, second_underscore);
                    symbol = key.substr(second_underscore + 1);
                } else {
                    continue; // Skip if we can't parse the key
                }
            } else {
                continue; // Skip if we can't parse the key
            }
        }
        
        std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::toupper);
        
        // Normalize exchange names for consistency
        std::string exchange_name = exchange;
        if (exchange.find("BYBIT_PERP") != std::string::npos || exchange.find("BYBIT_FUTURES") != std::string::npos) {
            exchange_name = "BYBIT";
        } else if (exchange == "binance") {
            exchange_name = "BINANCE";
        } else if (exchange == "okx") {
            exchange_name = "OKX";
        }
        // Convert to uppercase for consistency
        std::transform(exchange_name.begin(), exchange_name.end(), exchange_name.begin(), ::toupper);
        
        std::string synthetic_id = symbol + "-PERP-" + exchange_name;
        
        auto it = synthetic_instruments.find(synthetic_id);
        if (it != synthetic_instruments.end() && index_price > 0) {
            it->second.index_price = index_price;
            std::cout << "[SYNTHETIC ENGINE] Updated " << synthetic_id 
                      << " index price from index_prices: " << index_price << std::endl;
        }
    }
    
    // For Bybit, also check if index prices are stored in tickers (high field)
    for (const auto& [key, ticker] : engine.tickers) {
        if (key.find("BYBIT_FUTURES_") != std::string::npos || key.find("BYBIT_PERP_") != std::string::npos) {
            std::string exchange, symbol;
            
            // Parse the actual key formats used by exchanges
            size_t colon_pos = key.find(':');
            if (colon_pos != std::string::npos) {
                // Format: "exchange:symbol" (binance, okx)
                exchange = key.substr(0, colon_pos);
                symbol = key.substr(colon_pos + 1);
            } else {
                // Format: "EXCHANGE_TYPE_symbol" (BYBIT_PERP, BYBIT_FUTURES)
                size_t first_underscore = key.find('_');
                if (first_underscore != std::string::npos) {
                    size_t second_underscore = key.find('_', first_underscore + 1);
                    if (second_underscore != std::string::npos) {
                        exchange = key.substr(0, second_underscore);
                        symbol = key.substr(second_underscore + 1);
                    } else {
                        continue; // Skip if we can't parse the key
                    }
                } else {
                    continue; // Skip if we can't parse the key
                }
            }
            
            std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::toupper);
            
            // Normalize exchange names for consistency
            std::string exchange_name = exchange;
            if (exchange.find("BYBIT_PERP") != std::string::npos || exchange.find("BYBIT_FUTURES") != std::string::npos) {
                exchange_name = "BYBIT";
            } else if (exchange == "binance") {
                exchange_name = "BINANCE";
            } else if (exchange == "okx") {
                exchange_name = "OKX";
            }
            // Convert to uppercase for consistency
            std::transform(exchange_name.begin(), exchange_name.end(), exchange_name.begin(), ::toupper);
            
            std::string synthetic_id = symbol + "-PERP-" + exchange_name;
            
            auto it = synthetic_instruments.find(synthetic_id);
            if (it != synthetic_instruments.end() && ticker.high > 0) {
                // Bybit stores index price in ticker.high field
                it->second.index_price = ticker.high;
                std::cout << "[SYNTHETIC ENGINE] Updated " << synthetic_id 
                          << " index price from Bybit ticker: " << ticker.high << std::endl;
            }
        }
    }
}

// Funding Rate Arbitrage Detection
void SyntheticDerivativesEngine::detect_funding_rate_arbitrage() {
    // Check shutdown flag first
    if (g_shutdown_requested.load()) {
        return;
    }
    
    std::cout << "[SYNTHETIC ENGINE] Detecting funding rate arbitrage..." << std::endl;
    
    std::lock_guard<std::mutex> lock_signals(signals_mutex);
    std::lock_guard<std::mutex> lock_instruments(instruments_mutex);
    
    // Clear previous signals
    mispricing_signals.clear();
    
    // Get funding rate data directly from Engine
    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock_engine(engine.data_mutex);
    
    std::cout << "[DEBUG] All mark_fundings keys:" << std::endl;
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::cout << "  " << key << " - Funding: " << (mf.funding_rate * 100) << "%, Mark: " << mf.mark_price << ", Index: " << mf.index_price << std::endl;
    }
    
    // Group funding rates by symbol
    std::map<std::string, std::vector<std::pair<std::string, double>>> symbol_funding_rates;
    
    std::cout << "[DEBUG] Processing " << engine.mark_fundings.size() << " mark_fundings entries..." << std::endl;
    
    for (const auto& [key, mf] : engine.mark_fundings) {
        std::cout << "[DEBUG] Processing key: " << key << " with funding rate: " << (mf.funding_rate * 100) << "%" << std::endl;
        
        if (mf.funding_rate != 0.0) {
            std::string exchange, symbol;
            
            // Parse the key format
            size_t colon_pos = key.find(':');
            if (colon_pos != std::string::npos) {
                // Format: "exchange:symbol" (binance, okx)
                exchange = key.substr(0, colon_pos);
                symbol = key.substr(colon_pos + 1);
                std::cout << "[DEBUG] Parsed colon format - Exchange: " << exchange << ", Symbol: " << symbol << std::endl;
            } else {
                // Format: "EXCHANGE_TYPE_symbol" (BYBIT_PERP, BYBIT_FUTURES)
                size_t first_underscore = key.find('_');
                if (first_underscore != std::string::npos) {
                    size_t second_underscore = key.find('_', first_underscore + 1);
                    if (second_underscore != std::string::npos) {
                        exchange = key.substr(0, second_underscore);
                        symbol = key.substr(second_underscore + 1);
                        std::cout << "[DEBUG] Parsed underscore format - Exchange: " << exchange << ", Symbol: " << symbol << std::endl;
                    } else {
                        std::cout << "[DEBUG] Skipping key (no second underscore): " << key << std::endl;
                        continue;
                    }
                } else {
                    std::cout << "[DEBUG] Skipping key (no underscore): " << key << std::endl;
                    continue;
                }
            }
            
            std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::toupper);
            symbol_funding_rates[symbol].push_back({exchange, mf.funding_rate});
            std::cout << "[DEBUG] Added to symbol_funding_rates: " << symbol << " -> " << exchange << " (" << (mf.funding_rate * 100) << "%)" << std::endl;
        } else {
            std::cout << "[DEBUG] Skipping key (zero funding rate): " << key << std::endl;
        }
    }
    
    // Print grouping
    std::cout << "[DEBUG] symbol_funding_rates grouping:" << std::endl;
    for (const auto& [symbol, vec] : symbol_funding_rates) {
        std::cout << "  " << symbol << ": ";
        for (const auto& [exchange, rate] : vec) {
            std::cout << exchange << " (" << (rate * 100) << "%) ";
        }
        std::cout << std::endl;
    }
    
    std::cout << "[SYNTHETIC ENGINE] Analyzing " << symbol_funding_rates.size() << " symbols for funding rate arbitrage..." << std::endl;
    
    // Check for funding rate differences across exchanges
    std::cout << "[DEBUG] Starting comparison of " << symbol_funding_rates.size() << " symbols..." << std::endl;
    
    for (const auto& [symbol, exchanges] : symbol_funding_rates) {
        std::cout << "[DEBUG] Processing symbol: " << symbol << " with " << exchanges.size() << " exchanges" << std::endl;
        
        if (exchanges.size() < 2) {
            std::cout << "[SYNTHETIC ENGINE] Need at least 2 exchanges for " << symbol << " (found " << exchanges.size() << ")" << std::endl;
            continue;
        }
        
        std::cout << "[SYNTHETIC ENGINE] Checking " << symbol << " across " << exchanges.size() << " exchanges..." << std::endl;
        
        // Find min and max funding rates
        auto min_it = std::min_element(exchanges.begin(), exchanges.end(),
            [](const auto& a, const auto& b) { return a.second < b.second; });
        auto max_it = std::max_element(exchanges.begin(), exchanges.end(),
            [](const auto& a, const auto& b) { return a.second < b.second; });
        
        double min_rate = min_it->second;
        double max_rate = max_it->second;
        double rate_diff = max_rate - min_rate;
        
        std::cout << "[SYNTHETIC ENGINE] " << symbol << " - Min rate: " << (min_rate * 100) << "% (" << min_it->first 
                  << "), Max rate: " << (max_rate * 100) << "% (" << max_it->first 
                  << "), Difference: " << (rate_diff * 100) << "%" << std::endl;
        
        // Check if the difference is significant (0.0001% = 0.000001 in decimal)
        if (rate_diff > 0.000001) { // 0.0001% minimum difference for testing (lowered from 0.001%)
            std::cout << "[SYNTHETIC ENGINE] *** FUNDING RATE ARBITRAGE OPPORTUNITY DETECTED ***" << std::endl;
            std::cout << "[SYNTHETIC ENGINE] " << symbol << " - Long " << min_it->first 
                      << " (funding rate: " << (min_rate * 100) << "%)" << std::endl;
            std::cout << "[SYNTHETIC ENGINE] " << symbol << " - Short " << max_it->first 
                      << " (funding rate: " << (max_rate * 100) << "%)" << std::endl;
            std::cout << "[SYNTHETIC ENGINE] Expected profit per 8h: " << (rate_diff * 100) << "%" << std::endl;
            
            // Create arbitrage signal
            MispricingSignal signal(symbol + "-FUNDING-ARB", "FUNDING_RATE_ARBITRAGE", rate_diff, rate_diff * 100);
            signal.signal_time = std::chrono::system_clock::now();
            signal.expected_profit = rate_diff;
            signal.confidence_score = std::min(1.0, rate_diff / 0.001); // Normalize to 0.1%
            
            // Add arbitrage legs
            signal.optimal_legs.emplace_back(min_it->first, "EXCHANGE", 100000.0, 0.0, true);  // Long low funding rate
            signal.optimal_legs.emplace_back(max_it->first, "EXCHANGE", 100000.0, 0.0, false); // Short high funding rate
            
            mispricing_signals.push_back(signal);
        } else {
            std::cout << "[SYNTHETIC ENGINE] " << symbol << " - No significant funding rate difference found" << std::endl;
        }
    }
    
    std::cout << "[SYNTHETIC ENGINE] Funding rate arbitrage detection complete. Found " << mispricing_signals.size() << " opportunities." << std::endl;
}

std::vector<MispricingSignal> SyntheticDerivativesEngine::get_funding_rate_signals() {
    std::lock_guard<std::mutex> lock(signals_mutex);
    
    std::vector<MispricingSignal> funding_signals;
    for (const auto& signal : mispricing_signals) {
        if (signal.signal_type == "FUNDING_RATE_ARBITRAGE") {
            funding_signals.push_back(signal);
        }
    }
    return funding_signals;
}

double SyntheticDerivativesEngine::calculate_funding_rate_profit(const std::string& exchange1, const std::string& exchange2, const std::string& symbol) {
    std::lock_guard<std::mutex> lock(instruments_mutex);
    
    std::string id1 = symbol + "-PERP-" + exchange1;
    std::string id2 = symbol + "-PERP-" + exchange2;
    
    auto it1 = synthetic_instruments.find(id1);
    auto it2 = synthetic_instruments.find(id2);
    
    if (it1 == synthetic_instruments.end() || it2 == synthetic_instruments.end()) {
        return 0.0;
    }
    
    double funding_rate1 = it1->second.funding_rate;
    double funding_rate2 = it2->second.funding_rate;
    
    // Calculate funding rate spread
    double funding_spread = std::abs(funding_rate2 - funding_rate1);
    
    // Calculate annual profit (simplified)
    double position_size = 100000.0;
    double funding_periods_per_day = 3;
    double days_per_year = 365;
    
    return position_size * funding_spread * funding_periods_per_day * days_per_year;
} 