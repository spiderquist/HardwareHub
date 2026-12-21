#include "order_logic.h"

#include <iostream>
#include <stdexcept>
#include <string>

using nlohmann::json;

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

json createProducts() {
    return json::array({
        {
            {"id", 1},
            {"name", "Processor"},
            {"price", 10000},
            {"stock", 5}
        },
        {
            {"id", 2},
            {"name", "Graphics card"},
            {"price", 25000},
            {"stock", 3}
        }
    });
}

json makeItem(int id, int quantity) {
    return {
        {"productId", id},
        {"quantity", quantity}
    };
}

json makeRequest(const json& items) {
    return {{"items", items}};
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        return 1;
    }

    std::string test = argv[1];

    try {
        auto products = createProducts();

        if (test == "valid") {
            auto result = prepareOrder(
                products,
                makeRequest(json::array({
                    makeItem(1, 2),
                    makeItem(2, 1)
                }))
            );

            require(result.status == 200, "Order failed");
            require(result.total == 45000, "Wrong total");
            require(result.items.size() == 2, "Wrong items");
            require(result.products[0]["stock"] == 3, "Wrong stock");
            require(result.products[1]["stock"] == 2, "Wrong stock");
        }
        else if (test == "empty") {
            auto result = prepareOrder(
                products,
                makeRequest(json::array())
            );

            require(result.status == 400, "Expected 400");
        }
        else if (test == "invalid_item") {
            auto result = prepareOrder(
                products,
                makeRequest(json::array({
                    json{{"productId", 1}}
                }))
            );

            require(result.status == 400, "Expected 400");
        }
        else if (test == "invalid_quantity") {
            for (int quantity : {0, -1, 1001}) {
                auto result = prepareOrder(
                    products,
                    makeRequest(json::array({
                        makeItem(1, quantity)
                    }))
                );

                require(result.status == 400, "Expected 400");
            }
        }
        else if (test == "duplicate") {
            auto result = prepareOrder(
                products,
                makeRequest(json::array({
                    makeItem(1, 1),
                    makeItem(1, 2)
                }))
            );

            require(result.status == 400, "Expected 400");
        }
        else if (test == "missing_product") {
            auto result = prepareOrder(
                products,
                makeRequest(json::array({
                    makeItem(999, 1)
                }))
            );

            require(result.status == 404, "Expected 404");
        }
        else if (test == "insufficient_stock") {
            auto result = prepareOrder(
                products,
                makeRequest(json::array({
                    makeItem(1, 6)
                }))
            );

            require(result.status == 409, "Expected 409");
        }
        else if (test == "invalid_price") {
            products[0]["price"] = -100;

            auto result = prepareOrder(
                products,
                makeRequest(json::array({
                    makeItem(1, 1)
                }))
            );

            require(result.status == 500, "Expected 500");
        }
        else if (test == "server_price") {
            auto item = makeItem(1, 2);

            item["price"] = 1;

            auto result = prepareOrder(
                products,
                makeRequest(json::array({item}))
            );

            require(result.status == 200, "Order failed");
            require(result.total == 20000, "Wrong price");
        }
        else if (test == "failed_order_stock") {
            auto original = products;

            auto result = prepareOrder(
                products,
                makeRequest(json::array({
                    makeItem(1, 2),
                    makeItem(2, 10)
                }))
            );

            require(result.status == 409, "Expected 409");
            require(products == original, "Original stock changed");
            require(result.products.is_null(), "Partial order returned");
        }
        else {
            throw std::runtime_error("Unknown test");
        }

        std::cout << "PASSED: " << test << std::endl;

        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << test
            << ": " << error.what() << std::endl;

        return 1;
    }
}