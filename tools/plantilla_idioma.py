#!/usr/bin/env python3
"""Escribe la plantilla de un plugin de idioma, con todos los textos de la app. Uso:

  tools/plantilla_idioma.py "Français" fr > plugin.json

Cada texto sale vacío: se rellena el que se quiera y lo que quede vacío se verá en inglés. Los %d deben conservarse.
"""
import json, os, re, sys

if len(sys.argv) != 3:
    sys.exit(__doc__)
C = r'"((?:[^"\\]|\\.)*)"'
s = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/idioma.cpp")).read()
textos = {a: "" for a in re.findall(r"^    \{%s, %s, %s\}," % (C, C, C), s, re.M) for a in a[:1]}
print(json.dumps({"api": 1, "nombre": sys.argv[1], "version": "1.0", "autor": "", "idioma": {"nombre": sys.argv[1], "youtube": sys.argv[2], "textos": textos}},
                 ensure_ascii=False, indent=2))
