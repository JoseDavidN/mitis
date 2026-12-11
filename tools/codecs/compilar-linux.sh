#!/usr/bin/env bash
# Compila Qt WebEngine con códecs propietarios (H.264, AAC) para Linux contra
# un Qt ya instalado, y lo deja en una carpeta y en un .tar.xz listo para
# extraer encima de ese Qt (lo que hace el workflow). Guía: docs/codecs.md.
#
# Solo compila el módulo qtwebengine: el resto de Qt es el oficial. Tarda
# horas (más de las 6 h que da un runner de GitHub), por eso va en un equipo propio.
#
# IMPORTANTE: el AppImage se compila en Ubuntu 24.04 (glibc 2.39) y debe seguir
# funcionando en distribuciones con esa glibc o más nueva. Un Qt WebEngine
# compilado en una distribución más nueva (Arch…) pide una glibc que el runner no
# tiene y el workflow no compilaría. Por eso este script se ejecuta en Ubuntu
# 24.04: en esa distribución, en una máquina virtual o en un contenedor
# (docs/codecs.md, «Linux»).
#
#   tools/codecs/compilar-linux.sh --qt-version 6.11.2 --qt-dir ~/Qt/6.11.2/gcc_64
#
# Requisitos (docs/codecs.md): GCC con C++20, CMake ≥ 3.19, Ninja, Python ≥ 3.8
# con html5lib, Node.js ≥ 20, gperf, bison, flex y las bibliotecas de desarrollo
# de Chromium (lista en docs/codecs.md).
set -euo pipefail

# Exactamente la misma versión que el Qt de --qt-dir: Qt WebEngine usa API
# privada de Qt y no carga con otra versión
QT_VERSION_OBJ="6.11.2"
QT_DIR=""
TRABAJO="$HOME/qwe"
SALIDA=""
TRABAJOS=0
PDF="OFF"
EMPAQUETAR=1
# glibc del runner del workflow (ubuntu-24.04)
GLIBC_MAXIMA="2.39"
PERMITIR_GLIBC=0

uso() {
    cat <<EOF
Uso: $0 [opciones]
  --qt-version V      versión de Qt (por defecto $QT_VERSION_OBJ)
  --qt-dir RUTA       Qt base de Linux (por defecto ~/Qt/<versión>/gcc_64)
  --trabajo RUTA      carpeta de fuentes y compilación (por defecto $TRABAJO)
  --salida RUTA       donde se instala el módulo (por defecto <trabajo>/salida)
  --trabajos N        trabajos en paralelo (por defecto: según núcleos y RAM)
  --con-pdf           compilar también QtPdf (Mitis no lo usa)
  --sin-empaquetar    no crear el .tar.xz
  --permitir-glibc    no comprobar que la glibc sea la del runner (el resultado
                      puede no servir al workflow)
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --qt-version) QT_VERSION_OBJ="$2"; shift 2 ;;
        --qt-dir) QT_DIR="$2"; shift 2 ;;
        --trabajo) TRABAJO="$2"; shift 2 ;;
        --salida) SALIDA="$2"; shift 2 ;;
        --trabajos) TRABAJOS="$2"; shift 2 ;;
        --con-pdf) PDF="ON"; shift ;;
        --sin-empaquetar) EMPAQUETAR=0; shift ;;
        --permitir-glibc) PERMITIR_GLIBC=1; shift ;;
        -h|--help) uso; exit 0 ;;
        *) echo "Opción desconocida: $1" >&2; uso; exit 1 ;;
    esac
done
[[ -n "$QT_DIR" ]] || QT_DIR="$HOME/Qt/$QT_VERSION_OBJ/gcc_64"
[[ -n "$SALIDA" ]] || SALIDA="$TRABAJO/salida"

falla() { echo "Error: $*" >&2; exit 1; }
requiere() { command -v "$1" >/dev/null 2>&1 || falla "falta $1. $2"; }

# --- Comprobaciones antes de empezar (mejor fallar ahora que a las 3 horas) ---

[[ "$(uname -s)" == "Linux" ]] || falla "este script es para Linux"
[[ "$(uname -m)" == "x86_64" ]] || falla "el AppImage de Mitis es x86_64"

glibc=$(ldd --version | head -1 | grep -oE '[0-9]+\.[0-9]+$' || true)
if [[ -n "$glibc" && "$PERMITIR_GLIBC" == 0 ]]; then
    # sort -V: la más alta de las dos; si es la de aquí y no es la máxima, es más nueva
    if [[ "$(printf '%s\n%s\n' "$GLIBC_MAXIMA" "$glibc" | sort -V | tail -1)" != "$GLIBC_MAXIMA" ]]; then
        falla "glibc $glibc es más nueva que la del runner del workflow ($GLIBC_MAXIMA): el resultado no se podría usar allí. Compila en Ubuntu 24.04 (docs/codecs.md, «Linux») o usa --permitir-glibc"
    fi
fi

requiere g++ "sudo apt install build-essential"
requiere cmake "sudo apt install cmake"
requiere ninja "sudo apt install ninja-build"
requiere python3 "sudo apt install python3"
requiere node "Node.js ≥ 20 (sudo apt install nodejs, o nodesource)"
requiere gperf "sudo apt install gperf"
requiere bison "sudo apt install bison"
requiere flex "sudo apt install flex"
requiere curl "sudo apt install curl"
python3 -c "import html5lib" 2>/dev/null || falla "falta html5lib de Python: sudo apt install python3-html5lib"

node_mayor=$(node -p "process.versions.node.split('.')[0]")
(( node_mayor >= 20 )) || falla "hace falta Node.js ≥ 20 (hay $node_mayor)"

QT_CMAKE="$QT_DIR/bin/qt-cmake"
[[ -x "$QT_CMAKE" ]] || falla "no hay Qt en $QT_DIR (falta bin/qt-cmake)"
qt_instalado=$("$QT_DIR/bin/qmake" -query QT_VERSION)
[[ "$qt_instalado" == "$QT_VERSION_OBJ" ]] || falla "el Qt de $QT_DIR es $qt_instalado, no $QT_VERSION_OBJ: deben coincidir"
if [[ -f "$QT_DIR/lib/libQt6WebEngineCore.so.$QT_VERSION_OBJ" ]]; then
    echo "Aviso: $QT_DIR ya tiene Qt WebEngine: mejor un Qt base sin él (docs/codecs.md, «Qt base»)" >&2
fi

if (( TRABAJOS <= 0 )); then
    nucleos=$(nproc)
    ram_gb=$(( $(awk '/MemTotal/ { print $2 }' /proc/meminfo) / 1024 / 1024 ))
    # Cada trabajo de Chromium (compilación «jumbo») puede pasar de 2 GB
    TRABAJOS=$(( ram_gb / 3 ))
    (( TRABAJOS > nucleos )) && TRABAJOS=$nucleos
    (( TRABAJOS < 1 )) && TRABAJOS=1
fi

echo "Qt $QT_VERSION_OBJ en $QT_DIR · glibc ${glibc:-?} · $TRABAJOS trabajos en paralelo · trabajo en $TRABAJO"

# --- Fuentes ---

mkdir -p "$TRABAJO"
serie=$(echo "$QT_VERSION_OBJ" | cut -d. -f1-2)
nombre="qtwebengine-everywhere-src-$QT_VERSION_OBJ"
base="https://download.qt.io/official_releases/qt/$serie/$QT_VERSION_OBJ/submodules"
paquete="$TRABAJO/$nombre.tar.xz"
fuentes="$TRABAJO/$nombre"

if [[ ! -d "$fuentes" ]]; then
    if [[ ! -f "$paquete" ]]; then
        echo "Descargando $nombre.tar.xz (cientos de MB)…"
        curl -L --fail -o "$paquete.parcial" "$base/$nombre.tar.xz"
        mv "$paquete.parcial" "$paquete"
    fi
    # Integridad de la descarga con la suma que publica Qt
    esperada=$(curl -sL --fail "$base/md5sums.txt" | awk -v f="$nombre.tar.xz" '$2 == f { print $1 }')
    real=$(md5sum "$paquete" | cut -d' ' -f1)
    [[ -n "$esperada" && "$esperada" == "$real" ]] || falla "la suma MD5 de $paquete no coincide ($real ≠ $esperada): bórralo y repite"
    echo "Extrayendo…"
    tar -xJf "$paquete" -C "$TRABAJO"
fi

# --- Configurar ---

build="$TRABAJO/build"
mkdir -p "$build"
# Qt WebEngine lee NINJAFLAGS al configurar y se lo pasa al ninja de Chromium
export NINJAFLAGS="-j$TRABAJOS"

"$QT_CMAKE" -S "$fuentes" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DFEATURE_webengine_proprietary_codecs=ON \
    -DFEATURE_qtpdf_build="$PDF"

# Si la opción no llegó a aplicarse, horas de compilación no servirían de nada
grep -Eq '^QT_FEATURE_webengine_proprietary_codecs:INTERNAL=(ON|1)$' "$build/CMakeCache.txt" \
    || falla "la configuración no activó webengine_proprietary_codecs (mira $build/CMakeCache.txt)"

# --- Compilar e instalar ---

inicio=$SECONDS
cmake --build "$build" --parallel "$TRABAJOS" \
    || falla "la compilación falló (si es por memoria, repite con --trabajos menor: continúa donde se quedó)"
printf 'Compilado en %d h %02d min\n' $(( (SECONDS - inicio) / 3600 )) $(( (SECONDS - inicio) % 3600 / 60 ))

# Instala solo el módulo en $SALIDA, con la estructura de Qt (lib, libexec con
# QtWebEngineProcess, resources, translations, qml…), para extraerlo encima de un Qt igual
rm -rf "$SALIDA"
cmake --install "$build" --prefix "$SALIDA"

# Marca que el workflow comprueba antes de usar el archivo
cat > "$SALIDA/mitis-codecs.txt" <<EOF
qt=$QT_VERSION_OBJ
plataforma=linux-x86_64
glibc=${glibc:-desconocida}
codecs=propietarios
fecha=$(date +%Y-%m-%d)
EOF

if (( ! EMPAQUETAR )); then
    echo "Listo: $SALIDA"
    exit 0
fi

# --- Empaquetar ---

# tar conserva los enlaces simbólicos de las bibliotecas (libQt6….so → .so.6 → .so.6.11.2)
archivo="$TRABAJO/qtwebengine-codecs-$QT_VERSION_OBJ-linux-x86_64.tar.xz"
rm -f "$archivo"
tar -C "$SALIDA" -cJf "$archivo" .
echo "Listo: $archivo ($(du -m "$archivo" | cut -f1) MB). Publicarlo: docs/codecs.md, «Publicar»."
