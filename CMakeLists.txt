cmake_minimum_required(VERSION 3.20)

project(XishanAlumniBackend VERSION 0.1.0 LANGUAGES CXX)

include(CTest)

option(ALUMNI_BUILD_SERVER "Build the Crow HTTP server" ON)
set(ALUMNI_CROW_SOURCE_DIR "" CACHE PATH "Optional path to a Crow source checkout")
set(ALUMNI_ASIO_INCLUDE_DIR "" CACHE PATH "Optional path to standalone Asio headers")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(alumni_core
    src/config/config.cpp
    src/core/endpoint_catalog.cpp
)

target_include_directories(alumni_core PUBLIC include)
target_compile_features(alumni_core PUBLIC cxx_std_20)

if(ALUMNI_BUILD_SERVER)
    if(NOT ALUMNI_CROW_SOURCE_DIR AND EXISTS "${CMAKE_SOURCE_DIR}/.tools/deps/Crow-master/CMakeLists.txt")
        set(ALUMNI_CROW_SOURCE_DIR "${CMAKE_SOURCE_DIR}/.tools/deps/Crow-master")
    endif()
    if(NOT ALUMNI_ASIO_INCLUDE_DIR AND EXISTS "${CMAKE_SOURCE_DIR}/.tools/deps/asio-master/include/asio.hpp")
        set(ALUMNI_ASIO_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/.tools/deps/asio-master/include")
    endif()

    if(ALUMNI_CROW_SOURCE_DIR)
        if(NOT EXISTS "${ALUMNI_CROW_SOURCE_DIR}/CMakeLists.txt")
            message(FATAL_ERROR "ALUMNI_CROW_SOURCE_DIR does not contain CMakeLists.txt")
        endif()
        if(NOT EXISTS "${ALUMNI_ASIO_INCLUDE_DIR}/asio.hpp")
            message(FATAL_ERROR "ALUMNI_ASIO_INCLUDE_DIR does not contain asio.hpp")
        endif()

        set(ASIO_INCLUDE_DIR "${ALUMNI_ASIO_INCLUDE_DIR}" CACHE PATH "Standalone Asio include directory" FORCE)
        set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(CROW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(CROW_INSTALL OFF CACHE BOOL "" FORCE)
        add_subdirectory("${ALUMNI_CROW_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/crow" EXCLUDE_FROM_ALL)
    else()
        find_package(Crow CONFIG REQUIRED)
    endif()

    add_executable(xishan_alumni_server
        src/main.cpp
        src/app/application.cpp
    )

    target_link_libraries(xishan_alumni_server PRIVATE alumni_core Crow::Crow)
    if(WIN32)
        target_link_libraries(xishan_alumni_server PRIVATE ws2_32 mswsock)
    endif()
endif()

if(MSVC)
    target_compile_options(alumni_core PRIVATE /W4 /permissive- /utf-8)
    if(ALUMNI_BUILD_SERVER)
        target_compile_options(xishan_alumni_server PRIVATE /W4 /permissive- /utf-8)
    endif()
else()
    target_compile_options(alumni_core PRIVATE -Wall -Wextra -Wpedantic)
    if(ALUMNI_BUILD_SERVER)
        target_compile_options(xishan_alumni_server PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(BUILD_TESTING)
    add_executable(endpoint_catalog_test tests/endpoint_catalog_test.cpp)
    target_link_libraries(endpoint_catalog_test PRIVATE alumni_core)
    add_test(NAME endpoint_catalog_test COMMAND endpoint_catalog_test)
endif()
