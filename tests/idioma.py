#!/usr/bin/env python3
"""Comprueba src/idioma.cpp: todo texto visible está traducido, y ninguna traducción sobra o está rota."""
import glob, os, re, sys

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src"))
CADENA = r'"((?:[^"\\]|\\.)*)"'
tabla = {a: (b, c) for a, b, c in re.findall(r"^    \{%s, %s, %s\}," % (CADENA, CADENA, CADENA), open("idioma.cpp").read(), re.M)}
fallos = []
usados = set()
# Listas fijas que se traducen al dibujarlas.
usados |= set(re.findall(CADENA, re.search(r"NOMBRE\[S_TOTAL\] = \{(.*?)\};", open("principal.cpp").read()).group(1)))
usados |= set(re.findall(CADENA, re.search(r"kTemas\[TEMAS\] = \{(.*?)\n\};", open("tema.cpp").read(), re.S).group(1)))
PROPIOS = {"Español", "English", "Português", "YouVita", "PS Vita", "START", "SELECT", "network error"}  # iguales en todos
for f in sorted(glob.glob("*.cpp") + glob.glob("*.h")):
    if f in ("idioma.cpp", "tema.cpp", "main.cpp", "sonidos.cpp", "guion.cpp", "guiones.cpp"):
        continue
    for n, linea in enumerate(open(f), 1):
        linea = re.sub(r"\s//.*", "", linea)
        usados |= set(re.findall(r"tr\(" + CADENA + r"\)", linea))
        if re.search(r"VT_LOG|^\s*//|^#include|NOMBRE\[S_TOTAL\]|\.find\(|tiene\(|http_fault|app0:|https://|contains\(", linea):
            continue
        for s in re.findall(CADENA, re.sub(r"tr\(" + CADENA + r"\)", "", linea)):
            # Parece un texto para leer: tiene espacios entre palabras, tildes o empieza por mayúscula.
            if len(s) > 1 and s not in PROPIOS and re.search(r"[a-zá-ú]{2} [a-zá-ú]|[áéíóúñ¿¡]|^[A-ZÁÉÍÓÚ][a-zá-ú]{2,}$", s) and not re.match(r"UC[\w-]{22}$", s):
                fallos.append(f"{f}:{n}: sin tr(): {s}")
for s in sorted(usados - set(tabla)):
    fallos.append(f"sin traducir: {s}")
for s in sorted(set(tabla) - usados):
    fallos.append(f"traducción que no se usa: {s}")
for s, otros in tabla.items():
    for o in otros:
        if not o or re.findall(r"%\w", o) != re.findall(r"%\w", s) or " " in s and s.endswith(".") != o.endswith("."):
            fallos.append(f"traducción rota: {s} -> {o}")
print("\n".join(fallos))
print(f"{len(tabla)} textos en 3 idiomas, {len(fallos)} fallos")
sys.exit(bool(fallos))
