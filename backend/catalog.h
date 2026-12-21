#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <nlohmann/json.hpp>

nlohmann::json loadProducts(const std::filesystem::path& path);

std::optional<nlohmann::json> findProduct(
    const nlohmann::json& products,
    std::int64_t id
);