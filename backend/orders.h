#pragma once

#include "crow.h"
#include <nlohmann/json.hpp>
#include <mutex>

extern std::mutex catalogMutex;

void setupOrderRoutes(
    crow::SimpleApp& app,
    nlohmann::json& products
);