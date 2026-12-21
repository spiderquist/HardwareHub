cmake_minimum_required(VERSION 3.20)

project(HardwareHub LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG asio-1-30-2
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR unused
)

FetchContent_Declare(
    crow
    GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
    GIT_TAG v1.2.1
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR unused
)

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(asio crow nlohmann_json)

find_package(Threads REQUIRED)

add_executable(hardwarehub
    main.cpp
    catalog.cpp
    auth.cpp
    orders.cpp
    admin.cpp
    order_logic.cpp
)

target_include_directories(hardwarehub PRIVATE
    ${asio_SOURCE_DIR}/asio/include
    ${crow_SOURCE_DIR}/include
)

target_compile_definitions(hardwarehub PRIVATE ASIO_STANDALONE)

target_link_libraries(hardwarehub PRIVATE
    Threads::Threads
    nlohmann_json::nlohmann_json
)

if(WIN32)
    target_compile_definitions(hardwarehub PRIVATE _WIN32_WINNT=0x0A00 NOMINMAX)
    target_link_libraries(hardwarehub PRIVATE ws2_32 mswsock bcrypt)
else()
    message(FATAL_ERROR "Authentication currently requires Windows")
endif()

if(MSVC)
    target_compile_options(hardwarehub PRIVATE /utf-8)
endif()
enable_testing()

add_executable(catalog_tests
    tests/catalog_tests.cpp
    catalog.cpp
)

target_include_directories(catalog_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(catalog_tests PRIVATE
    nlohmann_json::nlohmann_json
)

if(MSVC)
    target_compile_options(catalog_tests PRIVATE /utf-8)
endif()

add_test(NAME CatalogLoadValid
    COMMAND catalog_tests load_valid)

add_test(NAME CatalogLoadEmpty
    COMMAND catalog_tests load_empty)

add_test(NAME CatalogLoadMissing
    COMMAND catalog_tests load_missing)

add_test(NAME CatalogInvalidType
    COMMAND catalog_tests load_invalid_type)

add_test(NAME CatalogInvalidJson
    COMMAND catalog_tests load_invalid_json)

add_test(NAME CatalogFindExisting
    COMMAND catalog_tests find_existing)

add_test(NAME CatalogFindMissing
    COMMAND catalog_tests find_missing)

add_test(NAME CatalogFindEmpty
    COMMAND catalog_tests find_empty)
    add_executable(order_tests
    tests/order_tests.cpp
    order_logic.cpp
)

target_include_directories(order_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(order_tests PRIVATE
    nlohmann_json::nlohmann_json
)

if(MSVC)
    target_compile_options(order_tests PRIVATE /utf-8)
endif()

add_test(NAME OrderValid
    COMMAND order_tests valid)

add_test(NAME OrderEmpty
    COMMAND order_tests empty)

add_test(NAME OrderInvalidItem
    COMMAND order_tests invalid_item)

add_test(NAME OrderInvalidQuantity
    COMMAND order_tests invalid_quantity)

add_test(NAME OrderDuplicate
    COMMAND order_tests duplicate)

add_test(NAME OrderMissingProduct
    COMMAND order_tests missing_product)

add_test(NAME OrderInsufficientStock
    COMMAND order_tests insufficient_stock)

add_test(NAME OrderInvalidPrice
    COMMAND order_tests invalid_price)

add_test(NAME OrderServerPrice
    COMMAND order_tests server_price)

add_test(NAME OrderFailedStock
    COMMAND order_tests failed_order_stock)