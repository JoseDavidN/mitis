#!/bin/bash
# Publica un dominio en el túnel de Cloudflare de este servidor:
#   sudo ./tunel.sh [dominio] [puerto]      (de serie, el de las descargas)
# Con un tercer argumento (otro archivo de configuración) solo prueba en él.
set -euo pipefail
D="${1:-mitis.startcode.com.co}" P="${2:-8088}" C="${3:-/etc/cloudflared/config.yml}"
[[ "$D" =~ ^[a-z0-9.-]+$ && "$P" =~ ^[0-9]+$ ]] || { echo "Dominio o puerto no válidos"; exit 1; }
if grep -qF "hostname: $D" "$C"; then echo "Ya estaba añadido"; exit 0; fi
N=$(mktemp --suffix=.yml)
trap 'rm -f "$N"' EXIT
sed "/- service: http_status:404/i\\  - hostname: $D\n    service: http://localhost:$P" "$C" > "$N"
grep -qF "hostname: $D" "$N"
cloudflared --config "$N" tunnel ingress validate
[ $# -gt 2 ] && { cat "$N" > "$C"; exit 0; }
cp -p "$C" "$C.anterior"
cat "$N" > "$C"
if ! systemctl restart cloudflared; then
  cat "$C.anterior" > "$C"; systemctl restart cloudflared
  echo "No arrancó: se dejó la configuración anterior"; exit 1
fi
echo "Listo: $D publicado"
