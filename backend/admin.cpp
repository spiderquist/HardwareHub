#include "admin.h"
#include "auth.h"
#include "orders.h"

#include <cstdint>
#include <mutex>
#include <string>
#include <utility>

using json = nlohmann::json;

namespace {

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

int checkAdmin(const crow::request& request) {
    auto user = getAuthenticatedUser(request);

    if (user.is_null()) {
        return 401;
    }

    if (user.at("role") != "admin") {
        return 403;
    }

    if (!authOriginAllowed(request)) {
        return 403;
    }

    return 0;
}

crow::response accessError(int status) {
    return respond(status, {
        {"error", status == 401
            ? "Not authorized"
            : "Access denied"}
    });
}

bool validString(
    const json& data,
    const std::string& key,
    size_t maxLength
) {
    if (!data.contains(key) ||
        !data[key].is_string()) {

        return false;
    }

    auto value = data[key].get<std::string>();

    return !value.empty() &&
           value.size() <= maxLength &&
           value.find_first_not_of(" \t\r\n")
                != std::string::npos;
}

json parseProduct(const std::string& body) {
    if (body.size() > 16384) {
        return nullptr;
    }

    auto data = json::parse(body, nullptr, false);

    if (!data.is_object()) {
        return nullptr;
    }

    if (!validString(data, "name", 300) ||
        !validString(data, "brand", 150) ||
        !validString(data, "category", 150) ||
        !validString(data, "description", 3000)) {

        return nullptr;
    }

    if (!data.contains("price") ||
        !data["price"].is_number_integer() ||
        !data.contains("stock") ||
        !data["stock"].is_number_integer() ||
        !data.contains("specs") ||
        !data["specs"].is_array() ||
        data["specs"].size() > 30) {

        return nullptr;
    }

    auto price = data["price"].get<std::int64_t>();
    auto stock = data["stock"].get<std::int64_t>();

    if (price <= 0 ||
        price > 1000000000 ||
        stock < 0 ||
        stock > 1000000) {

        return nullptr;
    }

    for (const auto& spec : data["specs"]) {
        if (!spec.is_string() ||
            spec.get<std::string>().size() > 300) {

            return nullptr;
        }
    }

    return {
        {"name", data["name"]},
        {"brand", data["brand"]},
        {"category", data["category"]},
        {"description", data["description"]},
        {"price", price},
        {"stock", stock},
        {"specs", data["specs"]}
    };
}

}

void setupAdminRoutes(
    crow::SimpleApp& app,
    json& products
) {
    CROW_ROUTE(app, "/api/admin/products")
        .methods(
            crow::HTTPMethod::Get,
            crow::HTTPMethod::Post
        )
    ([&products](const crow::request& request) {
        int access = checkAdmin(request);

        if (access != 0) {
            return accessError(access);
        }

        std::lock_guard<std::mutex> lock(catalogMutex);

        if (request.method == crow::HTTPMethod::Get) {
            return respond(200, products);
        }

        auto product = parseProduct(request.body);

        if (product.is_null()) {
            return respond(400, {
                {"error", "Invalid product data"}
            });
        }

        try {
            product["id"] = allocateProductId(products);

            auto updatedProducts = products;

            updatedProducts.push_back(product);

            persistAdminStore(
                getOrdersStorage(),
                updatedProducts
            );

            products = std::move(updatedProducts);

            return respond(201, {
                {"product", product}
            });
        } catch (const std::exception&) {
            return respond(500, {
                {"error", "Cannot save product"}
            });
        }
    });

    CROW_ROUTE(app, "/api/admin/products/<int>")
        .methods(
            crow::HTTPMethod::Put,
            crow::HTTPMethod::Delete
        )
    ([&products](
        const crow::request& request,
        std::int64_t id
    ) {
        int access = checkAdmin(request);

        if (access != 0) {
            return accessError(access);
        }

        std::lock_guard<std::mutex> lock(catalogMutex);

        auto updatedProducts = products;

        for (auto it = updatedProducts.begin();
             it != updatedProducts.end();
             ++it) {

            if (it->at("id") != id) {
                continue;
            }

            json result;

            if (request.method == crow::HTTPMethod::Delete) {
                updatedProducts.erase(it);

                result = {
                    {"message", "Product deleted"}
                };
            } else {
                auto product = parseProduct(request.body);

                if (product.is_null()) {
                    return respond(400, {
                        {"error", "Invalid product data"}
                    });
                }

                product["id"] = id;

                *it = product;

                result = {
                    {"product", product}
                };
            }

            try {
                persistAdminStore(
                    getOrdersStorage(),
                    updatedProducts
                );

                products = std::move(updatedProducts);

                return respond(200, result);
            } catch (const std::exception&) {
                return respond(500, {
                    {"error", "Cannot save product"}
                });
            }
        }

        return respond(404, {
            {"error", "Product not found"}
        });
    });

    CROW_ROUTE(app, "/api/admin/orders")
    ([](const crow::request& request) {
        int access = checkAdmin(request);

        if (access != 0) {
            return accessError(access);
        }

        std::lock_guard<std::mutex> lock(catalogMutex);

        return respond(200, getOrdersStorage());
    });

    CROW_ROUTE(app, "/api/admin/orders/<int>")
        .methods(crow::HTTPMethod::Put)
    ([&products](
        const crow::request& request,
        std::int64_t id
    ) {
        int access = checkAdmin(request);

        if (access != 0) {
            return accessError(access);
        }

        if (request.body.size() > 4096) {
            return respond(413, {
                {"error", "Request too large"}
            });
        }

        auto data = json::parse(
            request.body,
            nullptr,
            false
        );

        if (!data.is_object() ||
            !data.contains("status") ||
            !data["status"].is_string()) {

            return respond(400, {
                {"error", "Invalid status"}
            });
        }

        auto status = data["status"].get<std::string>();

        if (status != "created" &&
            status != "processing" &&
            status != "completed") {

            return respond(400, {
                {"error", "Invalid status"}
            });
        }

        std::lock_guard<std::mutex> lock(catalogMutex);

        auto updatedOrders = getOrdersStorage();

        for (auto& order : updatedOrders) {
            if (order.at("id") != id) {
                continue;
            }

            order["status"] = status;

            try {
                json result = {{"order", order}};

                persistAdminStore(
                    updatedOrders,
                    products
                );

                getOrdersStorage() = std::move(updatedOrders);

                return respond(200, result);
            } catch (const std::exception&) {
                return respond(500, {
                    {"error", "Cannot update order"}
                });
            }
        }

        return respond(404, {
            {"error", "Order not found"}
        });
    });
}