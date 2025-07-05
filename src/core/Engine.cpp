#include "Engine.hpp"

Engine& Engine::instance() {
    static Engine inst;
    return inst;
} 