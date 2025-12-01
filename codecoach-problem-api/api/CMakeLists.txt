cmake_minimum_required(VERSION 3.20)
project(codecoach-problem-api LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Crow via FetchContent
include(FetchContent)
FetchContent_Declare(
        crow
        GIT_REPOSITORY https://github.com/CrowCpp/crow.git
        GIT_TAG v1.2.0
)
FetchContent_MakeAvailable(crow)

# Paquetes desde vcpkg (CONFIG)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(mongocxx CONFIG REQUIRED)
find_package(bsoncxx CONFIG REQUIRED)

add_executable(codecoach-problem-api
        src/main.cpp
        src/Models.h
        src/ProblemRepository.h
        src/ProblemRepository.cpp
        src/Executor.h
        src/Executor.cpp
        src/SimpleList.h
)

# Detecta si vcpkg generó targets estáticos o compartidos
if (TARGET mongo::mongocxx_static AND TARGET mongo::bsoncxx_static)
    set(MONGO_LIBS mongo::mongocxx_static mongo::bsoncxx_static)
elseif (TARGET mongo::mongocxx AND TARGET mongo::bsoncxx)
    set(MONGO_LIBS mongo::mongocxx mongo::bsoncxx)
else()
    message(FATAL_ERROR "No se encontraron targets de mongocxx/bsoncxx (static o shared).")
endif()

target_link_libraries(codecoach-problem-api
        PRIVATE
        Crow::Crow
        ${MONGO_LIBS}
        nlohmann_json::nlohmann_json
)

# Opcional, a veces ayuda en contenedores recientes
target_compile_definitions(codecoach-problem-api PRIVATE _GLIBCXX_USE_CXX11_ABI=1)
