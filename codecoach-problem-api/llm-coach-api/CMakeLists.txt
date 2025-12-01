cmake_minimum_required(VERSION 3.20)
project(codecoach-llm-coach-api LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
        crow
        GIT_REPOSITORY https://github.com/CrowCpp/crow.git
        GIT_TAG v1.2.0
)
FetchContent_MakeAvailable(crow)

find_package(nlohmann_json CONFIG REQUIRED)
find_package(cpr CONFIG REQUIRED)   # <-- NUEVO

add_executable(codecoach-llm-coach-api
        src/main.cpp
        src/Models.h
        src/Analyzer.h
        src/Analyzer.cpp
        src/LLMClient.h
        src/LLMClient.cpp
)

target_link_libraries(codecoach-llm-coach-api
        PRIVATE
        Crow::Crow
        nlohmann_json::nlohmann_json
        cpr::cpr                        # <-- NUEVO
)
