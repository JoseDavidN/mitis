# Servicio de contraseñas sincronizadas

Guarda en PostgreSQL las contraseñas que Mitis ya manda cifradas. No puede
leerlas. Qué protege y cómo: [docs/contrasenas.md](../docs/contrasenas.md).

## Poner en marcha

```bash
cd servidor
umask 077
printf 'CLAVE_BD=%s\nMITIS_SECRETO=%s\n' "$(openssl rand -hex 24)" "$(openssl rand -base64 32)" > .env
docker compose up -d --build
docker compose exec boveda /boveda invitar 3     # tres invitaciones (7 días, un uso)
```

El servicio escucha solo en `127.0.0.1:8087`. El proxy que ya atiende
`mitis.startcode.com.co` le pone el https (nginx, dentro de su `server`):

```nginx
location /boveda/ {
    proxy_pass http://127.0.0.1:8087/;
    proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
    client_max_body_size 7m;
}
```

- El `X-Forwarded-For` es necesario: los límites de intentos son por IP y solo
  se cree la última, la que añade el proxy. Si hay otro proxy delante (un CDN),
  la última sería la de ese: hay que pasar la del visitante.
- Si nginx va en Docker, `127.0.0.1` es el propio contenedor: conectarlo a la red
  `mitis-boveda_fuera` y usar `proxy_pass http://boveda:8087/;`.
- Nunca por http: la clave de acceso iría a la vista. Mitis se niega a usarlo.

## Con un PostgreSQL que ya existe

`compose.externa.yml` usa el PostgreSQL de otro proyecto de Docker del mismo
servidor. Como su administrador, una base y un usuario solo para esto:

```sql
CREATE ROLE boveda LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE CONNECTION LIMIT 15 PASSWORD '…';
CREATE DATABASE boveda OWNER boveda;
REVOKE ALL ON DATABASE boveda FROM PUBLIC;
```

En `.env`, además de `CLAVE_BD` (hexadecimal) y `MITIS_SECRETO`:

```bash
BD_HOST=inorbit-db-1            # contenedor del PostgreSQL
RED_BD=inorbit_default          # su red de Docker
COMPOSE_FILE=compose.externa.yml
```

Así está en Pandora (`~/mitis-boveda`). La copia de esa base hay que hacerla
aparte (`copia.sh`): la del otro proyecto solo guarda la suya. Con un túnel de Cloudflare no
hace falta nginx: un `hostname` hacia `http://localhost:8087`. En ese caso la
dirección no lleva `/boveda` (el túnel no quita la ruta): `https://boveda.startcode.com.co`.
Si la zona de Cloudflare usa el modo «Under Attack», hay que exceptuar ese dominio
(Configuration Rule con «Security Level: Medium»): Mitis no puede pasar su comprobación.

## Copias de seguridad

`copia.sh` guarda la base en `~/backups/mitis-boveda` (30 días) y comprueba que se
puede leer. En Pandora lo ejecuta cron cada día a las 7:30 UTC. Está en el mismo
disco que la base: conviene llevarse una copia a otro equipo.

Hacen falta las dos cosas, **guardadas en sitios distintos**:

1. La base: `docker compose exec bd pg_dump -U boveda boveda > copia.sql`.
2. `MITIS_SECRETO`, del `.env`. Sin él la base no sirve: nadie podría entrar (los
   equipos conservan lo suyo en local). No se puede cambiar por otro.

Al restaurar una copia antigua, los equipos avisan de que el servidor va atrasado
y no tocan lo suyo; se arregla con «Dejar de sincronizar» y entrando de nuevo.

## Variables

- `MITIS_BD`: `postgres://…`.
- `MITIS_SECRETO` (o `MITIS_SECRETO_ARCHIVO`): 32 bytes en base64.
- `MITIS_ESCUCHA`: `:8087` de serie.
- `MITIS_PROXY=1`: detrás de un proxy, la IP sale de `X-Forwarded-For`.

## Pruebas

`tests/boveda.sh` (necesita Docker y Go): PostgreSQL desechable, sin tocar nada más.
