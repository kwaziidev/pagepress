cmake_minimum_required(VERSION 3.14)
project(pagepress C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

FetchContent_Declare(
    cmark
    GIT_REPOSITORY https://github.com/commonmark/cmark.git
    GIT_TAG 0.31.2
	EXCLUDE_FROM_ALL
)

# Force a static library build (avoid dynamic library dependencies)
set(BUILD_SHARED_LIBS OFF)
# Disable tests and command-line tools to speed up the build
set(CMARK_TESTS    OFF CACHE BOOL "" FORCE)
set(CMARK_PROGRAM  OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(cmark)

find_package(Threads REQUIRED)

add_executable(pagepress
    src/main.c
    src/file_util.c
    src/markdown.c
    src/preview_server.c
    src/preview_state.c
    src/watcher.c
    src/clipboard.c
    src/pdf.c
    src/http_server.c
)

set(ASSET_DIR ${CMAKE_CURRENT_SOURCE_DIR}/web)
set(GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(EMBEDDED_ASSETS_HEADER ${GENERATED_DIR}/embedded_assets.h)
add_custom_command(
    OUTPUT ${EMBEDDED_ASSETS_HEADER}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GENERATED_DIR}
    COMMAND ${CMAKE_COMMAND}
        -DASSET_DIR=${ASSET_DIR}
        -DOUTPUT=${EMBEDDED_ASSETS_HEADER}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_assets.cmake
    DEPENDS
        ${ASSET_DIR}/index.html
        ${ASSET_DIR}/app.css
        ${ASSET_DIR}/app.js
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_assets.cmake
    COMMENT "Embedding web assets"
)
add_custom_target(embed_assets DEPENDS ${EMBEDDED_ASSETS_HEADER})
add_dependencies(pagepress embed_assets)
target_include_directories(pagepress PRIVATE ${GENERATED_DIR})
# Link the cmark target directly (not cmark::cmark)
target_link_libraries(pagepress PRIVATE cmark Threads::Threads)
install(TARGETS pagepress DESTINATION bin)

# Install themes to $HOME/.pagepress/themes (expand $ENV{HOME} during install)
install(CODE "
    set(_theme_dest \"\$ENV{HOME}/.pagepress/themes\")
    file(MAKE_DIRECTORY \"\${_theme_dest}\")
    file(COPY \"${CMAKE_CURRENT_SOURCE_DIR}/themes/\" DESTINATION \"\${_theme_dest}\")
    message(STATUS \"Installed themes to \${_theme_dest}\")
")
