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
        // FAKE TRADES COMMENTED OUT - RUNNING WITH REAL MARKET DATA ONLY
        /*
        if (fake_cycles > 0) {
            double binance_btc = ArbitrageEngine::instance().get_price("BINANCE", "btcusdt");
            double binance_eth = ArbitrageEngine::instance().get_price("BINANCE", "ethusdt");
            std::cout << "[FAKE DEBUG] fake_cycles=" << fake_cycles << ", binance_btc=" << binance_btc << ", binance_eth=" << binance_eth << std::endl;
            if (binance_btc > 0) {
                // Inject fake BYBIT prices with significant spreads
                double fake_bybit_btc = binance_btc * 0.95; // 5% lower price
                ArbitrageEngine::instance().update_price("BYBIT", "btcusdt", fake_bybit_btc);
                std::cout << "[FAKE PRICE] Injected BYBIT BTCUSDT: $" << fake_bybit_btc << " (BINANCE: $" << binance_btc << ") - 5% spread" << std::endl;
            }
            if (binance_eth > 0) {
                // Inject fake BYBIT ETH price with significant spread
                double fake_bybit_eth = binance_eth * 1.03; // 3% higher price
                ArbitrageEngine::instance().update_price("BYBIT", "ethusdt", fake_bybit_eth);
                std::cout << "[FAKE PRICE] Injected BYBIT ETHUSDT: $" << fake_bybit_eth << " (BINANCE: $" << binance_eth << ") - 3% spread" << std::endl;
            }
            if (binance_btc == 0 && binance_eth == 0) {
                std::cout << "[FAKE DEBUG] No BINANCE prices available yet" << std::endl;
            }
            --fake_cycles;
        }
        */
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