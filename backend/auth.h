#pragma once

#include "crow.h"
#include <nlohmann/json.hpp>

void setupAuthRoutes(crow::SimpleApp& app);

nlohmann::json getAuthenticatedUser(
    const crow::request& request
);

bool authOriginAllowed(
    const crow::request& request
);