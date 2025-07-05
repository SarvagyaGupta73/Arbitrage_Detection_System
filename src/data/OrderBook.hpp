#pragma once
#include <vector>
#include <utility>
#include <cstdint>

struct OrderBook {
    std::vector<std::pair<double, double>> bids; // price, qty
    std::vector<std::pair<double, double>> asks;
    uint64_t event_time = 0;
}; 