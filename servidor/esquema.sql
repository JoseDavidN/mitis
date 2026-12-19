-- Se aplica en cada arranque: todo debe poder repetirse.
-- Ninguna columna permite leer una contraseña, un sitio ni un usuario.
CREATE TABLE IF NOT EXISTS cuentas (
    id                  uuid PRIMARY KEY,
    usuario             bytea NOT NULL UNIQUE,   -- HMAC del nombre con el secreto del servicio
    sal                 bytea NOT NULL,
    bloques             integer NOT NULL,
    pasadas             integer NOT NULL,
    acceso              bytea NOT NULL,          -- HMAC de la clave de acceso
    clave               bytea NOT NULL,          -- clave de la bóveda: cifrada en Mitis y otra vez aquí
    recuperacion_acceso bytea,
    recuperacion_clave  bytea,
    bloque              bytea NOT NULL,          -- las contraseñas, cifradas en Mitis
    revision            bigint NOT NULL,
    creada              timestamptz NOT NULL DEFAULT now(),
    cambiada            timestamptz NOT NULL DEFAULT now()
);
CREATE TABLE IF NOT EXISTS sesiones (
    id     uuid PRIMARY KEY,
    cuenta uuid NOT NULL REFERENCES cuentas(id) ON DELETE CASCADE,
    ficha  bytea NOT NULL UNIQUE,                -- SHA-256 de la ficha (256 bits al azar)
    nombre bytea NOT NULL DEFAULT '',            -- nombre del equipo, cifrado en Mitis
    usada  timestamptz NOT NULL DEFAULT now(),
    caduca timestamptz NOT NULL
);
CREATE INDEX IF NOT EXISTS sesiones_cuenta ON sesiones (cuenta);
CREATE TABLE IF NOT EXISTS invitaciones (
    codigo bytea PRIMARY KEY,                    -- SHA-256 del código
    caduca timestamptz NOT NULL
);
