#pragma once
#include <cstdint>

struct MarkFunding {
    double mark_price = 0.0;
    double index_price = 0.0;
    double funding_rate = 0.0;
    uint64_t next_funding_time = 0;
}; 