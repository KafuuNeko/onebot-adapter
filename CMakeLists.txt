cmake_minimum_required(VERSION 3.15)
project(OneBotAdapter VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

set(SOURCES
    src/onebot_adapter.cpp
    src/websocket_client.cpp
    src/http_client.cpp
)

set(HEADERS
    include/onebot_adapter/onebot_adapter.h
    include/onebot_adapter/websocket_client.h
    include/onebot_adapter/http_client.h
    include/onebot_adapter/types.h
)

add_library(onebot_adapter STATIC ${SOURCES} ${HEADERS})

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)

# nlohmann/json (header-only)
set(JSON_BuildTests OFF CACHE BOOL "Build the unit tests" FORCE)
set(JSON_Install OFF CACHE BOOL "Install CMake targets" FORCE)
add_subdirectory(third_party/json)

# brynet
set(brynet_BUILD_EXAMPLES OFF CACHE BOOL "Build brynet examples" FORCE)
set(brynet_BUILD_TESTS OFF CACHE BOOL "Build brynet tests" FORCE)
if(NOT TARGET brynet::brynet)
    add_library(brynet::brynet INTERFACE IMPORTED)
    set_target_properties(brynet::brynet PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/brynet/include"
    )
endif()

# cpp-httplib
set(HTTPLIB_COMPILE OFF CACHE BOOL "Compile httplib as a library" FORCE)
set(HTTPLIB_INSTALL OFF CACHE BOOL "Install httplib" FORCE)
set(HTTPLIB_TEST OFF CACHE BOOL "Build httplib tests" FORCE)
if(NOT TARGET httplib::httplib)
    add_library(httplib::httplib INTERFACE IMPORTED)
    set_target_properties(httplib::httplib PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/httplib"
    )
endif()

target_link_libraries(onebot_adapter
    PUBLIC
    nlohmann_json::nlohmann_json
    PRIVATE
    Threads::Threads
    OpenSSL::SSL
    OpenSSL::Crypto
    brynet::brynet
)

target_include_directories(onebot_adapter
    PRIVATE SYSTEM
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/brynet/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/httplib
)

target_include_directories(onebot_adapter
    PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Install
install(TARGETS onebot_adapter
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(DIRECTORY include/onebot_adapter
    DESTINATION include
    FILES_MATCHING PATTERN "*.h"
)

# Example
add_executable(onebot_example examples/example.cpp)
target_link_libraries(onebot_example PRIVATE onebot_adapter)

