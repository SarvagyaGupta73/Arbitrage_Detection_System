#pragma once
#include <cstdint>

struct Trade {
    double price = 0.0;
    double qty = 0.0;
    bool is_sell = false;
    uint64_t time = 0;
}; 