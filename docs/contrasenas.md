# Contraseñas sincronizadas: diseño y seguridad

Las mismas contraseñas en todos los equipos de una cuenta, sin que el servidor
pueda leerlas. Es opcional: sin activarlo, el gestor es solo local.

- `src/vault.*`: cifrado, límites y unión de copias. Sin red ni archivos.
- `src/passwords.*`: el gestor y su archivo (`contrasenas.mitis`).
- `src/passwordsync.*`: cliente (singleton `PasswordSync`).
- `servidor/`: servicio en Go con PostgreSQL. Despliegue: `servidor/LEEME.md`.
- `tests/`: pruebas de seguridad.

## Claves

```
contraseña maestra ─Argon2id (64 MB, 3 pasadas)─► raíz ─┬─► clave de envolver ─► cifra la clave de la bóveda
                                                        └─► clave de acceso ───► va al servidor, para entrar
clave de la bóveda (32 bytes al azar) ─XChaCha20-Poly1305─► sitios, usuarios, contraseñas y notas
código de recuperación (160 bits) ─► otro par igual: envolver y acceso
```

- Las dos claves que salen de la raíz son independientes (BLAKE2b con clave): con
  la de acceso no se puede abrir nada.
- Todo lo cifrado lleva autenticado para qué es: uso, cuenta y, en el servidor,
  número de revisión. Una pieza no vale en el sitio de otra.
- El bloque que se sube va relleno a múltiplos de 16 KB.
- Cambiar la maestra cambia también la sal y la clave de la bóveda, cierra las demás
  sesiones y anula el código de recuperación.

## Archivo local, formato 2

JSON con `version`, `user`, `salt`, `blocks`, `passes`, `key` (clave de la bóveda
envuelta), `recovery` (opcional), `cloud` (se sincroniza) y `data` (cifrado: las
entradas, las marcas de borrado y, si se sincroniza, la sesión y la revisión). El
formato 1 (hasta la 0.28) se convierte al desbloquearlo; se relee lo escrito antes
de borrar la copia. **Un Mitis anterior a la 0.29 no abre el formato 2.**

## Qué ve quién

- **Base robada:** fechas, tamaños redondeados, número de equipos. El usuario es un
  HMAC y la clave envuelta va cifrada otra vez con el secreto del servicio, que no
  está en la base: ni siquiera se pueden probar contraseñas maestras.
- **Servidor entero (base y secreto) o quien lo administra:** además, el nombre de
  usuario y la IP cuando alguien entra, y puede probar maestras una a una (64 MB
  cada intento). Por eso se exigen 12 caracteres. No puede leer, cambiar sin que se
  note ni devolver una copia antigua a un equipo que ya vio otra más nueva.

## Protocolo (`/v1`, JSON, binarios en base64)

- Sin sesión: `POST parametros`, `registrar` (con invitación), `entrar`, `recuperar`.
- Con `Authorization: Bearer`: `GET`/`PUT boveda`, `PUT recuperacion`, `POST cambiar`,
  `POST borrar`, `PUT equipo`, `GET sesiones`, `DELETE sesiones/{id}`, `DELETE sesion`.
- `PUT boveda` dice de qué revisión parte; si no es la última, 409: el cliente baja,
  une (`Vault::merge`: por entrada, gana la más reciente) y repite.
- Cambiar la maestra, poner el código o borrar la cuenta piden además la clave de
  acceso: con una sesión robada no basta.
- Intentos: 10 fallos por IP y cuenta cada 15 min, 100 por cuenta cada hora, 60
  peticiones de cuenta por IP cada 15 min.

## Pruebas

```bash
cmake -S tests -B build-tests -G Ninja && cmake --build build-tests
ctest --test-dir build-tests -j4 --output-on-failure     # ~1 min
```

Con ASan y UBSan. `servicio` y `sync_servicio` usan Docker y Go, con un PostgreSQL
desechable. Al tocar algo de esto: pasar todas y, si se añade una protección, quitarla
un momento para ver que su prueba falla.

Fallos que encontraron y se corrigieron en la 0.29:

- Lo guardado en `https` se ofrecía también en la versión `http` del sitio.
- En alojamientos compartidos (`github.io`, `vercel.app`…) se ofrecía lo de un
  subdominio en los de otras personas.
- Al rellenar no se comprobaba que la página siguiera siendo la elegida.
- Se aceptaba cualquier parámetro de Argon2id que dijera el archivo.

## Límites conocidos

- Un programa malicioso en el equipo, con el gestor abierto, puede leerlo.
- Al bloquear se borran de la memoria las claves y las contraseñas guardadas; las
  copias que Qt o la interfaz hicieran de una contraseña mostrada, no siempre.
- La lista del gestor pide los iconos de los sitios a `icons.duckduckgo.com`
  (`Urls.favicon`, anterior a la sincronización): ese servicio ve qué sitios hay.
- Un equipo nuevo no tiene con qué saber si el servidor le da una copia antigua.
- Si dos equipos cambian la misma entrada sin verse, queda solo la más reciente.
