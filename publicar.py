#!/usr/bin/env python3
"""Prepara una versión: copia los dos archivos con su nombre y escribe volantis.txt, que leen las apps.

Uso: publicar.py 1.2.0 app.vpk instalador.exe carpeta "Notas en español" "Notes in English"
Después se suben los tres archivos a la rama «versiones», que solo guarda la última.
"""
import hashlib
import pathlib
import re
import shutil
import sys

version, vpk, exe, folder, spanish, english = sys.argv[1:]
if not re.fullmatch(r"\d+\.\d+\.\d+", version):
    sys.exit("La versión debe ser como 1.2.0")
out = pathlib.Path(folder)
out.mkdir(parents=True, exist_ok=True)
lines = [f"version={version}"]
for kind, source, name in (("vita", vpk, f"Volantis-Vita-{version}.vpk"), ("pc", exe, f"Volantis-PC-{version}.exe")):
    shutil.copyfile(source, out / name)
    data = (out / name).read_bytes()
    lines += [f"{kind}.file={name}", f"{kind}.size={len(data)}", f"{kind}.sha256={hashlib.sha256(data).hexdigest()}"]
lines += [f"notes.es={' '.join(spanish.split())}", f"notes.en={' '.join(english.split())}"]
(out / "volantis.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
print("\n".join(lines))
