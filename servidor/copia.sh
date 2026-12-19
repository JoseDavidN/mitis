#!/bin/bash
# Copia diaria de la base de la bóveda (cron). Las contraseñas van cifradas
# también en la copia. MITIS_SECRETO no está en ella: se guarda aparte.
set -euo pipefail
cd "$(dirname "$0")"
BD=$(sed -n 's/^BD_HOST=//p' .env)
DESTINO="${DESTINO:-$HOME/backups/mitis-boveda}"
umask 077
mkdir -p "$DESTINO"
archivo="$DESTINO/boveda_$(date +%Y%m%d_%H%M%S).dump"
trap 'rm -f "$archivo.parcial"' EXIT
docker exec "$BD" sh -c 'pg_dump -Fc -U "$POSTGRES_USER" boveda' > "$archivo.parcial"
# Que se pueda leer y tenga las tablas, antes de borrar ninguna antigua
docker exec -i "$BD" pg_restore -l < "$archivo.parcial" | grep -q 'TABLE DATA public cuentas'
mv "$archivo.parcial" "$archivo"
find "$DESTINO" -name 'boveda_*.dump' -mtime +30 -delete
echo "$(date '+%F %T') Copia completada: $archivo"
