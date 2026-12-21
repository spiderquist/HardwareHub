#include "catalog.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

using nlohmann::json;

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template<typename Exception, typename Function>
void requireThrows(Function function) {
    try {
        function();
    } catch (const Exception&) {
        return;
    }

    throw std::runtime_error("Expected exception was not thrown");
}

class TestDirectory {
public:
    std::filesystem::path path;

    TestDirectory() {
        auto timestamp = std::chrono::steady_clock::now()
            .time_since_epoch().count();

        path = std::filesystem::temp_directory_path() /
            ("HardwareHub-tests-" + std::to_string(timestamp));

        if (!std::filesystem::create_directory(path)) {
            throw std::runtime_error("Cannot create test directory");
        }
    }

    ~TestDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

json createProducts() {
    return json::array({
        {
            {"id", 1},
            {"name", "AMD Ryzen 5 7600"},
            {"price", 18990},
            {"stock", 12}
        },
        {
            {"id", 2},
            {"name", "GeForce RTX 4060"},
            {"price", 34990},
            {"stock", 7}
        }
    });
}

void writeFile(
    const std::filesystem::path& path,
    const std::string& content
) {
    std::ofstream file(path);

    if (!file) {
        throw std::runtime_error("Cannot create test file");
    }

    file << content;

    if (!file) {
        throw std::runtime_error("Cannot write test file");
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        return 1;
    }

    const std::string test = argv[1];

    try {
        if (test == "load_valid") {
            TestDirectory directory;

            auto path = directory.path / "products.json";
            auto expected = createProducts();

            writeFile(path, expected.dump());

            auto products = loadProducts(path);

            require(products == expected, "Catalog does not match");
        }
        else if (test == "load_empty") {
            TestDirectory directory;

            auto path = directory.path / "products.json";

            writeFile(path, "[]");

            auto products = loadProducts(path);

            require(products.is_array(), "Expected array");
            require(products.empty(), "Expected empty catalog");
        }
        else if (test == "load_missing") {
            TestDirectory directory;

            auto path = directory.path / "missing.json";

            requireThrows<std::runtime_error>([&]() {
                loadProducts(path);
            });
        }
        else if (test == "load_invalid_type") {
            TestDirectory directory;

            auto path = directory.path / "products.json";

            writeFile(path, R"({"id":1})");

            requireThrows<std::runtime_error>([&]() {
                loadProducts(path);
            });
        }
        else if (test == "load_invalid_json") {
            TestDirectory directory;

            auto path = directory.path / "products.json";

            writeFile(path, "[{invalid}");

            requireThrows<json::parse_error>([&]() {
                loadProducts(path);
            });
        }
        else if (test == "find_existing") {
            auto products = createProducts();
            auto product = findProduct(products, 2);

            require(product.has_value(), "Product not found");

            require(
                product->at("name") == "GeForce RTX 4060",
                "Wrong product"
            );

            require(
                product->at("price") == 34990,
                "Wrong product price"
            );
        }
        else if (test == "find_missing") {
            auto products = createProducts();
            auto product = findProduct(products, 999);

            require(!product.has_value(), "Unexpected product");
        }
        else if (test == "find_empty") {
            auto product = findProduct(json::array(), 1);

            require(!product.has_value(), "Unexpected product");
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