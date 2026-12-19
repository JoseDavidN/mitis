# Servidor de descargas de Mitis

Sirve `https://mitis.startcode.com.co`: una página para descargar Mitis y, en
`/download/`, los paquetes y el `version.txt` que Mitis consulta para avisar de
versiones nuevas y actualizarse. Está en Pandora (`~/mitis-descargas`).

**Publicar una versión no pide nada aquí:** al publicar un release en GitHub
(etiqueta `v*`, ver [docs/versiones.md](../docs/versiones.md)), `sincronizar.py`
lo trae en menos de 15 minutos. Comprueba el SHA-256 de cada paquete y cambia
`version.txt` el último. Si al release le falta un paquete, espera y sigue
ofreciendo la versión anterior. Guarda la versión actual y la anterior.

Para no esperar: `ssh pandora mitis-descargas/sincronizar.py`.
Lo que hizo: `~/mitis-descargas/sincronizar.log`.

## Poner en marcha

Copiar esta carpeta a `~/mitis-descargas` (Docker y Python 3.11 o posterior) y:

```bash
mkdir -p publico                          # con mitis-logo-dark.svg como publico/logo.svg
./sincronizar.py
docker compose up -d                      # escucha solo en 127.0.0.1:8088
sudo ./tunel.sh mitis.startcode.com.co 8088
```

El dominio es un CNAME al túnel (`<id del túnel>.cfargotunnel.com`, con proxy). En cron:

```
*/15 * * * * $HOME/mitis-descargas/sincronizar.py >> $HOME/mitis-descargas/sincronizar.log 2>&1
```

La zona no debe usar el modo «Under Attack» en este dominio: Mitis no puede
pasar esa comprobación y dejaría de actualizarse.
