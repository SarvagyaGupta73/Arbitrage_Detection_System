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

using json = nlohmann::json;

// Global flag for graceful shutdown
static std::atomic<bool> shutdown_requested(false);

// Signal handler for graceful shutdown
void signal_handler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        std::cout << "\n\n[SHUTDOWN] Received termination signal. Shutting down gracefully..." << std::endl;
        shutdown_requested = true;
    }
}

// Binance handlers moved to src/exchanges/handlers/BinanceHandlers.cpp

// Bybit handlers moved to src/exchanges/handlers/BybitHandlers.cpp

// OKX handlers moved to src/exchanges/handlers/OKXHandlers.cpp
// OKX router moved to src/exchanges/routers/OKXRouter.cpp

void print_engine_data() {
    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::seconds(10));
        Engine::instance().printDataStatus();
        
        // Run arbitrage detection
        ArbitrageEngine::instance().detect_cross_exchange_arbitrage();
        ArbitrageEngine::instance().print_arbitrage_opportunities();
    }
}

int main() {
    std::cout << "Synthetic Pair Deviation Engine starting..." << std::endl;
    
    // Set up signal handlers for graceful shutdown
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    // Create exchange manager
    ExchangeManager& exchangeManager = ExchangeManager::instance();
    
    // Launch periodic print thread
    std::thread printer_thread(print_engine_data);
    
    // Launch only Binance spot connections for testing
    exchangeManager.start_all_exchanges();
    
    // Main event loop
    int fake_cycles = 20; // Inject fake price for 2 seconds
    while (!shutdown_requested.load()) {
        if (fake_cycles > 0) {
            double binance_btc = ArbitrageEngine::instance().get_price("BINANCE", "BTCUSDT");
            std::cout << "[FAKE DEBUG] fake_cycles=" << fake_cycles << ", binance_btc=" << binance_btc << std::endl;
            if (binance_btc > 0) {
                double fake_bybit_price = binance_btc - 1000.0;
                ArbitrageEngine::instance().update_price("BYBIT", "BTCUSDT", fake_bybit_price);
                std::cout << "[FAKE PRICE] Injected BYBIT BTCUSDT: $" << fake_bybit_price << " (BINANCE: $" << binance_btc << ")" << std::endl;
            } else {
                std::cout << "[FAKE DEBUG] No BINANCE BTCUSDT price available yet" << std::endl;
            }
            --fake_cycles;
        }
        // Detect arbitrage and print opportunities every cycle
        ArbitrageEngine::instance().detect_cross_exchange_arbitrage();
        ArbitrageEngine::instance().print_arbitrage_opportunities();
        std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Check shutdown every 100ms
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
    
    std::cout << "\n[SHUTDOWN] Engine shutdown complete." << std::endl;
    return 0;
} 