#pragma once

#include "crow.h"
#include <nlohmann/json.hpp>

void setupAdminRoutes(
    crow::SimpleApp& app,
    nlohmann::json& products
);