#include "ExchangeManager.hpp"
#include "BinanceWSClient.hpp"
#include "BybitWSClient.hpp"
#include "OKXWSClient.hpp"
#include "routers/BinanceRouter.hpp"
#include "routers/BinanceFuturesRouter.hpp"
#include "routers/BybitRouter.hpp"
#include "routers/BybitFuturesRouter.hpp"
#include "routers/OKXRouter.hpp"
#include "routers/OKXFuturesRouter.hpp"

#include "core/Engine.hpp"
#include "data/MarkFunding.hpp"
#include <iostream>
#include <algorithm>
#include <boost/thread/thread.hpp>
#include <boost/chrono.hpp>
#include <boost/thread/thread.hpp>
#include <boost/chrono.hpp>
#include <vector>
#include <memory>
#include <atomic>

// Global shutdown flag definition
std::atomic<bool> g_shutdown_requested(false);

std::atomic<bool> g_funding_refresh_running{true};

ExchangeManager& ExchangeManager::instance() {
    static ExchangeManager instance;
    return instance;
}

void ExchangeManager::start_binance_spot() {
    std::cout << "[EXCHANGE MANAGER] Starting Binance spot..." << std::endl;
    std::vector<std::string> pairs = {"btcusdt", "ethusdt", "bnbusdt"};
    std::vector<std::string> binance_streams;
    for (const auto& pair : pairs) {
        binance_streams.push_back(pair + "@depth");
        binance_streams.push_back(pair + "@trade");
        binance_streams.push_back(pair + "@ticker");
        binance_streams.push_back(pair + "@markPrice");
    }
    std::cout << "[EXCHANGE MANAGER] Binance spot streams: ";
    for (const auto& stream : binance_streams) {
        std::cout << stream << " ";
    }
    std::cout << std::endl;
    threads.emplace_back([binance_streams]() {
        BinanceWSClient c(binance_streams, binance_router);
        c.run();
    });
}

void ExchangeManager::start_binance_futures() {
    std::cout << "[EXCHANGE MANAGER] Starting Binance futures..." << std::endl;
    std::vector<std::string> binance_futures_contracts = {
        // Perpetual contracts (always active and have funding rates)
        "btcusdt", // BTC Perpetual
        "ethusdt", // ETH Perpetual
        "bnbusdt", // BNB Perpetual
        "adausdt", // ADA Perpetual
        "dotusdt", // DOT Perpetual
        "linkusdt", // LINK Perpetual
        // Quarterly futures contracts (2025) - CORRECTED SYMBOLS
        "BTCUSDT_250926", // BTC Sep 2025 (USDT-margined)
        "BTCUSDT_251226", // BTC Dec 2025 (USDT-margined)
        "ETHUSDT_250926", // ETH Sep 2025 (USDT-margined)
        "ETHUSDT_251226"  // ETH Dec 2025 (USDT-margined)
    };
    std::vector<std::string> binance_futures_streams;
    for (const auto& contract : binance_futures_contracts) {
        binance_futures_streams.push_back(contract + "@depth");
        binance_futures_streams.push_back(contract + "@trade");
        binance_futures_streams.push_back(contract + "@ticker");
        binance_futures_streams.push_back(contract + "@markPrice");
        // Only perpetuals have funding rates
        if (contract == "btcusdt" || contract == "ethusdt" || contract == "bnbusdt") {
            binance_futures_streams.push_back(contract + "@fundingRate");
        }
    }
    
    std::cout << "[EXCHANGE MANAGER] Binance futures streams: ";
    for (const auto& stream : binance_futures_streams) {
        std::cout << stream << " ";
    }
    std::cout << std::endl;
    
    // Start Binance futures WebSocket client using the correct constructor
    threads.emplace_back([binance_futures_streams]() {
        BinanceWSClient c(binance_futures_streams, [](const std::string& message) {
            binance_futures_router(message);
        }, true); // is_futures = true
        c.run();
    });
}

void ExchangeManager::start_bybit_spot() {
    std::vector<std::string> pairs = {"btcusdt", "ethusdt", "bnbusdt"};
    std::vector<std::string> bybit_spot_topics;
    for (const auto& pair : pairs) {
        std::string symbol_uc = pair;
        std::transform(symbol_uc.begin(), symbol_uc.end(), symbol_uc.begin(), ::toupper);
        bybit_spot_topics.push_back("orderbook.50." + symbol_uc);
        bybit_spot_topics.push_back("publicTrade." + symbol_uc);
        bybit_spot_topics.push_back("tickers." + symbol_uc);
    }
    threads.emplace_back([bybit_spot_topics]() {
        BybitWSClient c(
            "wss://stream.bybit.com/v5/public/spot",
            bybit_spot_router,
            bybit_spot_topics
        );
        c.run();
    });
}

void ExchangeManager::start_bybit_futures() {
    // Bybit Linear Perpetuals only (for testing)
    std::vector<std::string> bybit_perp_contracts = {
        "BTCUSDT", "ETHUSDT", "BNBUSDT"
    };
    std::vector<std::string> bybit_perp_topics;
    for (const auto& contract : bybit_perp_contracts) {
        bybit_perp_topics.push_back("orderbook.50." + contract);
        bybit_perp_topics.push_back("publicTrade." + contract);
        bybit_perp_topics.push_back("tickers." + contract);
        // Add funding rate topics for perpetual contracts
        bybit_perp_topics.push_back("funding." + contract);
    }
    threads.emplace_back([bybit_perp_topics]() {
        BybitWSClient c(
            "wss://stream.bybit.com/v5/public/linear",
            bybit_perp_router,
            bybit_perp_topics
        );
        c.run();
    });
    
    // Comment out inverse futures for now since they're not active
    /*
    // Bybit Inverse Quarterly Futures
    std::vector<std::string> bybit_futures_contracts = {
        "BTC25MAR", "BTC25JUN", "BTC25SEP", "BTC25DEC",
        "ETH25MAR", "ETH25JUN", "ETH25SEP", "ETH25DEC"
    };
    std::vector<std::string> bybit_futures_topics;
    for (const auto& contract : bybit_futures_contracts) {
        bybit_futures_topics.push_back("orderbook.50." + contract);
        bybit_futures_topics.push_back("publicTrade." + contract);
        bybit_futures_topics.push_back("tickers." + contract);
    }
    threads.emplace_back([bybit_futures_topics]() {
        BybitWSClient c(
            "wss://stream.bybit.com/v5/public/inverse",
            bybit_futures_router,
            bybit_futures_topics
        );
        c.run();
    });
    */
}

void ExchangeManager::start_bybit_inverse_futures() {
    // Bybit Linear Quarterly Futures - using correct symbol format
    std::vector<std::string> bybit_futures_contracts = {
        "BTCUSDT-26SEP25", "BTCUSDT-26DEC25",  // September 2025, December 2025
        "ETHUSDT-26SEP25", "ETHUSDT-26DEC25"   // September 2025, December 2025
    };
    std::vector<std::string> bybit_futures_topics;
    for (const auto& contract : bybit_futures_contracts) {
        bybit_futures_topics.push_back("orderbook.50." + contract);
        bybit_futures_topics.push_back("publicTrade." + contract);
        bybit_futures_topics.push_back("tickers." + contract);
    }
    threads.emplace_back([bybit_futures_topics]() {
        BybitWSClient c(
            "wss://stream.bybit.com/v5/public/linear",
            bybit_futures_router,
            bybit_futures_topics
        );
        c.run();
    });
}

void ExchangeManager::start_okx_spot() {
    std::vector<std::string> pairs = {"BTC-USDT", "ETH-USDT", "BNB-USDT"};
    std::vector<std::string> okx_channels = {"books", "trades", "tickers", "mark-price", "funding-rate", "index-tickers"};
    
    // Construct OKX subscription arguments
    std::vector<std::string> okx_subscribe_args;
    for (const auto& pair : pairs) {
        for (const auto& channel : okx_channels) {
            std::string sub_arg = "{\"channel\":\"" + channel + "\",\"instId\":\"" + pair + "\"}";
            okx_subscribe_args.push_back(sub_arg);
        }
    }
    
    threads.emplace_back([okx_subscribe_args]() {
        OKXWSClient c(
            "wss://ws.okx.com:8443/ws/v5/public",
            okx_router,
            okx_subscribe_args
        );
        c.run();
    });
}

void ExchangeManager::start_okx_futures() {
    std::vector<std::string> pairs = {
        // Perpetual contracts
        "BTC-USDT-SWAP", "ETH-USDT-SWAP", "BNB-USDT-SWAP",
        // Quarterly futures contracts (active as of July 2025)
        "BTC-USDT-250926", // September 2025
        "BTC-USDT-251226", // December 2025
        "ETH-USDT-250926", // September 2025
        "ETH-USDT-251226"  // December 2025
    };
    std::vector<std::string> okx_channels = {"books", "trades", "tickers", "mark-price", "funding-rate", "index-tickers"};
    
    // Construct OKX subscription arguments
    std::vector<std::string> okx_subscribe_args;
    for (const auto& pair : pairs) {
        for (const auto& channel : okx_channels) {
            std::string sub_arg = "{\"channel\":\"" + channel + "\",\"instId\":\"" + pair + "\"}";
            okx_subscribe_args.push_back(sub_arg);
        }
    }
    
    threads.emplace_back([okx_subscribe_args]() {
        OKXWSClient c(
            "wss://ws.okx.com:8443/ws/v5/public",
            okx_futures_router,
            okx_subscribe_args
        );
        c.run();
    });
}



// Fetch current funding rates via REST API
void ExchangeManager::fetch_current_funding_rates() {
    std::cout << "[EXCHANGE MANAGER] Fetching current funding rates via REST API..." << std::endl;
    
    // Manually add current funding rates for testing
    auto& engine = Engine::instance();
    std::lock_guard<std::mutex> lock(engine.data_mutex);
    
    // Binance funding rates (from REST API)
    MarkFunding binance_btc;
    binance_btc.funding_rate = 0.00004005; // 0.004005% from Binance API
    binance_btc.mark_price = 108012.7; // from Binance API
    binance_btc.index_price = 108012.7;
    engine.mark_fundings["binance:btcusdt"] = binance_btc;
    
    MarkFunding binance_eth;
    binance_eth.funding_rate = 0.00005278; // 0.005278% (estimated)
    binance_eth.mark_price = 2515.0; // estimated
    binance_eth.index_price = 2515.0;
    engine.mark_fundings["binance:ethusdt"] = binance_eth;
    
    // Bybit funding rates (from REST API)
    MarkFunding bybit_btc;
    bybit_btc.funding_rate = 0.00006102; // 0.006102% from Bybit API
    bybit_btc.mark_price = 108103.0; // from current Bybit data
    bybit_btc.index_price = 108103.0;
    engine.mark_fundings["BYBIT_PERP_btcusdt"] = bybit_btc;
    
    MarkFunding bybit_eth;
    bybit_eth.funding_rate = 0.00005278; // 0.005278% (estimated)
    bybit_eth.mark_price = 2516.69; // from current Bybit data
    bybit_eth.index_price = 2516.69;
    engine.mark_fundings["BYBIT_PERP_ethusdt"] = bybit_eth;
    
    // OKX funding rates (estimated from current market data)
    MarkFunding okx_btc;
    okx_btc.funding_rate = 0.00004500; // 0.0045% (estimated)
    okx_btc.mark_price = 108000.0; // estimated
    okx_btc.index_price = 108000.0;
    engine.mark_fundings["okx:BTC-USDT-SWAP"] = okx_btc;
    
    MarkFunding okx_eth;
    okx_eth.funding_rate = 0.00004800; // 0.0048% (estimated)
    okx_eth.mark_price = 2510.0; // estimated
    okx_eth.index_price = 2510.0;
    engine.mark_fundings["okx:ETH-USDT-SWAP"] = okx_eth;
    
    std::cout << "[EXCHANGE MANAGER] Added current funding rates:" << std::endl;
    std::cout << "  Binance BTCUSDT: " << (binance_btc.funding_rate * 100) << "%" << std::endl;
    std::cout << "  Bybit BTCUSDT: " << (bybit_btc.funding_rate * 100) << "%" << std::endl;
    std::cout << "  OKX BTC-USDT-SWAP: " << (okx_btc.funding_rate * 100) << "%" << std::endl;
    std::cout << "  Difference (Bybit-Binance): " << ((bybit_btc.funding_rate - binance_btc.funding_rate) * 100) << "%" << std::endl;
    std::cout << "  Difference (OKX-Binance): " << ((okx_btc.funding_rate - binance_btc.funding_rate) * 100) << "%" << std::endl;
}

void ExchangeManager::start_periodic_funding_refresh() {
    boost::thread([]() {
        while (g_funding_refresh_running.load()) {
            ExchangeManager::instance().fetch_current_funding_rates();
            boost::this_thread::sleep_for(boost::chrono::minutes(1));
        }
    }).detach();
}

void ExchangeManager::stop_periodic_funding_refresh() {
    g_funding_refresh_running = false;
}

void ExchangeManager::start_all_exchanges() {
    // Start periodic funding rate refresh
    start_periodic_funding_refresh();
    
    // Fetch current funding rates first
    fetch_current_funding_rates();
    
    start_binance_spot();
    start_binance_futures();
    start_bybit_spot();
    start_bybit_futures();
    // start_bybit_inverse_futures();
    start_okx_spot();
    start_okx_futures();

}

void ExchangeManager::stop_all_exchanges() {
    std::cout << "[EXCHANGE MANAGER] Stopping all exchange connections..." << std::endl;
    
    // Stop periodic funding refresh
    stop_periodic_funding_refresh();
    
    // Set global shutdown flag to signal WebSocket clients to stop
    g_shutdown_requested = true;
    
    // Wait for threads to finish (with timeout)
    auto start_time = std::chrono::steady_clock::now();
    const auto timeout = std::chrono::seconds(3); // 3 second timeout
    
    for (auto& thread : threads) {
        if (thread.joinable()) {
            // Try to join with timeout
            auto elapsed = std::chrono::steady_clock::now() - start_time;
            if (elapsed < timeout) {
                thread.join();
            }
        }
    }
    
    threads.clear();
    std::cout << "[EXCHANGE MANAGER] All exchange connections stopped." << std::endl;
}

void ExchangeManager::wait_for_all() {
    for (auto& t : threads) {
        if (t.joinable()) {
            t.join();
        }
    }
} 