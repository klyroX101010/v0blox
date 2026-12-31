cmake_minimum_required(VERSION 3.24)
project(v0blox VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

option(V0_BUILD_TESTS "Build the v0blox backend test suite" ON)

find_package(Threads REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(V0_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
set(V0_THIRD_PARTY ${V0_ROOT}/third_party)

# MinGW builds (native on Windows or cross-compiled from Linux) link the C/C++
# runtime statically so the .exe files run without extra DLLs.
if(MINGW)
  add_link_options(-static)
endif()

set(V0_WIN_COMPILE_DEFS WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
set(V0_WARNING_FLAGS $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Wshadow>)

# ---------------------------------------------------------------------------
# Vendored dependencies (pinned, see third_party/THIRD_PARTY.md)
# ---------------------------------------------------------------------------

# SQLite (embedded SQL engine, used for local/dev persistence)
add_library(v0_sqlite3 STATIC ${V0_THIRD_PARTY}/sqlite3/sqlite3.c)
target_include_directories(v0_sqlite3 PUBLIC ${V0_THIRD_PARTY}/sqlite3)
target_compile_definitions(v0_sqlite3 PRIVATE
  SQLITE_THREADSAFE=1
  SQLITE_DQS=0
  SQLITE_DEFAULT_FOREIGN_KEYS=1
  SQLITE_OMIT_LOAD_EXTENSION=1
)
target_compile_options(v0_sqlite3 PRIVATE -w)
target_link_libraries(v0_sqlite3 PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)

# Argon2 (password hashing, reference implementation)
add_library(v0_argon2 STATIC
  ${V0_THIRD_PARTY}/argon2/src/argon2.c
  ${V0_THIRD_PARTY}/argon2/src/core.c
  ${V0_THIRD_PARTY}/argon2/src/encoding.c
  ${V0_THIRD_PARTY}/argon2/src/ref.c
  ${V0_THIRD_PARTY}/argon2/src/thread.c
  ${V0_THIRD_PARTY}/argon2/src/blake2/blake2b.c
)
target_include_directories(v0_argon2 PUBLIC ${V0_THIRD_PARTY}/argon2/include PRIVATE ${V0_THIRD_PARTY}/argon2/src)
target_compile_options(v0_argon2 PRIVATE -w)
target_link_libraries(v0_argon2 PUBLIC Threads::Threads)

# ---------------------------------------------------------------------------
# Database migrations are SQL files embedded into the binary at build time.
# ---------------------------------------------------------------------------
set(V0_GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${V0_GENERATED_DIR})
file(GLOB V0_MIGRATION_FILES CONFIGURE_DEPENDS ${V0_ROOT}/db/migrations/*.sql)
set(V0_MIGRATIONS_CPP ${V0_GENERATED_DIR}/migrations_embedded.cpp)
add_custom_command(
  OUTPUT ${V0_MIGRATIONS_CPP}
  COMMAND ${Python3_EXECUTABLE} ${V0_ROOT}/scripts/embed_migrations.py
          ${V0_ROOT}/db/migrations ${V0_MIGRATIONS_CPP}
  DEPENDS ${V0_MIGRATION_FILES} ${V0_ROOT}/scripts/embed_migrations.py
  COMMENT "Embedding SQL migrations"
  VERBATIM
)

# ---------------------------------------------------------------------------
# Core library: all backend modules (everything except the process entry point)
# ---------------------------------------------------------------------------
set(V0_CORE_SOURCES
  backend/src/core/config.cpp
  backend/src/core/logger.cpp
  backend/src/core/util.cpp
  backend/src/core/validation.cpp
  backend/src/core/rate_limiter.cpp
  backend/src/core/thread_pool.cpp
  backend/src/db/database.cpp
  backend/src/db/migrations.cpp
  backend/src/auth/password.cpp
  backend/src/auth/session_repository.cpp
  backend/src/users/user_repository.cpp
  backend/src/users/user_service.cpp
  backend/src/auth/auth_service.cpp
  backend/src/audit/audit_log.cpp
  backend/src/http/http_request.cpp
  backend/src/http/http_response.cpp
  backend/src/http/router.cpp
  backend/src/http/http_server.cpp
  backend/src/app/static_files.cpp
  backend/src/app/app.cpp
)

add_library(v0blox_core STATIC ${V0_CORE_SOURCES} ${V0_MIGRATIONS_CPP})
target_include_directories(v0blox_core
  PUBLIC ${V0_ROOT}/backend/include ${V0_THIRD_PARTY} ${V0_THIRD_PARTY}/asio/include
  PRIVATE ${V0_GENERATED_DIR} ${V0_THIRD_PARTY}/argon2/src
)
target_compile_definitions(v0blox_core PUBLIC
  ASIO_STANDALONE
  ASIO_NO_DEPRECATED
  V0_VERSION="${PROJECT_VERSION}"
)
target_compile_options(v0blox_core PRIVATE ${V0_WARNING_FLAGS})
target_link_libraries(v0blox_core PUBLIC v0_sqlite3 v0_argon2 Threads::Threads)
if(WIN32)
  target_compile_definitions(v0blox_core PUBLIC ${V0_WIN_COMPILE_DEFS})
  target_link_libraries(v0blox_core PUBLIC ws2_32 mswsock bcrypt)
endif()

# ---------------------------------------------------------------------------
# Server executable
# ---------------------------------------------------------------------------
add_executable(v0blox_server backend/src/main.cpp)
target_link_libraries(v0blox_server PRIVATE v0blox_core)
target_compile_options(v0blox_server PRIVATE ${V0_WARNING_FLAGS})

# ---------------------------------------------------------------------------
# Client core: C++ API client shared by the Windows GUI and the tests
# ---------------------------------------------------------------------------
add_library(v0blox_client_core STATIC
  client/src/api_client.cpp
  client/src/http_transport.cpp
)
target_include_directories(v0blox_client_core PUBLIC
  ${V0_ROOT}/client/include
  ${V0_THIRD_PARTY}
  ${V0_THIRD_PARTY}/asio/include
)
target_compile_definitions(v0blox_client_core PUBLIC ASIO_STANDALONE ASIO_NO_DEPRECATED)
target_compile_options(v0blox_client_core PRIVATE ${V0_WARNING_FLAGS})
target_link_libraries(v0blox_client_core PUBLIC Threads::Threads)
if(WIN32)
  target_compile_definitions(v0blox_client_core PUBLIC ${V0_WIN_COMPILE_DEFS})
  target_link_libraries(v0blox_client_core PUBLIC ws2_32 mswsock)
endif()

# Native Windows desktop client (Win32 GUI). Built when targeting Windows:
# natively with MSVC/MinGW, or cross-compiled with cmake/toolchains/mingw-w64.cmake.
if(WIN32)
  add_executable(v0blox_client WIN32
    client/win32/main.cpp
    client/win32/app.rc
    client/win32/app.ico
  )
  target_include_directories(v0blox_client PRIVATE ${V0_ROOT}/client/win32)
  target_link_libraries(v0blox_client PRIVATE v0blox_client_core user32 gdi32 msimg32)
  target_compile_options(v0blox_client PRIVATE ${V0_WARNING_FLAGS})
  if(MINGW)
    target_link_options(v0blox_client PRIVATE -municode)
  endif()
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(V0_BUILD_TESTS)
  enable_testing()
  add_executable(v0blox_tests
    backend/tests/test_main.cpp
    backend/tests/test_core.cpp
    backend/tests/test_password.cpp
    backend/tests/test_database.cpp
    backend/tests/test_auth_service.cpp
    backend/tests/test_http_server.cpp
    client/tests/test_client.cpp
  )
  target_include_directories(v0blox_tests PRIVATE ${V0_ROOT}/backend/tests)
  target_link_libraries(v0blox_tests PRIVATE v0blox_core v0blox_client_core)
  target_compile_options(v0blox_tests PRIVATE ${V0_WARNING_FLAGS})
  add_test(NAME v0blox_tests COMMAND v0blox_tests)
endif()
