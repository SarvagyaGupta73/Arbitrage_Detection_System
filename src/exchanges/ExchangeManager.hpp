#pragma once
#include <vector>
#include <thread>
#include <memory>
#include "BinanceWSClient.hpp"
#include "BybitWSClient.hpp"
#include "OKXWSClient.hpp"

class ExchangeManager {
public:
    static ExchangeManager& instance();
    
    // Start all exchange connections
    void start_all_exchanges();
    
    // Start specific exchanges
    void start_binance_spot();
    void start_binance_futures();
    void start_bybit_spot();
    void start_bybit_futures();
    void start_bybit_inverse_futures();
    void start_okx_spot();
    void start_okx_futures();
    
    // Stop all exchange connections
    void stop_all_exchanges();
    
    // Wait for all threads to complete
    void wait_for_all();
    
private:
    ExchangeManager() = default;
    ExchangeManager(const ExchangeManager&) = delete;
    ExchangeManager& operator=(const ExchangeManager&) = delete;
    
    std::vector<std::thread> threads;
}; 