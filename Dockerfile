# syntax=docker/dockerfile:1
# Multi-stage build for the v0blox server (C++ backend + built web client).
#
# NOTE: this file has not been built in the development environment where it was
# written (no Docker daemon available). Treat it as provisional until CI verifies it.

# ---- Stage 1: build the web client ----
FROM node:22-bookworm-slim AS web
WORKDIR /src/web
COPY web/package.json web/package-lock.json ./
RUN npm ci --no-audit --no-fund
COPY web/ ./
RUN npm run build

# ---- Stage 2: build the C++ backend ----
FROM debian:bookworm AS backend
RUN apt-get update \
    && apt-get install -y --no-install-recommends g++ cmake ninja-build python3 \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt ./
COPY third_party/ third_party/
COPY db/ db/
COPY scripts/ scripts/
COPY backend/ backend/
RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DV0_BUILD_TESTS=OFF \
    && cmake --build build

# ---- Stage 3: runtime ----
FROM debian:bookworm-slim AS runtime
RUN apt-get update \
    && apt-get install -y --no-install-recommends libstdc++6 ca-certificates \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --system --no-create-home --shell /usr/sbin/nologin v0blox
WORKDIR /app
COPY --from=backend /src/build/v0blox_server /app/v0blox_server
COPY --from=web /src/web/dist /app/web
RUN mkdir -p /app/data && chown -R v0blox:v0blox /app
USER v0blox
ENV V0_HOST=0.0.0.0 \
    V0_PORT=8080 \
    V0_DB_PATH=/app/data/v0blox.db \
    V0_STATIC_DIR=/app/web
VOLUME ["/app/data"]
EXPOSE 8080
ENTRYPOINT ["/app/v0blox_server"]
