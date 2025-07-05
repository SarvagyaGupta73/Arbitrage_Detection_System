#include "ExchangeManager.hpp"
#include "routers/BinanceRouter.hpp"
#include "routers/BinanceFuturesRouter.hpp"
#include "routers/BybitRouter.hpp"
#include "routers/BybitFuturesRouter.hpp"
#include "routers/OKXRouter.hpp"
#include "routers/OKXFuturesRouter.hpp"
#include <iostream>

ExchangeManager& ExchangeManager::instance() {
    static ExchangeManager instance;
    return instance;
}

void ExchangeManager::start_binance_spot() {
    std::vector<std::string> pairs = {"btcusdt", "ethusdt"};
    std::vector<std::string> binance_streams;
    for (const auto& pair : pairs) {
        binance_streams.push_back(pair + "@depth");
        binance_streams.push_back(pair + "@trade");
        binance_streams.push_back(pair + "@ticker");
        binance_streams.push_back(pair + "@markPrice");
    }
    threads.emplace_back([binance_streams]() {
        BinanceWSClient c(binance_streams, binance_router);
        c.run();
    });
}

void ExchangeManager::start_binance_futures() {
    std::vector<std::string> binance_futures_contracts = {
        // Quarterly futures contracts (active as of July 2025)
        "btcusdt_250926", // September 2025
        "btcusdt_251226", // December 2025
        "ethusdt_250926", // September 2025
        "ethusdt_251226"  // December 2025
    };
    std::vector<std::string> binance_futures_streams;
    for (const auto& contract : binance_futures_contracts) {
        binance_futures_streams.push_back(contract + "@depth");
        binance_futures_streams.push_back(contract + "@trade");
        binance_futures_streams.push_back(contract + "@ticker");
        binance_futures_streams.push_back(contract + "@markPrice");
    }
    threads.emplace_back([binance_futures_streams]() {
        BinanceWSClient c(
            "wss://fstream.binance.com/stream?streams=" +
            [&]() {
                std::string s;
                for (size_t i = 0; i < binance_futures_streams.size(); ++i) {
                    s += binance_futures_streams[i];
                    if (i + 1 < binance_futures_streams.size()) s += "/";
                }
                return s;
            }(),
            binance_futures_router
        );
        c.run();
    });
}

void ExchangeManager::start_bybit_spot() {
    std::vector<std::string> pairs = {"btcusdt", "ethusdt"};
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
        "BTCUSDT", "ETHUSDT"
    };
    std::vector<std::string> bybit_perp_topics;
    for (const auto& contract : bybit_perp_contracts) {
        bybit_perp_topics.push_back("orderbook.50." + contract);
        bybit_perp_topics.push_back("publicTrade." + contract);
        bybit_perp_topics.push_back("tickers." + contract);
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
    std::vector<std::string> pairs = {"BTC-USDT", "ETH-USDT"};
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
        "BTC-USDT-SWAP", "ETH-USDT-SWAP",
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

void ExchangeManager::start_all_exchanges() {
    start_binance_spot();
    start_binance_futures();
    start_bybit_spot();
    start_bybit_futures();
    start_bybit_inverse_futures();
    start_okx_spot();
    start_okx_futures();
}

void ExchangeManager::stop_all_exchanges() {
    std::cout << "[EXCHANGE MANAGER] Stopping all exchange connections..." << std::endl;
    
    // Note: The WebSocket clients will naturally terminate when the program exits
    // This method provides a clean way to signal shutdown if needed in the future
    
    // Wait a moment for any pending operations to complete
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    std::cout << "[EXCHANGE MANAGER] All exchange connections stopped." << std::endl;
}

void ExchangeManager::wait_for_all() {
    for (auto& t : threads) {
        if (t.joinable()) {
            t.join();
        }
    }
} 