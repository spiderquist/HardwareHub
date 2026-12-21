#include "crow.h"

int main() {
    crow::SimpleApp app;

    CROW_ROUTE(app, "/")([]() {
        return "HardwareHub API";
    });

    CROW_ROUTE(app, "/api/health")([]() {
        crow::json::wvalue result;

        result["status"] = "ok";
        result["service"] = "HardwareHub";

        return result;
    });

    app.bindaddr("127.0.0.1").port(8080).run();

    return 0;
}