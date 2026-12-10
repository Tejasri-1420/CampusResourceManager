# Dockerfile - builds the C++ server on Linux and packages it with the website.
#
# A "multi-stage" build:
#   stage 1 (build)   : a full compiler toolchain compiles crm_server
#   stage 2 (runtime) : a small image with only the program, the website and
#                       the SQL scripts - no compiler, no source code
#
#   docker build -t campus-resource-manager .
#   docker run -p 8080:8080 -v crm-data:/app/data --env-file .env campus-resource-manager
#
# The database lives in /app/data, which must be a VOLUME: containers are
# throw-away, volumes survive restarts and upgrades.

# ---------------------------------------------------------------- stage 1: build
FROM ubuntu:24.04 AS build
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
        g++ cmake ninja-build pkg-config libsodium-dev ca-certificates \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY CMakeLists.txt CMakePresets.json ./
COPY backend backend
COPY database database
RUN cmake -S . -B build -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DCRM_BUILD_TESTS=OFF -DCRM_BUILD_DEMOS=OFF \
 && cmake --build build --target crm_server

# -------------------------------------------------------------- stage 2: runtime
FROM ubuntu:24.04 AS runtime
RUN apt-get update \
 && apt-get install -y --no-install-recommends libsodium23 \
 && rm -rf /var/lib/apt/lists/* \
 && useradd --system --home-dir /app --shell /usr/sbin/nologin crm

WORKDIR /app
COPY --from=build /src/build/bin/crm_server /app/bin/crm_server
COPY frontend /app/frontend
COPY database/schema.sql database/seed.sql /app/database/
RUN mkdir -p /app/data && chown crm:crm /app/data

# Folders inside the image. Secrets (CRM_ADMIN_*) are NOT baked in: they are
# passed at run time with --env-file / docker compose.
ENV CRM_PORT=8080 \
    CRM_FRONTEND_DIR=/app/frontend \
    CRM_SCRIPTS_DIR=/app/database \
    CRM_DB_PATH=/app/data/campus.db \
    CRM_LOG_DIR=/app/data/logs

USER crm
VOLUME ["/app/data"]
EXPOSE 8080
ENTRYPOINT ["/app/bin/crm_server"]
