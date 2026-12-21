#pragma once

#include "crow.h"
#include <nlohmann/json.hpp>
#include <mutex>
#include <cstdint>

extern std::mutex catalogMutex;

void setupOrderRoutes(
    crow::SimpleApp& app,
    nlohmann::json& products
);

nlohmann::json& getOrdersStorage();

void persistAdminStore(
    const nlohmann::json& updatedOrders,
    const nlohmann::json& updatedProducts
);

std::int64_t allocateProductId(
    const nlohmann::json& products
);