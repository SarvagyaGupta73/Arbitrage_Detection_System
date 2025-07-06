cmake_minimum_required(VERSION 3.10)
project(synthetic_arb_engine)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add include directories
include_directories(${CMAKE_SOURCE_DIR}/src)
include_directories(${CMAKE_SOURCE_DIR}/include)

# Gather all source files
file(GLOB_RECURSE SOURCES
    ${CMAKE_SOURCE_DIR}/src/*.cpp
)

# Add BybitWSClient explicitly in case GLOB misses new files
list(APPEND SOURCES src/exchanges/BybitWSClient.cpp)
# Add OKXWSClient explicitly in case GLOB misses new files
list(APPEND SOURCES src/exchanges/OKXWSClient.cpp)
# Add new handler and router files
list(APPEND SOURCES src/exchanges/handlers/BinanceHandlers.cpp)
list(APPEND SOURCES src/exchanges/routers/BinanceRouter.cpp)
# Add Binance futures router
list(APPEND SOURCES src/exchanges/routers/BinanceFuturesRouter.cpp)
# Add Bybit handlers and routers
list(APPEND SOURCES src/exchanges/handlers/BybitHandlers.cpp)
list(APPEND SOURCES src/exchanges/routers/BybitRouter.cpp)
# Add Bybit futures handlers and routers
list(APPEND SOURCES src/exchanges/handlers/BybitFuturesHandlers.cpp)
list(APPEND SOURCES src/exchanges/routers/BybitFuturesRouter.cpp)
# Add OKX handlers and routers
list(APPEND SOURCES src/exchanges/handlers/OKXHandlers.cpp)
list(APPEND SOURCES src/exchanges/routers/OKXRouter.cpp)
# Add OKX futures router
list(APPEND SOURCES src/exchanges/routers/OKXFuturesRouter.cpp)

# Add ExchangeManager
list(APPEND SOURCES src/exchanges/ExchangeManager.cpp)
# Add ArbitrageEngine
list(APPEND SOURCES src/core/ArbitrageEngine.cpp)
# Add SyntheticPricingEngine
list(APPEND SOURCES src/core/SyntheticPricingEngine.cpp)

# Find OpenSSL
find_package(OpenSSL REQUIRED)
# Find Boost (for asio/ssl)
find_package(Boost REQUIRED COMPONENTS system thread)

add_executable(synthetic_arb_engine ${SOURCES})

# Link OpenSSL and Boost
if(OpenSSL_FOUND)
    target_link_libraries(synthetic_arb_engine OpenSSL::SSL OpenSSL::Crypto)
endif()
if(Boost_FOUND)
    target_link_libraries(synthetic_arb_engine Boost::system Boost::thread)
endif() 