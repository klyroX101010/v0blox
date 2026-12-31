# Vendored third-party dependencies

All dependencies are pinned and stored in this directory so the backend builds
without network access and without system packages.

| Library | Version | License | Location | Used for |
|---------|---------|---------|----------|----------|
| Asio (standalone) | 1.30.2 | Boost Software License 1.0 | `asio/` | Async TCP networking |
| nlohmann/json | 3.11.3 | MIT | `nlohmann/json.hpp` | JSON API payloads |
| SQLite amalgamation | 3.46.1 | Public domain | `sqlite3/` | Embedded persistence |
| Argon2 (reference) | 20190702 | CC0 / Apache-2.0 | `argon2/` | Argon2id password hashing and BLAKE2b |
| doctest | 2.4.11 | MIT | `doctest/doctest.h` | C++ unit tests |

Sources:
- https://github.com/chriskohlhoff/asio/releases/tag/asio-1-30-2
- https://github.com/nlohmann/json/releases/tag/v3.11.3
- https://www.sqlite.org/2024/sqlite-amalgamation-3460100.zip
- https://github.com/P-H-C/phc-winner-argon2/releases/tag/20190702
- https://github.com/doctest/doctest/releases/tag/v2.4.11

The Argon2 files are kept in their original relative layout under `argon2/src`
(with the BLAKE2 sources in `argon2/src/blake2`).
