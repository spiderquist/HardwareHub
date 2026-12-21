#include "orders.h"
#include "order_logic.h"
#include "auth.h"

#include <windows.h>

#include <ctime>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

using json = nlohmann::json;

std::mutex catalogMutex;

namespace {

const std::filesystem::path ordersPath =
    "backend/data/orders.json";

json orders = json::array();
std::int64_t nextProductId = 1;
crow::response respond(
    int status,
    const json& data
) {
    crow::response response(status, data.dump());

    response.set_header(
        "Content-Type",
        "application/json; charset=utf-8"
    );

    response.set_header("Cache-Control", "no-store");

    return response;
}

std::string currentDate() {
    std::time_t now = std::time(nullptr);

    std::tm time{};
    gmtime_s(&time, &now);

    char buffer[32];

    std::strftime(
        buffer,
        sizeof(buffer),
        "%Y-%m-%dT%H:%M:%SZ",
        &time
    );

    return buffer;
}

void loadStore(json& products) {
    if (!std::filesystem::exists(ordersPath)) {
        return;
    }

    std::ifstream file(ordersPath);

    if (!file) {
        throw std::runtime_error("Cannot open orders.json");
    }

    json data;
    file >> data;

    if (!data.is_object() ||
        !data.contains("orders") ||
        !data.contains("products") ||
        !data["orders"].is_array() ||
        !data["products"].is_array()) {

        throw std::runtime_error("Invalid orders.json");
    }

   orders = data["orders"];
   products = data["products"];

nextProductId = data.value(
    "nextProductId",
    std::int64_t{1}
);
}

void saveStore(
    const json& updatedOrders,
    const json& updatedProducts
) {
    auto temporaryPath = ordersPath;
    temporaryPath += ".tmp";

    json data = {
    {"orders", updatedOrders},
    {"products", updatedProducts},
    {"nextProductId", nextProductId}
};

    std::ofstream file(temporaryPath);

    if (!file) {
        throw std::runtime_error("Cannot save orders");
    }

    file << data.dump(4);
    file.close();

    if (!file) {
        throw std::runtime_error("Cannot write orders");
    }

    if (!MoveFileExW(
        temporaryPath.c_str(),
        ordersPath.c_str(),
        MOVEFILE_REPLACE_EXISTING |
        MOVEFILE_WRITE_THROUGH
    )) {
        throw std::runtime_error("Cannot replace orders file");
    }
}

}

void setupOrderRoutes(
    crow::SimpleApp& app,
    json& products
) {
    loadStore(products);

    CROW_ROUTE(app, "/api/orders")
        .methods(
            crow::HTTPMethod::GET,
            crow::HTTPMethod::POST
        )
    ([&products](const crow::request& request) {
        auto user = getAuthenticatedUser(request);

        if (user.is_null()) {
            return respond(401, {
                {"error", "Not authorized"}
            });
        }

        auto userId = user.at("id").get<std::string>();

        std::lock_guard<std::mutex> lock(catalogMutex);

        if (request.method == crow::HTTPMethod::GET) {
            json result = json::array();

            for (auto it = orders.rbegin();
                 it != orders.rend();
                 ++it) {

                if (it->at("userId") == userId) {
                    result.push_back(*it);
                }
            }

            return respond(200, result);
        }

        if (!authOriginAllowed(request)) {
            return respond(403, {
                {"error", "Forbidden"}
            });
        }

        if (request.body.size() > 32768) {
            return respond(413, {
                {"error", "Request too large"}
            });
        }
auto data = json::parse(
    request.body,
    nullptr,
    false
);
        auto prepared = prepareOrder(products, data);

if (prepared.status != 200) {
    return respond(prepared.status, prepared.error);
}

auto& updatedProducts = prepared.products;
auto& orderItems = prepared.items;
auto total = prepared.total;
        json order = {
            {"id", orders.size() + 1},
            {"userId", userId},
            {"createdAt", currentDate()},
            {"items", orderItems},
            {"total", total},
            {"status", "created"}
        };

        auto updatedOrders = orders;

        updatedOrders.push_back(order);

        try {
            saveStore(
                updatedOrders,
                updatedProducts
            );

            orders = std::move(updatedOrders);
            products = std::move(updatedProducts);

            return respond(201, {
                {"order", order}
            });
        } catch (const std::exception&) {
            return respond(500, {
                {"error", "Cannot save order"}
            });
        }
    });
}
std::int64_t allocateProductId(const nlohmann::json& products) {
    for (const auto& product : products) {
        auto id = product.at("id").get<std::int64_t>();

        if (id >= nextProductId) {
            nextProductId = id + 1;
        }
    }

    for (const auto& order : orders) {
        for (const auto& item : order.at("items")) {
            auto id = item.at("productId").get<std::int64_t>();

            if (id >= nextProductId) {
                nextProductId = id + 1;
            }
        }
    }

    return nextProductId++;
}
nlohmann::json& getOrdersStorage() {
    return orders;
}

void persistAdminStore(
    const nlohmann::json& updatedOrders,
    const nlohmann::json& updatedProducts
) {
    saveStore(updatedOrders, updatedProducts);
}