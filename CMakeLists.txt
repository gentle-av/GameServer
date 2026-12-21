cmake_minimum_required(VERSION 3.12)
project(GameServer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_BUILD_TYPE Release)
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_INSTALL_PREFIX "$ENV{HOME}/.local" CACHE PATH "Install path" FORCE)
set(CMAKE_INSTALL_RPATH "$ENV{HOME}/.local/lib;$ENV{HOME}/.local/lib/html-server;$ENV{HOME}/.local/lib/gameserver")
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address -fno-omit-frame-pointer")
set(CMAKE_LINKER_FLAGS "${CMAKE_LINKER_FLAGS} -fsanitize=address")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(HtmlServer REQUIRED)
find_package(SQLite3 REQUIRED)
find_library(OPENSSL3_CRYPTO NAMES libcrypto.so.3 REQUIRED)

include_directories(include)

set(HTML_SERVER_LIBS
    HtmlServer::AppCore
    HtmlServer::WebServerCore
    HtmlServer::AuthCore
    HtmlServer::SessionCore
    HtmlServer::FileServerCore
    HtmlServer::JsonCore
    HtmlServer::Core
)

add_library(GameServerDb SHARED
    ./src/db/core/DatabaseConnection.cpp
    ./src/db/core/SqliteStatement.cpp
    ./src/db/auth/PasswordHasher.cpp
    ./src/db/auth/UserRepository.cpp
    ./src/db/stats/GameStatsRepository.cpp
    ./src/db/stats/ChessSessionRepository.cpp
    ./src/db/stats/ChessPvpRepository.cpp
    ./src/db/stats/ChessPuzzleRepository.cpp
    ./src/db/stats/ChessRatingRepository.cpp
)

target_include_directories(GameServerDb PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    $ENV{HOME}/.local/include
    $ENV{HOME}/.local/include/html-server
)

target_link_libraries(GameServerDb PUBLIC
    ${HTML_SERVER_LIBS}
    SQLite3::SQLite3
    ${OPENSSL3_CRYPTO}
)

add_library(GameServerChess SHARED
    ./src/chess/ChessLevelProvider.cpp
    ./src/chess/UciProcessRunner.cpp
    ./src/chess/UciOutputParser.cpp
    ./src/chess/ChessEngine.cpp
    ./src/chess/ChessPuzzleGenerator.cpp
)

target_include_directories(GameServerChess PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_library(GameServerControllers SHARED
    ./src/controllers/auth/PresenceController.cpp
    ./src/controllers/auth/AuthController.cpp
    ./src/controllers/stats/StatsController.cpp
    ./src/controllers/chess/ChessEngineController.cpp
    ./src/controllers/chess/ChessSessionController.cpp
    ./src/controllers/chess/ChessPvpController.cpp
    ./src/controllers/chess/ChessPuzzleController.cpp
)

target_include_directories(GameServerControllers PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    $ENV{HOME}/.local/include
    $ENV{HOME}/.local/include/html-server
)

target_link_libraries(GameServerControllers PUBLIC
    GameServerDb
    GameServerChess
    ${HTML_SERVER_LIBS}
)

add_executable(GameServer ./main.cpp)

target_link_libraries(GameServer PRIVATE
    GameServerControllers
    GameServerDb
    GameServerChess
    ${HTML_SERVER_LIBS}
)

install(TARGETS GameServerDb GameServerChess GameServerControllers LIBRARY DESTINATION lib/gameserver)
install(TARGETS GameServer RUNTIME DESTINATION bin/)
install(FILES systemd/gameserver.service DESTINATION "$ENV{HOME}/.config/systemd/user/")

