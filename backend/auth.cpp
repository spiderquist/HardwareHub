#include "auth.h"
#include <nlohmann/json.hpp>

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <chrono>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

namespace {

const std::filesystem::path usersPath =
    "backend/data/users.json";

struct Session {
    std::string userId;
    Clock::time_point expires;
};

json users = json::array();

std::unordered_map<std::string, Session> sessions;

std::mutex authMutex;

Clock::time_point attemptWindow = Clock::now();
int attempts = 0;

std::string toHex(const std::vector<unsigned char>& bytes) {
    const char* digits = "0123456789abcdef";
    std::string result;

    for (unsigned char byte : bytes) {
        result += digits[byte >> 4];
        result += digits[byte & 15];
    }

    return result;
}

std::string randomHex(size_t size) {
    std::vector<unsigned char> bytes(size);

    if (BCryptGenRandom(
        nullptr,
        bytes.data(),
        static_cast<ULONG>(bytes.size()),
        BCRYPT_USE_SYSTEM_PREFERRED_RNG
    ) != 0) {
        throw std::runtime_error("Random generation failed");
    }

    return toHex(bytes);
}

std::string hashPassword(
    const std::string& password,
    const std::string& salt
) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;

    if (BCryptOpenAlgorithmProvider(
        &algorithm,
        BCRYPT_SHA256_ALGORITHM,
        nullptr,
        BCRYPT_ALG_HANDLE_HMAC_FLAG
    ) != 0) {
        throw std::runtime_error("Hash initialization failed");
    }

    std::vector<unsigned char> passwordBytes(
        password.begin(), password.end()
    );

    std::vector<unsigned char> saltBytes(
        salt.begin(), salt.end()
    );

    std::vector<unsigned char> hash(32);

    auto status = BCryptDeriveKeyPBKDF2(
        algorithm,
        passwordBytes.data(),
        static_cast<ULONG>(passwordBytes.size()),
        saltBytes.data(),
        static_cast<ULONG>(saltBytes.size()),
        600000,
        hash.data(),
        static_cast<ULONG>(hash.size()),
        0
    );

    BCryptCloseAlgorithmProvider(algorithm, 0);

    if (status != 0) {
        throw std::runtime_error("Password hashing failed");
    }

    return toHex(hash);
}

bool equalHashes(
    const std::string& first,
    const std::string& second
) {
    if (first.size() != second.size()) {
        return false;
    }

    unsigned int difference = 0;

    for (size_t i = 0; i < first.size(); ++i) {
        difference |= first[i] ^ second[i];
    }

    return difference == 0;
}

void loadUsers() {
    if (!std::filesystem::exists(usersPath)) {
        return;
    }

    std::ifstream file(usersPath);

    if (!file) {
        throw std::runtime_error("Cannot open users.json");
    }

    file >> users;

    if (!users.is_array()) {
        throw std::runtime_error("Invalid users.json");
    }
}

void saveUsers(const json& data) {
    auto temporaryPath = usersPath;
    temporaryPath += ".tmp";

    std::ofstream file(temporaryPath);

    if (!file) {
        throw std::runtime_error("Cannot save users");
    }

    file << data.dump(4);
    file.close();

    if (!file) {
        throw std::runtime_error("Cannot write users");
    }

    if (!MoveFileExW(
        temporaryPath.c_str(),
        usersPath.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH
    )) {
        throw std::runtime_error("Cannot replace users file");
    }
}

std::string readString(
    const json& data,
    const std::string& key
) {
    if (!data.is_object() ||
        !data.contains(key) ||
        !data[key].is_string()) {
        return "";
    }

    return data[key].get<std::string>();
}

std::string normalizeEmail(std::string email) {
    std::transform(
        email.begin(),
        email.end(),
        email.begin(),
        [](unsigned char character) {
            return static_cast<char>(
                std::tolower(character)
            );
        }
    );

    return email;
}

bool validEmail(const std::string& email) {
    auto at = email.find('@');

    return email.size() <= 254 &&
           at != std::string::npos &&
           at > 0 &&
           at + 1 < email.size() &&
           email.find('@', at + 1) == std::string::npos &&
           email.find_first_of(" \t\r\n") == std::string::npos;
}

json publicUser(const json& user) {
    return {
        {"id", user.at("id")},
        {"name", user.at("name")},
        {"email", user.at("email")},
        {"role", user.at("role")}
    };
}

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

bool allowedOrigin(const crow::request& request) {
    auto origin = request.get_header_value("Origin");

    return origin.empty() ||
           origin == "http://127.0.0.1:5173" ||
           origin == "http://localhost:5173" ||
           origin == "http://127.0.0.1:8080" ||
           origin == "http://localhost:8080";
}

bool allowAttempt() {
    auto now = Clock::now();

    if (now - attemptWindow >= std::chrono::minutes(1)) {
        attemptWindow = now;
        attempts = 0;
    }

    if (attempts >= 20) {
        return false;
    }

    ++attempts;

    return true;
}

std::string getToken(const crow::request& request) {
    std::stringstream cookies(
        request.get_header_value("Cookie")
    );

    std::string cookie;

    while (std::getline(cookies, cookie, ';')) {
        auto start = cookie.find_first_not_of(" \t");

        if (start == std::string::npos) {
            continue;
        }

        cookie.erase(0, start);

        if (cookie.starts_with("session=")) {
            return cookie.substr(8);
        }
    }

    return "";
}

json currentUser(const crow::request& request) {
    auto token = getToken(request);
    auto session = sessions.find(token);

    if (session == sessions.end()) {
        return nullptr;
    }

    if (session->second.expires <= Clock::now()) {
        sessions.erase(session);
        return nullptr;
    }

    for (const auto& user : users) {
        if (user.at("id") == session->second.userId) {
            return publicUser(user);
        }
    }

    return nullptr;
}

crow::response createSession(
    const crow::request& request,
    const json& user,
    int status
) {
    auto now = Clock::now();

    for (auto it = sessions.begin();
         it != sessions.end();) {

        if (it->second.expires <= now) {
            it = sessions.erase(it);
        } else {
            ++it;
        }
    }

    sessions.erase(getToken(request));

    auto token = randomHex(32);

    sessions[token] = {
        user.at("id").get<std::string>(),
        now + std::chrono::hours(8)
    };

    auto response = respond(
        status,
        {{"user", publicUser(user)}}
    );

    response.set_header(
        "Set-Cookie",
        "session=" + token +
        "; HttpOnly; SameSite=Strict; Path=/; Max-Age=28800"
    );

    return response;
}

}

void setupAuthRoutes(crow::SimpleApp& app) {
    loadUsers();

    CROW_ROUTE(app, "/api/auth/register")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& request) {
        if (!allowedOrigin(request)) {
            return respond(403, {{"error", "Forbidden"}});
        }

        if (request.body.size() > 4096) {
            return respond(413, {{"error", "Request too large"}});
        }

        auto data = json::parse(request.body, nullptr, false);

        auto name = readString(data, "name");
        auto email = normalizeEmail(readString(data, "email"));
        auto password = readString(data, "password");

        if (name.empty() ||
            name.size() > 100 ||
            name.find_first_not_of(" \t\r\n") == std::string::npos ||
            !validEmail(email) ||
            password.size() < 15 ||
            password.size() > 128) {

            return respond(400, {
                {"error", "Invalid name, email or password"}
            });
        }

        std::lock_guard<std::mutex> lock(authMutex);

        if (!allowAttempt()) {
            return respond(429, {
                {"error", "Too many attempts"}
            });
        }

        for (const auto& user : users) {
            if (user.at("email") == email) {
                return respond(409, {
                    {"error", "Email already registered"}
                });
            }
        }

        try {
            auto salt = randomHex(16);

            json user = {
                {"id", randomHex(16)},
                {"name", name},
                {"email", email},
                {"salt", salt},
                {"passwordHash", hashPassword(password, salt)},
                {"role", "customer"}
            };

            auto updatedUsers = users;

            updatedUsers.push_back(user);
            saveUsers(updatedUsers);

            users = std::move(updatedUsers);

            return createSession(request, user, 201);
        } catch (const std::exception&) {
            return respond(500, {
                {"error", "Cannot register user"}
            });
        }
    });

    CROW_ROUTE(app, "/api/auth/login")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& request) {
        if (!allowedOrigin(request)) {
            return respond(403, {{"error", "Forbidden"}});
        }

        if (request.body.size() > 4096) {
            return respond(413, {{"error", "Request too large"}});
        }

        auto data = json::parse(request.body, nullptr, false);

        auto email = normalizeEmail(readString(data, "email"));
        auto password = readString(data, "password");

        if (!validEmail(email) ||
            password.empty() ||
            password.size() > 128) {

            return respond(400, {
                {"error", "Invalid email or password"}
            });
        }

        std::lock_guard<std::mutex> lock(authMutex);

        if (!allowAttempt()) {
            return respond(429, {
                {"error", "Too many attempts"}
            });
        }

        try {
            for (const auto& user : users) {
                if (user.at("email") != email) {
                    continue;
                }

                auto hash = hashPassword(
                    password,
                    user.at("salt").get<std::string>()
                );

                if (equalHashes(
                    hash,
                    user.at("passwordHash").get<std::string>()
                )) {
                    return createSession(request, user, 200);
                }

                return respond(401, {
                    {"error", "Invalid email or password"}
                });
            }

            hashPassword(
                password,
                "00000000000000000000000000000000"
            );

            return respond(401, {
                {"error", "Invalid email or password"}
            });
        } catch (const std::exception&) {
            return respond(500, {
                {"error", "Cannot log in"}
            });
        }
    });

    CROW_ROUTE(app, "/api/auth/me")
    ([](const crow::request& request) {
        std::lock_guard<std::mutex> lock(authMutex);

        auto user = currentUser(request);

        if (user.is_null()) {
            return respond(401, {
                {"error", "Not authorized"}
            });
        }

        return respond(200, {{"user", user}});
    });

    CROW_ROUTE(app, "/api/auth/logout")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& request) {
        if (!allowedOrigin(request)) {
            return respond(403, {{"error", "Forbidden"}});
        }

        std::lock_guard<std::mutex> lock(authMutex);

        sessions.erase(getToken(request));

        auto response = respond(200, {
            {"message", "Logged out"}
        });

        response.set_header(
            "Set-Cookie",
            "session=; HttpOnly; SameSite=Strict; Path=/; Max-Age=0"
        );

        return response;
    });

    CROW_ROUTE(app, "/api/admin/check")
    ([](const crow::request& request) {
        std::lock_guard<std::mutex> lock(authMutex);

        auto user = currentUser(request);

        if (user.is_null()) {
            return respond(401, {
                {"error", "Not authorized"}
            });
        }

        if (user.at("role") != "admin") {
            return respond(403, {
                {"error", "Access denied"}
            });
        }

        return respond(200, {{"user", user}});
    });
} nlohmann::json getAuthenticatedUser(
    const crow::request& request
) {
    std::lock_guard<std::mutex> lock(authMutex);

    return currentUser(request);
}

bool authOriginAllowed(
    const crow::request& request
) {
    return allowedOrigin(request);
}