#!/bin/sh
# Pruebas en el PC de la app y del motor. Uso: sh tests/run.sh [carpeta con segmentos HLS reales]
set -e
cd "$(dirname "$0")/.."
b=$(mktemp -d); trap 'rm -rf "$b"' EXIT
g++ -std=c++17 -fsanitize=address,undefined -Isrc src/sugerencias.cpp tests/sugerencias.cpp -o "$b/s"
"$b/s"
g++ -std=c++17 -fsanitize=address,undefined -Isrc src/tema.cpp tests/tema.cpp -o "$b/t"
"$b/t"
g++ -std=c++17 -fsanitize=address,undefined -Isrc src/errores.cpp src/idioma.cpp tests/errores.cpp -o "$b/e"
"$b/e"
python3 tests/idioma.py
g++ -std=c++17 -Imotor/src/core tests/recupera.cpp -o "$b/r"
g++ -std=c++17 -fsanitize=address,undefined -Imotor/src/core tests/imagenes.cpp -o "$b/i"
"$b/i"
"$b/r"
g++ -std=c++17 -fsanitize=address,undefined -Imotor/src/core tests/lleno.cpp motor/src/core/util.cpp -o "$b/l"
"$b/l" "$b"
# QuickJS tarda unos segundos en compilar: se guarda en build/host.
q=motor/third_party/quickjs; qo=build/host/quickjs.o; mkdir -p build/host
[ "$qo" -nt $q/quickjs-amalgam.c ] || gcc -O1 -w -std=gnu11 -D_GNU_SOURCE -c $q/quickjs-amalgam.c -o "$qo"
J="-std=c++17 -Wall -Wextra -fsanitize=address,undefined -Isrc -Imotor/src/core -isystem motor/third_party/rapidjson -isystem $q"
for f in src/guion.cpp src/plugins.cpp src/idioma.cpp src/tema.cpp motor/src/core/json_util.cpp motor/src/core/util.cpp tests/plugins.cpp tests/guion.cpp src/importa.cpp tests/importa.cpp; do
    g++ $J -c $f -o "$b/$(echo $f | tr / _).o" &
done
wait
c="$b/src_guion.cpp.o $b/src_plugins.cpp.o $b/src_idioma.cpp.o $b/src_tema.cpp.o $b/motor_src_core_json_util.cpp.o $b/motor_src_core_util.cpp.o $qo"
g++ -fsanitize=address,undefined $c "$b/tests_plugins.cpp.o" -lm -lpthread -ldl -o "$b/p"
g++ -fsanitize=address,undefined $c "$b/tests_guion.cpp.o" -lm -lpthread -ldl -o "$b/g"
g++ -fsanitize=address,undefined $c "$b/src_importa.cpp.o" "$b/tests_importa.cpp.o" -lm -lpthread -ldl -o "$b/i"
"$b/i"
"$b/p" ejemplos/plugins
"$b/g" ejemplos/plugins
sh motor/tests/host/run.sh "$@"
