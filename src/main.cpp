#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <chrono>
#include <atomic>
#include <signal.h>
#include "exchanges/BinanceWSClient.hpp"
#include <json.hpp>
#include "core/Engine.hpp"
#include "exchanges/BybitWSClient.hpp"
#include "exchanges/OKXWSClient.hpp"
#include "exchanges/handlers/BinanceHandlers.hpp"
#include "exchanges/routers/BinanceRouter.hpp"
#include "exchanges/ExchangeManager.hpp"
#include "core/ArbitrageEngine.hpp"
#include <limits>

// External global shutdown flag
extern std::atomic<bool> g_shutdown_requested;

using json = nlohmann::json;

// Enum for arbitrage strategy selection
enum class ArbitrageStrategy {
    CROSS_EXCHANGE = 1,
    SYNTHETIC,
    STATISTICAL,
    FUNDING_RATE,
    BASIS,
    VOLATILITY,  // NEW: Volatility arbitrage
    CROSS_ASSET, // NEW: Cross-asset arbitrage
    MULTI_LEG,   // NEW: Multi-leg options arbitrage
    ALL
};

// Global flag for graceful shutdown
static std::atomic<bool> shutdown_requested(false);
static ArbitrageStrategy g_current_strategy = ArbitrageStrategy::CROSS_EXCHANGE;

// Signal handler for graceful shutdown
void signal_handler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        std::cout << "\n\n[SHUTDOWN] Received termination signal. Shutting down gracefully..." << std::endl;
        shutdown_requested = true;
        g_shutdown_requested = true; // Set global shutdown flag for WebSocket clients
        
        // Print strategy-specific summary based on current strategy
        switch (g_current_strategy) {
            case ArbitrageStrategy::CROSS_EXCHANGE:
                ArbitrageEngine::instance().print_cross_exchange_summary();
                break;
            case ArbitrageStrategy::SYNTHETIC:
                ArbitrageEngine::instance().print_synthetic_arbitrage_session_summary();
                break;
            case ArbitrageStrategy::STATISTICAL:
                ArbitrageEngine::instance().print_statistical_arbitrage_summary();
                break;
            case ArbitrageStrategy::FUNDING_RATE:
                ArbitrageEngine::instance().print_funding_rate_arbitrage_summary();
                break;
            case ArbitrageStrategy::BASIS:
                ArbitrageEngine::instance().print_basis_arbitrage_summary();
                break;
            case ArbitrageStrategy::VOLATILITY:
                ArbitrageEngine::instance().print_volatility_arbitrage_session_summary();
                break;
            case ArbitrageStrategy::CROSS_ASSET:
                ArbitrageEngine::instance().print_cross_asset_arbitrage_session_summary();
                break;
            case ArbitrageStrategy::MULTI_LEG:
                ArbitrageEngine::instance().print_triangular_arbitrage_summary();
                break;
            case ArbitrageStrategy::ALL:
                // For ALL strategy, show general session summary
                ArbitrageEngine::instance().print_session_summary();
                break;
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        std::exit(0);
    }
}

// Helper to print menu and get user choice
ArbitrageStrategy select_arbitrage_strategy() {
    std::cout << "\nSelect arbitrage strategy to run:" << std::endl;
    std::cout << "  1. Cross-exchange arbitrage" << std::endl;
    std::cout << "  2. Synthetic derivatives arbitrage" << std::endl;
    std::cout << "  3. Statistical arbitrage" << std::endl;
    std::cout << "  4. Funding rate arbitrage" << std::endl;
    std::cout << "  5. Basis arbitrage" << std::endl;
    std::cout << "  6. Volatility arbitrage" << std::endl;
    std::cout << "  7. Cross-asset arbitrage" << std::endl;
    std::cout << "  8. Multi-leg arbitrage" << std::endl;
    std::cout << "  9. All strategies" << std::endl;
    std::cout << "Enter choice [1-9]: ";
    int choice = 1;
    std::cin >> choice;
    if (std::cin.fail() || choice < 1 || choice > 9) {
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "Invalid input. Defaulting to Cross-exchange arbitrage." << std::endl;
        return ArbitrageStrategy::CROSS_EXCHANGE;
    }
    return static_cast<ArbitrageStrategy>(choice);
}

// Binance handlers moved to src/exchanges/handlers/BinanceHandlers.cpp

// Bybit handlers moved to src/exchanges/handlers/BybitHandlers.cpp

// OKX handlers moved to src/exchanges/handlers/OKXHandlers.cpp
// OKX router moved to src/exchanges/routers/OKXRouter.cpp

void print_engine_data() {
    int elapsed_ms = 0;
    const int print_interval_ms = 10000; // 10 seconds
    const int check_interval_ms = 100;   // 0.1 second
    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(check_interval_ms));
        elapsed_ms += check_interval_ms;
        if (elapsed_ms >= print_interval_ms) {
            Engine::instance().printDataStatus();
            // Run arbitrage detection
            ArbitrageEngine::instance().detect_cross_exchange_arbitrage();
            ArbitrageEngine::instance().print_arbitrage_opportunities();
            elapsed_ms = 0;
        }
    }
}

int main() {
    std::cout << "Synthetic Pair Deviation Engine starting..." << std::endl;
    
    // Set up signal handlers for graceful shutdown
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    // Select arbitrage strategy
    ArbitrageStrategy selected_strategy = select_arbitrage_strategy();
    g_current_strategy = selected_strategy; // Set global strategy for signal handler
    std::cout << "[INFO] Selected strategy: ";
    switch (selected_strategy) {
        case ArbitrageStrategy::CROSS_EXCHANGE: std::cout << "Cross-exchange arbitrage"; break;
        case ArbitrageStrategy::SYNTHETIC: std::cout << "Synthetic derivatives arbitrage"; break;
        case ArbitrageStrategy::STATISTICAL: std::cout << "Statistical arbitrage"; break;
        case ArbitrageStrategy::FUNDING_RATE: std::cout << "Funding rate arbitrage"; break;
        case ArbitrageStrategy::BASIS: std::cout << "Basis arbitrage"; break;
        case ArbitrageStrategy::VOLATILITY: std::cout << "Volatility arbitrage"; break;
        case ArbitrageStrategy::CROSS_ASSET: std::cout << "Cross-asset arbitrage"; break;
        case ArbitrageStrategy::MULTI_LEG: std::cout << "Multi-leg arbitrage"; break;
        case ArbitrageStrategy::ALL: std::cout << "All strategies"; break;
    }
    std::cout << std::endl;
    
    // Create exchange manager
    ExchangeManager& exchangeManager = ExchangeManager::instance();
    
    // Launch periodic print thread
    std::thread printer_thread(print_engine_data);
    
    // TESTING: USING start_all_exchanges() FUNCTION
    std::cout << "\n=== TESTING EXCHANGES CONFIGURED IN start_all_exchanges() ===" << std::endl;
    
    // Start exchanges configured in start_all_exchanges()
    std::cout << "\n[TEST] Starting exchanges configured in start_all_exchanges()..." << std::endl;
    exchangeManager.start_all_exchanges();
    std::cout << "[TEST] Exchanges started. Running for 30 seconds to verify data..." << std::endl;
    
    // Run until shutdown is requested
    std::cout << "\n[INFO] Running arbitrage detection. Press Ctrl+C to stop and view summary..." << std::endl;
    while (!shutdown_requested.load()) {
        
        // Run arbitrage detection to see if we get any data
        switch (selected_strategy) {
            case ArbitrageStrategy::CROSS_EXCHANGE:
                ArbitrageEngine::instance().detect_cross_exchange_arbitrage();
                break;
            case ArbitrageStrategy::SYNTHETIC:
                ArbitrageEngine::instance().detect_synthetic_perpetual_arbitrage();
                break;
            case ArbitrageStrategy::STATISTICAL:
                ArbitrageEngine::instance().detect_statistical_arbitrage();
                break;
            case ArbitrageStrategy::FUNDING_RATE:
                ArbitrageEngine::instance().detect_funding_rate_arbitrage();
                break;
            case ArbitrageStrategy::BASIS:
                ArbitrageEngine::instance().detect_basis_arbitrage();
                break;
            case ArbitrageStrategy::VOLATILITY:
                ArbitrageEngine::instance().detect_volatility_arbitrage();
                break;
            case ArbitrageStrategy::CROSS_ASSET:
                ArbitrageEngine::instance().detect_cross_asset_arbitrage();
                break;
            case ArbitrageStrategy::MULTI_LEG:
                ArbitrageEngine::instance().detect_triangular_arbitrage();
                ArbitrageEngine::instance().detect_cross_asset_arbitrage();
                ArbitrageEngine::instance().detect_synthetic_asset_arbitrage();
                break;
            case ArbitrageStrategy::ALL:
                ArbitrageEngine::instance().run_all_arbitrage_detection();
                break;
        }
        ArbitrageEngine::instance().print_arbitrage_opportunities();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    // Graceful shutdown
    std::cout << "\n[SHUTDOWN] Stopping exchange connections..." << std::endl;
    exchangeManager.stop_all_exchanges();
    
    // Wait for printer thread to finish
    if (printer_thread.joinable()) {
        printer_thread.join();
    }
    
    // Print final arbitrage session summary
    std::cout << "\n[SHUTDOWN] Generating arbitrage session summary..." << std::endl;
    ArbitrageEngine::instance().print_session_summary();
    
    // Print strategy-specific summaries at shutdown
    switch (selected_strategy) {
        case ArbitrageStrategy::CROSS_EXCHANGE:
            ArbitrageEngine::instance().print_cross_exchange_summary();
            break;
        case ArbitrageStrategy::FUNDING_RATE:
            ArbitrageEngine::instance().print_funding_rate_arbitrage_summary();
            break;
        case ArbitrageStrategy::BASIS:
            ArbitrageEngine::instance().print_basis_arbitrage_summary();
            break;
        case ArbitrageStrategy::STATISTICAL:
            ArbitrageEngine::instance().print_statistical_arbitrage_summary();
            break;
        case ArbitrageStrategy::VOLATILITY:
            ArbitrageEngine::instance().print_volatility_arbitrage_summary();
            break;
        case ArbitrageStrategy::CROSS_ASSET:
            ArbitrageEngine::instance().print_cross_asset_arbitrage_summary();
            ArbitrageEngine::instance().print_cross_asset_arbitrage_session_summary();
            break;
        case ArbitrageStrategy::SYNTHETIC:
            ArbitrageEngine::instance().print_synthetic_arbitrage_session_summary();
            break;
        case ArbitrageStrategy::MULTI_LEG:
            ArbitrageEngine::instance().print_triangular_arbitrage_summary();
            ArbitrageEngine::instance().print_cross_asset_arbitrage_summary();
            ArbitrageEngine::instance().print_synthetic_asset_arbitrage_summary();
            break;
        case ArbitrageStrategy::ALL:
            ArbitrageEngine::instance().print_cross_exchange_summary();
            ArbitrageEngine::instance().print_funding_rate_arbitrage_summary();
            ArbitrageEngine::instance().print_basis_arbitrage_summary();
            ArbitrageEngine::instance().print_statistical_arbitrage_summary();
            ArbitrageEngine::instance().print_volatility_arbitrage_summary();
            ArbitrageEngine::instance().print_cross_asset_arbitrage_summary();
            ArbitrageEngine::instance().print_synthetic_arbitrage_session_summary();
            ArbitrageEngine::instance().print_triangular_arbitrage_summary();
            ArbitrageEngine::instance().print_synthetic_asset_arbitrage_summary();
            break;
        default:
            break;
    }
    
    /*
    // COMMENTED OUT: Step-by-step testing
    std::cout << "\n=== STARTING EXCHANGES ONE BY ONE FOR DEBUGGING ===" << std::endl;
    
    // Step 1: Start Binance Spot Only
    std::cout << "\n[STEP 1] Starting Binance Spot Trades..." << std::endl;
    exchangeManager.start_binance_spot();
    std::cout << "[STEP 1] Binance Spot started. Waiting 10 seconds to verify data..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(10));
    
    // Check if we want to continue to next step
    std::cout << "\nPress Enter to continue to Binance Futures, or 'q' to quit: ";
    std::string input;
    std::getline(std::cin, input);
    if (input == "q" || input == "Q") {
        std::cout << "[DEBUG] Stopping at Binance Spot only." << std::endl;
        goto shutdown;
    }
    
    // Step 2: Start Binance Futures
    std::cout << "\n[STEP 2] Starting Binance Futures..." << std::endl;
    exchangeManager.start_binance_futures();
    std::cout << "[STEP 2] Binance Futures started. Waiting 10 seconds to verify data..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(10));
    
    std::cout << "\nPress Enter to continue to Bybit Spot, or 'q' to quit: ";
    std::getline(std::cin, input);
    if (input == "q" || input == "Q") {
        std::cout << "[DEBUG] Stopping at Binance exchanges only." << std::endl;
        goto shutdown;
    }
    
    // Step 3: Start Bybit Spot
    std::cout << "\n[STEP 3] Starting Bybit Spot..." << std::endl;
    exchangeManager.start_bybit_spot();
    std::cout << "[STEP 3] Bybit Spot started. Waiting 10 seconds to verify data..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(10));
    
    std::cout << "\nPress Enter to continue to Bybit Futures, or 'q' to quit: ";
    std::getline(std::cin, input);
    if (input == "q" || input == "Q") {
        std::cout << "[DEBUG] Stopping at Bybit Spot only." << std::endl;
        goto shutdown;
    }
    
    // Step 4: Start Bybit Futures
    std::cout << "\n[STEP 4] Starting Bybit Futures..." << std::endl;
    exchangeManager.start_bybit_futures();
    std::cout << "[STEP 4] Bybit Futures started. Waiting 10 seconds to verify data..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(10));
    
    std::cout << "\nPress Enter to continue to OKX Spot, or 'q' to quit: ";
    std::getline(std::cin, input);
    if (input == "q" || input == "Q") {
        std::cout << "[DEBUG] Stopping at Bybit exchanges only." << std::endl;
        goto shutdown;
    }
    
    // Step 5: Start OKX Spot
    std::cout << "\n[STEP 5] Starting OKX Spot..." << std::endl;
    exchangeManager.start_okx_spot();
    std::cout << "[STEP 5] OKX Spot started. Waiting 10 seconds to verify data..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(10));
    
    std::cout << "\nPress Enter to continue to OKX Futures, or 'q' to quit: ";
    std::getline(std::cin, input);
    if (input == "q" || input == "Q") {
        std::cout << "[DEBUG] Stopping at OKX Spot only." << std::endl;
        goto shutdown;
    }
    
    // Step 6: Start OKX Futures
    std::cout << "\n[STEP 6] Starting OKX Futures..." << std::endl;
    exchangeManager.start_okx_futures();
    std::cout << "[STEP 6] OKX Futures started. All exchanges now running!" << std::endl;
    std::cout << "\n=== ALL EXCHANGES STARTED - RUNNING ARBITRAGE DETECTION ===" << std::endl;
    
    // Main event loop
    while (!shutdown_requested.load()) {
        switch (selected_strategy) {
            case ArbitrageStrategy::CROSS_EXCHANGE:
                ArbitrageEngine::instance().detect_cross_exchange_arbitrage();
                break;
            case ArbitrageStrategy::SYNTHETIC:
                ArbitrageEngine::instance().detect_synthetic_derivatives_arbitrage();
                break;

            case ArbitrageStrategy::STATISTICAL:
                ArbitrageEngine::instance().detect_statistical_arbitrage();
                break;
            case ArbitrageStrategy::FUNDING_RATE:
                ArbitrageEngine::instance().detect_funding_rate_arbitrage();
                break;
            case ArbitrageStrategy::BASIS:
                ArbitrageEngine::instance().detect_basis_arbitrage();
                break;
            case ArbitrageStrategy::ALL:
                ArbitrageEngine::instance().run_all_arbitrage_detection();
                break;
        }
        ArbitrageEngine::instance().print_arbitrage_opportunities();
        std::this_thread::sleep_for(std::chrono::milliseconds(50)); // Check shutdown every 50ms for better responsiveness
    }
    */
    
    std::cout << "\n[SHUTDOWN] Engine shutdown complete." << std::endl;
    return 0;
} 