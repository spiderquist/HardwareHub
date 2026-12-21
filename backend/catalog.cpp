#include "catalog.h"

#include <fstream>
#include <stdexcept>

nlohmann::json loadProducts(const std::filesystem::path& path) {
    std::ifstream file(path);

    if (!file.is_open()) {
        throw std::runtime_error("Unable to open products.json");
    }

    nlohmann::json products;
    file >> products;

    if (!products.is_array()) {
        throw std::runtime_error("Invalid product catalog");
    }

    return products;
}

std::optional<nlohmann::json> findProduct(
    const nlohmann::json& products,
    std::int64_t id
) {
    for (const auto& product : products) {
        if (product.at("id").get<std::int64_t>() == id) {
            return product;
        }
    }

    return std::nullopt;
}