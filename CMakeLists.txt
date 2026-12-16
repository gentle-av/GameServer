cmake_minimum_required(VERSION 3.12)
project(GameServer VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_BUILD_TYPE Release)
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_INSTALL_PREFIX "$ENV{HOME}/.local" CACHE PATH "Install path" FORCE)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address -fno-omit-frame-pointer")
set(CMAKE_LINKER_FLAGS "${CMAKE_LINKER_FLAGS} -fsanitize=address")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(HtmlServer REQUIRED)
find_package(PkgConfig REQUIRED)

pkg_check_modules(JSONCPP REQUIRED jsoncpp)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${JSONCPP_INCLUDE_DIRS}
    ${HtmlServer_INCLUDE_DIRS}
    include/
)

set(commonLibs
    ${JSONCPP_LIBRARIES}
    AppCore
    AuthCore
    FileServerCore
    JsonCore
    Core
    asound
    pthread
    dl
)

add_library(GameController SHARED ./src/controllers/GameController.cpp)
target_link_libraries(GameController ${commonLibs})

add_executable(GameServer ./main.cpp)
target_link_libraries(GameServer PRIVATE GameController ${commonLibs})

install(TARGETS GameServer RUNTIME DESTINATION bin/)
install(TARGETS GameController LIBRARY DESTINATION lib/game-server/)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
    DESTINATION include/game-server
    FILES_MATCHING PATTERN "*.h"
)
