#!/usr/bin/env python3
"""Trae el último release de Mitis de GitHub a publico/ y lo publica.

Se ejecuta cada 15 minutos (cron). No hace nada si ya está al día. version.txt
cambia el último y solo con todos los paquetes descargados y comprobados: en
cuanto cambia, los Mitis instalados avisan de la versión nueva.
"""
import fcntl
import hashlib
import html
import json
import os
import pathlib
import re
import sys
import urllib.request

REPO = "JoseDavidN/mitis"
AQUI = pathlib.Path(__file__).resolve().parent
PUBLICO = AQUI / "publico"
DESCARGAS = PUBLICO / "download"
# Clave de version.txt (src/updater.cpp), terminación, nombre y explicación
PAQUETES = [
    ("windows", "Instalador.exe", "Windows", "Instalador para Windows 10 y 11"),
    (None, "macOS.dmg", "macOS", "Para Mac con chip de Apple o Intel"),
    ("linux", "x86_64.AppImage", "Linux", "AppImage para equipos de 64 bits"),
    ("macos", "macOS.zip", None, None),  # solo para actualizarse
]


def pedir(url):
    return urllib.request.urlopen(
        urllib.request.Request(url, headers={"User-Agent": "mitis-descargas"}), timeout=60)


def escribir(ruta, texto):
    nueva = ruta.with_name("." + ruta.name + ".nuevo")
    nueva.write_text(texto, encoding="utf-8")
    nueva.chmod(0o644)
    os.replace(nueva, ruta)


def suma(ruta):
    with open(ruta, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def descargar(archivo):
    """Deja el paquete en download/ si su SHA-256 es el que da GitHub."""
    destino = DESCARGAS / archivo["name"]
    esperada = archivo["sha"]
    if destino.exists() and suma(destino) == esperada:
        return
    parcial = DESCARGAS / ("." + archivo["name"] + ".parcial")
    try:
        leidos, resumen = 0, hashlib.sha256()
        with pedir(archivo["browser_download_url"]) as origen, open(parcial, "wb") as f:
            while bloque := origen.read(1 << 20):
                leidos += len(bloque)
                if leidos > archivo["size"]:
                    break
                resumen.update(bloque)
                f.write(bloque)
        if leidos != archivo["size"] or resumen.hexdigest() != esperada:
            raise SystemExit(f"{archivo['name']}: no coincide con lo publicado; no se usa")
        parcial.chmod(0o644)
        os.replace(parcial, destino)
    finally:
        parcial.unlink(missing_ok=True)


def pagina(version, archivos):
    filas = "".join(
        f'<a class="fila" href="/download/{html.escape(a["name"])}"><span><b>{nombre}</b>'
        f'<small>{detalle}</small></span><span class="peso">{a["size"] / 1e6:.0f} MB</span></a>'
        for (_, _, nombre, detalle), a in zip(PAQUETES, archivos) if nombre)
    return (AQUI / "pagina.html").read_text(encoding="utf-8") \
        .replace("{{version}}", html.escape(version)).replace("{{filas}}", filas)


def main():
    DESCARGAS.mkdir(parents=True, exist_ok=True)
    cerrojo = open(AQUI / ".cerrojo", "w")
    try:
        fcntl.flock(cerrojo, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        return  # la anterior sigue descargando

    with pedir(f"https://api.github.com/repos/{REPO}/releases/latest") as r:
        release = json.load(r)
    if not re.fullmatch(r"v\d+\.\d+\.\d+", release["tag_name"]):
        raise SystemExit(f"Etiqueta inesperada: {release['tag_name']!r}")
    version = release["tag_name"][1:]
    por_nombre = {a["name"]: a for a in release["assets"]}
    archivos = []
    for _, terminacion, _, _ in PAQUETES:
        a = por_nombre.get(f"Mitis-{version}-{terminacion}")
        resumen = re.fullmatch(r"sha256:([0-9a-f]{64})", (a or {}).get("digest") or "")
        if not resumen or a["state"] != "uploaded":
            raise SystemExit(f"Al release {version} le falta {terminacion}: se espera a que esté completo")
        a["sha"] = resumen[1]
        archivos.append(a)

    manifiesto = f"version={version}\n" + "".join(
        f"{clave}={a['name']}\n{clave}_sha256={a['sha']}\n"
        for (clave, *_), a in zip(PAQUETES, archivos) if clave)
    actual = DESCARGAS / "version.txt"
    anterior = actual.read_text(encoding="utf-8") if actual.exists() else ""
    completo = all((DESCARGAS / a["name"]).exists() for a in archivos)
    if anterior != manifiesto or not completo:
        for a in archivos:
            descargar(a)
        escribir(actual, manifiesto)
        print(f"Publicada la versión {version}")
        # Se conserva la anterior: alguien puede estar a media descarga
        previa = re.match(r"version=(\S+)", anterior)
        quedan = {version, previa[1] if previa else version}
        for viejo in DESCARGAS.glob("Mitis-*"):
            if viejo.name.split("-")[1] not in quedan:
                viejo.unlink()

    nueva = pagina(version, archivos)
    indice = PUBLICO / "index.html"
    if not indice.exists() or indice.read_text(encoding="utf-8") != nueva:
        escribir(indice, nueva)


if __name__ == "__main__":
    try:
        main()
    except OSError as error:  # sin red o GitHub no responde: se reintenta en la siguiente
        sys.exit(f"No se pudo sincronizar: {error}")
