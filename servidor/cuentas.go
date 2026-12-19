package main

import (
	"crypto/hmac"
	"errors"
	"net/http"
	"strings"
	"time"

	"github.com/jackc/pgx/v5"
	"github.com/jackc/pgx/v5/pgconn"
)

// Los []byte viajan en base64 (encoding/json)
type maestra struct {
	Sal     []byte `json:"sal"`
	Bloques int    `json:"bloques"`
	Pasadas int    `json:"pasadas"`
	Acceso  []byte `json:"acceso"`
	Clave   []byte `json:"clave"`
}

func (m *maestra) valida() bool {
	return len(m.Sal) == 16 && m.Bloques >= minBloques && m.Bloques <= maxBloques &&
		m.Pasadas >= minPasadas && m.Pasadas <= maxPasadas && len(m.Acceso) == 32 && claveValida(m.Clave)
}

// nonce (24) + código (16) + clave de la bóveda (32)
func claveValida(clave []byte) bool   { return len(clave) == 72 }
func bloqueValido(bloque []byte) bool { return len(bloque) > 40 && len(bloque) <= maxBloque }

func usuarioValido(usuario string) (string, bool) {
	usuario = strings.ToLower(strings.TrimSpace(usuario))
	return usuario, usuario != "" && len(usuario) <= 200 && !strings.ContainsRune(usuario, 0)
}

func (s *servicio) macAcceso(cuenta string, acceso []byte) []byte {
	return s.mac("acceso", []byte(cuenta), acceso)
}

func (s *servicio) macRecuperacion(cuenta string, acceso []byte) []byte {
	return s.mac("recuperacion", []byte(cuenta), acceso)
}

// intento limita los fallos con una cuenta (exista o no). Devuelve cómo
// deshacerlo si salió bien
func (s *servicio) intento(p *peticion, cuenta string) (func(), error) {
	par, total := "par "+p.ip+" "+cuenta, "fallos "+cuenta
	if !s.limites.gastar(par, intentosPar, cadaPar) {
		return nil, fallo(http.StatusTooManyRequests)
	}
	if !s.limites.gastar(total, intentosCuenta, cadaCuenta) {
		return nil, fallo(http.StatusTooManyRequests)
	}
	return func() { s.limites.devolver(par); s.limites.devolver(total) }, nil
}

// parametros: con qué sal calcular la clave. De un usuario que no existe se da
// una inventada, siempre la misma: no se puede saber quién tiene cuenta
func (s *servicio) parametros(p *peticion) (any, error) {
	var e struct {
		Usuario string `json:"usuario"`
	}
	if err := leer(p, maxCuerpoCorto, &e); err != nil {
		return nil, err
	}
	usuario, ok := usuarioValido(e.Usuario)
	if !ok {
		return nil, fallo(http.StatusBadRequest)
	}
	sal, bloques, pasadas := s.mac("sal", []byte(usuario))[:16], bloquesNormal, pasadasNormal
	err := s.bd.QueryRow(p.Context(), `SELECT sal, bloques, pasadas FROM cuentas WHERE usuario = $1`,
		s.mac("usuario", []byte(usuario))).Scan(&sal, &bloques, &pasadas)
	if err != nil && !errors.Is(err, pgx.ErrNoRows) {
		return nil, err
	}
	return map[string]any{"sal": sal, "bloques": bloques, "pasadas": pasadas}, nil
}

func (s *servicio) registrar(p *peticion) (any, error) {
	var e struct {
		maestra
		Usuario    string `json:"usuario"`
		Invitacion string `json:"invitacion"`
		Bloque     []byte `json:"bloque"`
	}
	if err := leer(p, maxCuerpo, &e); err != nil {
		return nil, err
	}
	usuario, ok := usuarioValido(e.Usuario)
	if !ok || !e.valida() || !bloqueValido(e.Bloque) {
		return nil, fallo(http.StatusBadRequest)
	}
	tx, err := s.bd.Begin(p.Context())
	if err != nil {
		return nil, err
	}
	defer tx.Rollback(p.Context())
	// Antes que el usuario: sin invitación no se averigua si ya existe. El
	// borrado bloquea la fila: dos registros a la vez no la usan dos veces
	gastada, err := tx.Exec(p.Context(), `DELETE FROM invitaciones WHERE codigo = $1 AND caduca > now()`, huella(e.Invitacion))
	if err != nil {
		return nil, err
	}
	if gastada.RowsAffected() != 1 {
		return nil, fallo(http.StatusForbidden)
	}
	cuenta := nuevoID()
	_, err = tx.Exec(p.Context(), `INSERT INTO cuentas (id, usuario, sal, bloques, pasadas, acceso, clave, bloque, revision)
		VALUES ($1, $2, $3, $4, $5, $6, $7, $8, 1)`, cuenta, s.mac("usuario", []byte(usuario)), e.Sal, e.Bloques, e.Pasadas,
		s.macAcceso(cuenta, e.Acceso), s.sellar(cuenta, "clave", e.Clave), e.Bloque)
	var pg *pgconn.PgError
	if errors.As(err, &pg) && pg.Code == "23505" {
		return nil, fallo(http.StatusConflict)
	}
	if err != nil {
		return nil, err
	}
	ficha, err := abrirSesion(p.Context(), tx, cuenta)
	if err != nil {
		return nil, err
	}
	return map[string]any{"ficha": ficha}, tx.Commit(p.Context())
}

type entrada struct {
	Usuario string `json:"usuario"`
	Acceso  []byte `json:"acceso"`
}

func (s *servicio) entrar(p *peticion) (any, error)    { return s.acceder(p, false) }
func (s *servicio) recuperar(p *peticion) (any, error) { return s.acceder(p, true) }

func (s *servicio) acceder(p *peticion, recuperando bool) (any, error) {
	var e entrada
	if err := leer(p, maxCuerpoCorto, &e); err != nil {
		return nil, err
	}
	usuario, ok := usuarioValido(e.Usuario)
	if !ok || len(e.Acceso) != 32 {
		return nil, fallo(http.StatusBadRequest)
	}
	quien := s.mac("usuario", []byte(usuario))
	bien, err := s.intento(p, string(quien))
	if err != nil {
		return nil, err
	}
	var cuenta string
	var acceso, clave, recAcceso, recClave []byte
	err = s.bd.QueryRow(p.Context(), `SELECT id::text, acceso, clave, recuperacion_acceso, recuperacion_clave
		FROM cuentas WHERE usuario = $1`, quien).Scan(&cuenta, &acceso, &clave, &recAcceso, &recClave)
	if err != nil && !errors.Is(err, pgx.ErrNoRows) {
		return nil, err
	}
	// El mismo trabajo exista o no la cuenta
	esperado, recibido := acceso, s.macAcceso(cuenta, e.Acceso)
	if recuperando {
		esperado, recibido = recAcceso, s.macRecuperacion(cuenta, e.Acceso)
	}
	if !hmac.Equal(esperado, recibido) {
		return nil, fallo(http.StatusUnauthorized)
	}
	bien()
	respuesta := map[string]any{}
	if len(recClave) > 0 {
		if respuesta["recuperacion"], err = s.abrir(cuenta, "recuperacion", recClave); err != nil {
			return nil, err
		}
	}
	if !recuperando {
		if respuesta["clave"], err = s.abrir(cuenta, "clave", clave); err != nil {
			return nil, err
		}
	}
	tx, err := s.bd.Begin(p.Context())
	if err != nil {
		return nil, err
	}
	defer tx.Rollback(p.Context())
	// Si la cuenta cambió de claves desde la consulta, lo leído ya no casa
	var bloque []byte
	var revision int64
	err = tx.QueryRow(p.Context(), `SELECT bloque, revision FROM cuentas WHERE id = $1 AND acceso = $2 FOR SHARE`,
		cuenta, acceso).Scan(&bloque, &revision)
	if errors.Is(err, pgx.ErrNoRows) {
		return nil, fallo(http.StatusUnauthorized)
	}
	if err != nil {
		return nil, err
	}
	ficha, err := abrirSesion(p.Context(), tx, cuenta)
	if err != nil {
		return nil, err
	}
	respuesta["ficha"], respuesta["bloque"], respuesta["revision"] = ficha, bloque, revision
	return respuesta, tx.Commit(p.Context())
}

func (s *servicio) bajar(p *peticion) (any, error) {
	var bloque []byte
	var revision int64
	err := s.bd.QueryRow(p.Context(), `SELECT bloque, revision FROM cuentas WHERE id = $1`, p.cuenta).Scan(&bloque, &revision)
	return map[string]any{"bloque": bloque, "revision": revision}, err
}

func (s *servicio) subir(p *peticion) (any, error) {
	var e struct {
		Revision int64  `json:"revision"`
		Bloque   []byte `json:"bloque"`
	}
	if err := leer(p, maxCuerpo, &e); err != nil {
		return nil, err
	}
	if !bloqueValido(e.Bloque) {
		return nil, fallo(http.StatusBadRequest)
	}
	// La sesión se vuelve a mirar aquí: si la cuenta cambió de claves mientras
	// llegaba el bloque, va cifrado con la anterior y no debe entrar
	hecho, err := s.bd.Exec(p.Context(), `UPDATE cuentas SET bloque = $3, revision = revision + 1, cambiada = now()
		WHERE id = $1 AND revision = $2 AND EXISTS (SELECT 1 FROM sesiones WHERE id = $4)`,
		p.cuenta, e.Revision, e.Bloque, p.sesion)
	if err == nil && hecho.RowsAffected() != 1 {
		err = fallo(http.StatusConflict)
	}
	return nil, err
}

// probar: lo delicado pide otra vez la maestra (o el código), no solo la sesión
func (s *servicio) probar(p *peticion, tx pgx.Tx, prueba []byte, conCodigo bool) (revision int64, err error) {
	if len(prueba) != 32 {
		return 0, fallo(http.StatusBadRequest)
	}
	bien, err := s.intento(p, p.cuenta)
	if err != nil {
		return 0, err
	}
	var acceso, recuperacion []byte
	err = tx.QueryRow(p.Context(), `SELECT acceso, recuperacion_acceso, revision FROM cuentas WHERE id = $1 FOR UPDATE`,
		p.cuenta).Scan(&acceso, &recuperacion, &revision)
	if errors.Is(err, pgx.ErrNoRows) {
		return 0, fallo(http.StatusUnauthorized)
	}
	if err != nil {
		return 0, err
	}
	if !hmac.Equal(acceso, s.macAcceso(p.cuenta, prueba)) &&
		!(conCodigo && hmac.Equal(recuperacion, s.macRecuperacion(p.cuenta, prueba))) {
		return 0, fallo(http.StatusUnauthorized)
	}
	bien()
	return revision, nil
}

func (s *servicio) ponerRecuperacion(p *peticion) (any, error) {
	var e struct {
		Prueba []byte `json:"prueba"`
		Acceso []byte `json:"acceso"`
		Clave  []byte `json:"clave"`
	}
	if err := leer(p, maxCuerpoCorto, &e); err != nil {
		return nil, err
	}
	if len(e.Acceso) != 32 || !claveValida(e.Clave) {
		return nil, fallo(http.StatusBadRequest)
	}
	tx, err := s.bd.Begin(p.Context())
	if err != nil {
		return nil, err
	}
	defer tx.Rollback(p.Context())
	if _, err = s.probar(p, tx, e.Prueba, false); err != nil {
		return nil, err
	}
	if _, err = tx.Exec(p.Context(), `UPDATE cuentas SET recuperacion_acceso = $2, recuperacion_clave = $3 WHERE id = $1`,
		p.cuenta, s.macRecuperacion(p.cuenta, e.Acceso), s.sellar(p.cuenta, "recuperacion", e.Clave)); err != nil {
		return nil, err
	}
	return nil, tx.Commit(p.Context())
}

// cambiar pone maestra, clave y bloque nuevos de una vez, anula el código de
// recuperación y cierra todas las sesiones
func (s *servicio) cambiar(p *peticion) (any, error) {
	var e struct {
		maestra
		Prueba   []byte `json:"prueba"`
		Revision int64  `json:"revision"`
		Bloque   []byte `json:"bloque"`
	}
	if err := leer(p, maxCuerpo, &e); err != nil {
		return nil, err
	}
	if !e.valida() || !bloqueValido(e.Bloque) {
		return nil, fallo(http.StatusBadRequest)
	}
	tx, err := s.bd.Begin(p.Context())
	if err != nil {
		return nil, err
	}
	defer tx.Rollback(p.Context())
	revision, err := s.probar(p, tx, e.Prueba, true)
	if err != nil {
		return nil, err
	}
	if revision != e.Revision {
		return nil, fallo(http.StatusConflict)
	}
	if _, err = tx.Exec(p.Context(), `UPDATE cuentas SET sal = $2, bloques = $3, pasadas = $4, acceso = $5, clave = $6,
		bloque = $7, revision = revision + 1, recuperacion_acceso = NULL, recuperacion_clave = NULL, cambiada = now()
		WHERE id = $1`, p.cuenta, e.Sal, e.Bloques, e.Pasadas, s.macAcceso(p.cuenta, e.Acceso),
		s.sellar(p.cuenta, "clave", e.Clave), e.Bloque); err != nil {
		return nil, err
	}
	if _, err = tx.Exec(p.Context(), `DELETE FROM sesiones WHERE cuenta = $1`, p.cuenta); err != nil {
		return nil, err
	}
	ficha, err := abrirSesion(p.Context(), tx, p.cuenta)
	if err != nil {
		return nil, err
	}
	return map[string]any{"ficha": ficha}, tx.Commit(p.Context())
}

func (s *servicio) borrar(p *peticion) (any, error) {
	var e struct {
		Prueba []byte `json:"prueba"`
	}
	if err := leer(p, maxCuerpoCorto, &e); err != nil {
		return nil, err
	}
	tx, err := s.bd.Begin(p.Context())
	if err != nil {
		return nil, err
	}
	defer tx.Rollback(p.Context())
	if _, err = s.probar(p, tx, e.Prueba, false); err != nil {
		return nil, err
	}
	if _, err = tx.Exec(p.Context(), `DELETE FROM cuentas WHERE id = $1`, p.cuenta); err != nil {
		return nil, err
	}
	return nil, tx.Commit(p.Context())
}

func (s *servicio) nombrar(p *peticion) (any, error) {
	var e struct {
		Nombre []byte `json:"nombre"`
	}
	if err := leer(p, maxCuerpoCorto, &e); err != nil {
		return nil, err
	}
	if len(e.Nombre) > 400 {
		return nil, fallo(http.StatusBadRequest)
	}
	_, err := s.bd.Exec(p.Context(), `UPDATE sesiones SET nombre = $2 WHERE id = $1`, p.sesion, e.Nombre)
	return nil, err
}

func (s *servicio) sesiones(p *peticion) (any, error) {
	filas, err := s.bd.Query(p.Context(), `SELECT id::text, nombre, usada FROM sesiones
		WHERE cuenta = $1 AND caduca > now() ORDER BY usada DESC`, p.cuenta)
	if err != nil {
		return nil, err
	}
	defer filas.Close()
	lista := []map[string]any{}
	for filas.Next() {
		var id string
		var nombre []byte
		var usada time.Time
		if err := filas.Scan(&id, &nombre, &usada); err != nil {
			return nil, err
		}
		lista = append(lista, map[string]any{"id": id, "nombre": nombre, "usada": usada.UnixMilli(), "actual": id == p.sesion})
	}
	return map[string]any{"sesiones": lista}, filas.Err()
}

func (s *servicio) cerrarSesion(p *peticion) (any, error) {
	// Como texto: un id que no es un uuid no es un error del servidor
	hecho, err := s.bd.Exec(p.Context(), `DELETE FROM sesiones WHERE id::text = $1 AND cuenta = $2`, p.PathValue("id"), p.cuenta)
	if err == nil && hecho.RowsAffected() == 0 {
		err = fallo(http.StatusNotFound)
	}
	return nil, err
}

func (s *servicio) salir(p *peticion) (any, error) {
	_, err := s.bd.Exec(p.Context(), `DELETE FROM sesiones WHERE id = $1`, p.sesion)
	return nil, err
}
