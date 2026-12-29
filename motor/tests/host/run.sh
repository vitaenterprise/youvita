#!/bin/sh
# Pruebas del motor en el PC. Uso: sh tests/host/run.sh [carpeta con segmentos HLS reales]
set -e
cd "$(dirname "$0")/../.."
b=$(mktemp -d); trap 'rm -rf "$b"' EXIT
z=-lz; [ -e /usr/include/zlib.h ] || z=$(ls /usr/lib/"$(uname -m)"-linux-gnu/libz.so.1)
g++ -std=c++17 -g -Wall -Wextra -fsanitize=address,undefined -Isrc/core tests/host/test_hls.cpp src/core/hls.cpp \
    src/core/fmp4.cpp -o "$b/hls" &
g++ -std=c++17 -O1 -g -Wall -Wno-unused-function -Ithird_party/rapidjson -Isrc/core tests/host/test_main.cpp \
    tests/host/http_stub.cpp $(ls src/core/*.cpp | grep -v /http.cpp) "$z" -o "$b/motor"
wait
"$b/hls" "$@"
rm -rf tests/host/tmp_store
"$b/motor" tests/fixtures/
rm -rf tests/host/tmp_store
