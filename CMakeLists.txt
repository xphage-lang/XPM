cmake_minimum_required(VERSION 3.20)
project(xpm VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(XPM_BUILD_TESTS "Build XPM test suite" ON)
option(XPM_SANITIZE    "Enable ASan/UBSan"    OFF)

if(XPM_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

include_directories(${CMAKE_SOURCE_DIR}/include)

# ── Library (all modules except CLI main) ─────────────────────
add_library(xpm_lib STATIC
    src/manifest/manifest.cpp
    src/lockfile/lockfile.cpp
    src/resolver/resolver.cpp
    src/registry/registry.cpp
    src/cache/cache.cpp
    src/workspace/workspace.cpp
    src/auth/auth.cpp
    src/builder/builder.cpp
)
target_include_directories(xpm_lib PUBLIC ${CMAKE_SOURCE_DIR}/include)
if(UNIX)
    target_link_libraries(xpm_lib PUBLIC pthread)
endif()

# ── xpm binary ────────────────────────────────────────────────
add_executable(xpm
    src/cli/main.cpp
    src/fetcher/fetcher.cpp)
target_include_directories(xpm PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(xpm PRIVATE xpm_lib)
if(UNIX)
    target_link_libraries(xpm PRIVATE pthread)
endif()

# ── Tests ─────────────────────────────────────────────────────
if(XPM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ── Install ───────────────────────────────────────────────────
install(TARGETS xpm DESTINATION bin)
install(DIRECTORY include/ DESTINATION include)

message(STATUS "")
message(STATUS "╔══════════════════════════════════╗")
message(STATUS "║  XPM ${PROJECT_VERSION} — Build Config         ║")
message(STATUS "╠══════════════════════════════════╣")
message(STATUS "║  Tests     : ${XPM_BUILD_TESTS}")
message(STATUS "║  Sanitizers: ${XPM_SANITIZE}")
message(STATUS "╚══════════════════════════════════╝")
message(STATUS "")
