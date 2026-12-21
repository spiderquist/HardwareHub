#include "crow.h"
#include "catalog.h"
#include "auth.h"
#include "orders.h"
#include "admin.h"

#include <iostream>
#include <mutex>

crow::response jsonResponse(
    const nlohmann::json& data,
    int status = 200
) {
    crow::response response(status, data.dump());

    response.set_header(
        "Content-Type",
        "application/json; charset=utf-8"
    );

    return response;
}

int main() {
    crow::SimpleApp app;

    nlohmann::json products;

    try {
        products = loadProducts("backend/data/products.json");

        setupAuthRoutes(app);
        setupOrderRoutes(app, products);
        setupAdminRoutes(app, products);

    } catch (const std::exception& error) {
        std::cerr << error.what() << std::endl;
        return 1;
    }

    CROW_ROUTE(app, "/")([]() {
        return "HardwareHub API";
    });

    CROW_ROUTE(app, "/api/health")([]() {
        crow::json::wvalue result;

        result["status"] = "ok";
        result["service"] = "HardwareHub";

        return result;
    });

    CROW_ROUTE(app, "/api/products")([&products]() {
        std::lock_guard<std::mutex> lock(catalogMutex);

        return jsonResponse(products);
    });

    CROW_ROUTE(app, "/api/products/<int>")(
        [&products](std::int64_t id) {
            std::lock_guard<std::mutex> lock(catalogMutex);

            auto product = findProduct(products, id);

            if (!product.has_value()) {
                return jsonResponse(
                    {{"error", "Product not found"}},
                    404
                );
            }

            return jsonResponse(product.value());
        }
    );

    app.bindaddr("127.0.0.1").port(8080).run();

    return 0;
}