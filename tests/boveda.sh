#!/usr/bin/env bash
# Pruebas de las contraseñas sincronizadas que necesitan PostgreSQL: levanta uno
# desechable en Docker (en memoria, en un puerto libre) y lo borra al terminar.
#   tests/boveda.sh                pruebas del servicio (Go)
#   tests/boveda.sh <ejecutable>   arranca el servicio y lanza con él esa prueba
#                                  (MITIS_BOVEDA_PRUEBAS, MITIS_INVITACIONES)
set -euo pipefail
raiz=$(cd "$(dirname "$0")/.." && pwd)
temporal=$(mktemp -d)
contenedor=""
servicio=""
terminar() {
    [ -z "$servicio" ] || kill "$servicio" 2>/dev/null || true
    [ -z "$contenedor" ] || docker rm -f "$contenedor" >/dev/null 2>&1 || true
    rm -rf "$temporal"
}
trap terminar EXIT

clave=$(openssl rand -hex 16)
contenedor=$(docker run -d --rm --tmpfs /var/lib/postgresql/data -e POSTGRES_PASSWORD="$clave" \
    -p 127.0.0.1::5432 postgres:17-alpine -c fsync=off -c max_connections=300)
puerto=$(docker port "$contenedor" 5432/tcp | head -1 | sed 's/.*://')
# Por la red: mientras prepara la base solo atiende por el socket
for _ in $(seq 120); do
    docker exec "$contenedor" pg_isready -q -h 127.0.0.1 -U postgres && break
    sleep 0.25
done
bd="postgres://postgres:$clave@127.0.0.1:$puerto/postgres?sslmode=disable"

cd "$raiz/servidor"
if [ $# -eq 0 ]; then
    MITIS_BD_PRUEBAS="$bd" go test -count=1 ${MITIS_GO_OPCIONES:-} ./...
    exit
fi

go build -o "$temporal/boveda" .
export MITIS_BD="$bd" MITIS_SECRETO="$(openssl rand -base64 32)"
export MITIS_ESCUCHA="127.0.0.1:$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1])')"
"$temporal/boveda" & servicio=$!
for _ in $(seq 80); do
    "$temporal/boveda" salud 2>/dev/null && break
    sleep 0.1
done
MITIS_INVITACIONES=$("$temporal/boveda" invitar 10 | tr '\n' ' ') \
    MITIS_BOVEDA_PRUEBAS="http://$MITIS_ESCUCHA" "$@"
