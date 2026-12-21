#include "order_logic.h"
#include <set>

using json = nlohmann::json;

OrderPreparation prepareOrder(
    const json& products,
    const json& data
) {
    if (!data.is_object() ||
        !data.contains("items") ||
        !data["items"].is_array() ||
        data["items"].empty() ||
        data["items"].size() > 100) {

        return {400, {{"error", "Invalid order"}}};
    }

    OrderPreparation result;

    result.products = products;

    std::set<std::int64_t> usedIds;

    for (const auto& item : data["items"]) {
        if (!item.is_object() ||
            !item.contains("productId") ||
            !item.contains("quantity") ||
            !item["productId"].is_number_integer() ||
            !item["quantity"].is_number_integer()) {

            return {400, {{"error", "Invalid order item"}}};
        }

        auto productId =
            item["productId"].get<std::int64_t>();

        auto quantity =
            item["quantity"].get<std::int64_t>();

        if (productId <= 0 ||
            quantity <= 0 ||
            quantity > 1000) {

            return {400, {{"error", "Invalid quantity"}}};
        }

        if (!usedIds.insert(productId).second) {
            return {400, {{"error", "Duplicate product"}}};
        }

        bool found = false;

        for (auto& product : result.products) {
            if (product.at("id") != productId) {
                continue;
            }

            found = true;

            auto stock =
                product.at("stock").get<std::int64_t>();

            if (quantity > stock) {
                return {409, {
                    {"error", "Not enough stock"},
                    {"productId", productId}
                }};
            }

            auto price =
                product.at("price").get<std::int64_t>();

            if (price < 0 || price > 1000000000) {
                return {500, {
                    {"error", "Invalid product price"}
                }};
            }

            auto subtotal = price * quantity;

            result.total += subtotal;

            result.items.push_back({
                {"productId", productId},
                {"name", product.at("name")},
                {"price", price},
                {"quantity", quantity},
                {"subtotal", subtotal}
            });

            product["stock"] = stock - quantity;

            break;
        }

        if (!found) {
            return {404, {
                {"error", "Product not found"},
                {"productId", productId}
            }};
        }
    }

    return result;
}