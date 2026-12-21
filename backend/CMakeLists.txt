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