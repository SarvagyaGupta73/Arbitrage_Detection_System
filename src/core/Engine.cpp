#include "Engine.hpp"
#include <iomanip>

Engine& Engine::instance() {
    static Engine inst;
    return inst;
}

void Engine::log_throughput_and_latency() {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_throughput_log).count();
    if (elapsed >= 1) {
        uint64_t updates = market_update_count.load();
        uint64_t last_updates = last_logged_update_count.exchange(updates);
        uint64_t updates_this_period = updates - last_updates;
        double avg_latency_ms = 0.0;
        if (latency_sample_count > 0) {
            avg_latency_ms = (total_latency_ns.load() / 1e6) / latency_sample_count.load();
        }
        std::cout << "[PERF] Throughput: " << updates_this_period << " updates/sec, Avg Latency: " << std::fixed << std::setprecision(3) << avg_latency_ms << " ms" << std::endl;
        last_throughput_log = now;
        // Reset latency samples for next period
        total_latency_ns = 0;
        latency_sample_count = 0;
    }
}

void Engine::record_latency(uint64_t latency_ns) {
    total_latency_ns += latency_ns;
    latency_sample_count++;
}

void Engine::reset_metrics() {
    market_update_count = 0;
    last_logged_update_count = 0;
    total_latency_ns = 0;
    latency_sample_count = 0;
    last_throughput_log = std::chrono::steady_clock::now();
} 