cmake_minimum_required(VERSION 3.10)
project(synthetic_arb_engine)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add include directories
include_directories(${CMAKE_SOURCE_DIR}/src)
include_directories(${CMAKE_SOURCE_DIR}/include)
# websocketpp headers are in include/websocketpp/websocketpp, so add that path
include_directories(${CMAKE_SOURCE_DIR}/include/websocketpp)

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
# Try to find Boost, but if it fails, we'll manually set paths
set(BOOST_ROOT "C:/MinGW/dependencies/boost_1_69_0" CACHE PATH "Boost root directory")
set(Boost_LIBRARY_DIRS "${BOOST_ROOT}/stage/lib" CACHE PATH "Boost library directory")
set(Boost_USE_STATIC_LIBS ON)
set(Boost_USE_MULTITHREADED ON)

find_package(Boost QUIET COMPONENTS system thread)

# If FindBoost failed, manually set up Boost
if(NOT Boost_FOUND)
    message(STATUS "FindBoost failed, setting up Boost manually")
    set(Boost_FOUND TRUE)
    set(Boost_VERSION "1.69.0")
    set(Boost_INCLUDE_DIRS "${BOOST_ROOT}")
    set(Boost_LIBRARY_DIRS "${BOOST_ROOT}/stage/lib")
    set(Boost_SYSTEM_LIBRARY "${Boost_LIBRARY_DIRS}/libboost_system-mgw152-mt-x64-1_69.a")
    set(Boost_THREAD_LIBRARY "${Boost_LIBRARY_DIRS}/libboost_thread-mgw152-mt-x64-1_69.a")
    set(Boost_LIBRARIES ${Boost_SYSTEM_LIBRARY} ${Boost_THREAD_LIBRARY})
    add_library(Boost::system STATIC IMPORTED)
    set_target_properties(Boost::system PROPERTIES
        IMPORTED_LOCATION "${Boost_SYSTEM_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${Boost_INCLUDE_DIRS}"
    )
    add_library(Boost::thread STATIC IMPORTED)
    set_target_properties(Boost::thread PROPERTIES
        IMPORTED_LOCATION "${Boost_THREAD_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${Boost_INCLUDE_DIRS}"
        INTERFACE_LINK_LIBRARIES "Boost::system"
    )
endif()

add_executable(synthetic_arb_engine ${SOURCES})

# Link OpenSSL and Boost
if(OpenSSL_FOUND)
    target_link_libraries(synthetic_arb_engine OpenSSL::SSL OpenSSL::Crypto)
endif()
if(Boost_FOUND)
    target_link_libraries(synthetic_arb_engine Boost::system Boost::thread)
    target_include_directories(synthetic_arb_engine PRIVATE ${Boost_INCLUDE_DIRS})
endif()

# Link Windows system libraries (required for Boost ASIO and OpenSSL on Windows)
if(WIN32)
    target_link_libraries(synthetic_arb_engine ws2_32 crypt32)
endif() 