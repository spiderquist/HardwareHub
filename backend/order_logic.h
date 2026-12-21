#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>

struct OrderPreparation {
    int status = 200;
    nlohmann::json error;
    nlohmann::json products;
    nlohmann::json items = nlohmann::json::array();
    std::int64_t total = 0;
};

OrderPreparation prepareOrder(
    const nlohmann::json& products,
    const nlohmann::json& data
);