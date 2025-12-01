# ========= Build stage =========
FROM ubuntu:24.04 AS build
ENV DEBIAN_FRONTEND=noninteractive
WORKDIR /app

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake git curl pkg-config ca-certificates \
    zip unzip tar \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /opt
RUN git clone https://github.com/microsoft/vcpkg.git && \
    /opt/vcpkg/bootstrap-vcpkg.sh

RUN /opt/vcpkg/vcpkg install \
    mongo-c-driver:x64-linux \
    mongo-cxx-driver:x64-linux \
    nlohmann-json:x64-linux \
    asio:x64-linux

WORKDIR /app
COPY . /app

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=/opt/vcpkg/scripts/buildsystems/vcpkg.cmake \
    -DVCPKG_TARGET_TRIPLET=x64-linux \
    -DBUILD_SHARED_LIBS=OFF \
 && cmake --build build -j

# ========= Runtime stage =========
FROM ubuntu:24.04
WORKDIR /app

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates docker.io \
 && rm -rf /var/lib/apt/lists/*

COPY --from=build /app/build/codecoach-eval-api /app/api

EXPOSE 8090
CMD ["/app/api"]
