cmake_minimum_required(VERSION 3.20)
project(GameServer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  set(CMAKE_INSTALL_PREFIX "$ENV{HOME}/.local" CACHE PATH "Install prefix" FORCE)
endif()

include_directories(
  include
  "$ENV{HOME}/.local/include"
  "$ENV{HOME}/.local/include/html-server"
)

list(APPEND CMAKE_PREFIX_PATH "$ENV{HOME}/.local")

find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(HtmlServer REQUIRED)

set(HTML_SERVER_LIBS
  HtmlServer::AppCore
  HtmlServer::WebServerCore
  HtmlServer::AuthCore
  HtmlServer::SessionCore
  HtmlServer::FileServerCore
  HtmlServer::JsonCore
  HtmlServer::Core
)

file(GLOB_RECURSE DB_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/db/*.cpp")
add_library(GameServerDb SHARED ${DB_SOURCES})
target_include_directories(GameServerDb
  PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(GameServerDb
  PUBLIC
    SQLite3::SQLite3
    OpenSSL::Crypto
    nlohmann_json::nlohmann_json
    ${HTML_SERVER_LIBS}
)

file(GLOB_RECURSE CHESS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/chess/*.cpp")
add_library(GameServerChess SHARED ${CHESS_SOURCES})
target_include_directories(GameServerChess
  PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(GameServerChess
  PUBLIC
    nlohmann_json::nlohmann_json
    Threads::Threads
)

file(GLOB_RECURSE GO_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/go/*.cpp")
add_library(GameServerGo SHARED ${GO_SOURCES})
target_include_directories(GameServerGo
  PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(GameServerGo
  PUBLIC
    nlohmann_json::nlohmann_json
    Threads::Threads
)

file(GLOB_RECURSE CONTROLLER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/controllers/*.cpp")
add_library(GameServerControllers SHARED ${CONTROLLER_SOURCES})
target_include_directories(GameServerControllers
  PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(GameServerControllers
  PUBLIC
    GameServerDb
    GameServerChess
    GameServerGo
    nlohmann_json::nlohmann_json
    ${HTML_SERVER_LIBS}
)

add_executable(GameServer "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")
target_compile_options(GameServer PRIVATE -fsanitize=address -fno-omit-frame-pointer)
target_link_options(GameServer PRIVATE -fsanitize=address)
target_link_libraries(GameServer
  PRIVATE
    GameServerControllers
    GameServerDb
    GameServerChess
    GameServerGo
    ${HTML_SERVER_LIBS}
    Threads::Threads
)

set_target_properties(GameServerDb GameServerChess GameServerGo GameServerControllers GameServer
  PROPERTIES
    INSTALL_RPATH "$ENV{HOME}/.local/lib:$ENV{HOME}/.local/lib/html-server"
    BUILD_WITH_INSTALL_RPATH ON
)

install(TARGETS GameServerDb GameServerChess GameServerGo GameServerControllers GameServer
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
  RUNTIME DESTINATION bin
)

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
  DESTINATION include/game-server
)

