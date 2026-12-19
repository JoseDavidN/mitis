package main

import (
	"context"
	"crypto/aes"
	"crypto/cipher"
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	_ "embed"
	"encoding/base64"
	"encoding/json"
	"errors"
	"io"
	"log"
	"net"
	"net/http"
	"net/netip"
	"strings"
	"time"

	"github.com/jackc/pgx/v5"
	"github.com/jackc/pgx/v5/pgconn"
	"github.com/jackc/pgx/v5/pgxpool"
)

//go:embed esquema.sql
var esquema string

const (
	maxBloque      = 4 << 20
	maxCuerpo      = 6 << 20 // un bloque del máximo, en base64, y lo demás
	maxCuerpoCorto = 8 << 10
	maxSesiones    = 50
	vidaSesion     = 90 * 24 * time.Hour
	vidaInvitacion = 7 * 24 * time.Hour

	// Los mismos límites que Mitis (src/vault.h)
	minBloques, maxBloques, bloquesNormal = 32768, 262144, 65536
	minPasadas, maxPasadas, pasadasNormal = 3, 10, 3

	intentosIP, cadaIP         = 60, 15 * time.Minute   // peticiones de cuenta por IP
	intentosPar, cadaPar       = 10, 15 * time.Minute   // fallos de una IP con una cuenta
	intentosCuenta, cadaCuenta = 100, time.Hour         // fallos de una cuenta, desde cualquier IP
	peticionesIP, cadaPeticion = 1200, 15 * time.Minute // cualquier petición
)

type servicio struct {
	bd        *pgxpool.Pool
	secreto   []byte
	sello     cipher.AEAD
	limites   *limitador
	trasProxy bool
}

func nuevoServicio(ctx context.Context, dsn string, secreto []byte) (*servicio, error) {
	if dsn == "" {
		return nil, errors.New("falta MITIS_BD (postgres://…)")
	}
	bd, err := pgxpool.New(ctx, dsn)
	if err != nil {
		// Sin el texto de pgx: puede citar la dirección
		return nil, errors.New("MITIS_BD no es válida")
	}
	if _, err = bd.Exec(ctx, esquema); err != nil {
		bd.Close()
		return nil, err
	}
	s := &servicio{bd: bd, secreto: secreto, limites: nuevoLimitador()}
	bloque, err := aes.NewCipher(s.mac("sellar"))
	if err != nil {
		return nil, err
	}
	if s.sello, err = cipher.NewGCM(bloque); err != nil {
		return nil, err
	}
	return s, nil
}

// ── Cifrado del lado del servicio ──

// mac: HMAC con el secreto, con las partes separadas sin ambigüedad
func (s *servicio) mac(uso string, partes ...[]byte) []byte {
	h := hmac.New(sha256.New, s.secreto)
	h.Write([]byte(uso))
	for _, parte := range partes {
		suma := sha256.Sum256(parte)
		h.Write(suma[:])
	}
	return h.Sum(nil)
}

// sellar cifra otra vez, con el secreto, la clave de la bóveda: quien robe
// solo la base no puede ni probar contraseñas maestras
func (s *servicio) sellar(cuenta, uso string, datos []byte) []byte {
	nonce := make([]byte, s.sello.NonceSize())
	rand.Read(nonce)
	return s.sello.Seal(nonce, nonce, datos, []byte(uso+" "+cuenta))
}

func (s *servicio) abrir(cuenta, uso string, sellado []byte) ([]byte, error) {
	n := s.sello.NonceSize()
	if len(sellado) < n {
		return nil, errors.New("sello corto")
	}
	return s.sello.Open(nil, sellado[:n], sellado[n:], []byte(uso+" "+cuenta))
}

func alAzar(n int) []byte {
	datos := make([]byte, n)
	rand.Read(datos) // desde Go 1.24 no falla: termina el proceso
	return datos
}

func nuevoID() string {
	b := alAzar(16)
	b[6], b[8] = b[6]&0x0f|0x40, b[8]&0x3f|0x80
	const hexa = "0123456789abcdef"
	var t strings.Builder
	for i, c := range b {
		if i == 4 || i == 6 || i == 8 || i == 10 {
			t.WriteByte('-')
		}
		t.WriteByte(hexa[c>>4])
		t.WriteByte(hexa[c&15])
	}
	return t.String()
}

func huella(texto string) []byte {
	suma := sha256.Sum256([]byte(texto))
	return suma[:]
}

func (s *servicio) invitar(ctx context.Context) (string, error) {
	codigo := base64.RawURLEncoding.EncodeToString(alAzar(18))
	_, err := s.bd.Exec(ctx, `INSERT INTO invitaciones (codigo, caduca) VALUES ($1, $2)`, huella(codigo), time.Now().Add(vidaInvitacion))
	return codigo, err
}

func (s *servicio) limpiar(ctx context.Context) {
	reloj := time.NewTicker(10 * time.Minute)
	defer reloj.Stop()
	for {
		s.limites.limpiar()
		s.bd.Exec(ctx, `DELETE FROM sesiones WHERE caduca < now()`)
		s.bd.Exec(ctx, `DELETE FROM invitaciones WHERE caduca < now()`)
		select {
		case <-ctx.Done():
			return
		case <-reloj.C:
		}
	}
}

// ── HTTP ──

// fallo es un error con su código; el cliente solo recibe el código
type fallo int

func (f fallo) Error() string { return http.StatusText(int(f)) }

type peticion struct {
	*http.Request
	ip     string
	cuenta string // con sesión
	sesion string
}

type manejador func(*peticion) (any, error)

func (s *servicio) rutas() http.Handler {
	mux := http.NewServeMux()
	libre := func(ruta string, m manejador) { mux.Handle(ruta, s.atender(m, false)) }
	con := func(ruta string, m manejador) { mux.Handle(ruta, s.atender(m, true)) }
	mux.HandleFunc("GET /salud", func(w http.ResponseWriter, r *http.Request) {
		if s.bd.Ping(r.Context()) != nil {
			w.WriteHeader(http.StatusServiceUnavailable)
		}
	})
	libre("POST /v1/parametros", s.parametros)
	libre("POST /v1/registrar", s.registrar)
	libre("POST /v1/entrar", s.entrar)
	libre("POST /v1/recuperar", s.recuperar)
	con("GET /v1/boveda", s.bajar)
	con("PUT /v1/boveda", s.subir)
	con("PUT /v1/recuperacion", s.ponerRecuperacion)
	con("POST /v1/cambiar", s.cambiar)
	con("POST /v1/borrar", s.borrar)
	con("PUT /v1/equipo", s.nombrar)
	con("GET /v1/sesiones", s.sesiones)
	con("DELETE /v1/sesiones/{id}", s.cerrarSesion)
	con("DELETE /v1/sesion", s.salir)
	return mux
}

func (s *servicio) ipDe(r *http.Request) string {
	texto, _, _ := net.SplitHostPort(r.RemoteAddr)
	if s.trasProxy {
		// La última la pone nuestro proxy; las anteriores las escribe quien quiera
		saltos := strings.Split(strings.Join(r.Header.Values("X-Forwarded-For"), ","), ",")
		if ultimo := strings.TrimSpace(saltos[len(saltos)-1]); ultimo != "" {
			texto = ultimo
		}
	}
	ip, err := netip.ParseAddr(texto)
	if err != nil {
		return "?"
	}
	ip = ip.Unmap()
	if ip.Is6() {
		// Una conexión de casa tiene una /64 entera
		red, _ := ip.WithZone("").Prefix(64)
		return red.String()
	}
	return ip.String()
}

func (s *servicio) atender(m manejador, conSesion bool) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		cabeceras := w.Header()
		cabeceras.Set("Cache-Control", "no-store")
		cabeceras.Set("X-Content-Type-Options", "nosniff")
		p := &peticion{Request: r, ip: s.ipDe(r)}
		respuesta, err := func() (any, error) {
			if !s.limites.gastar("todo "+p.ip, peticionesIP, cadaPeticion) {
				return nil, fallo(http.StatusTooManyRequests)
			}
			if conSesion {
				if err := s.reconocer(p); err != nil {
					return nil, err
				}
			} else if !s.limites.gastar("cuenta "+p.ip, intentosIP, cadaIP) {
				return nil, fallo(http.StatusTooManyRequests)
			}
			p.Body = http.MaxBytesReader(w, r.Body, maxCuerpo)
			return m(p)
		}()
		if err != nil {
			var f fallo
			if !errors.As(err, &f) {
				f = http.StatusInternalServerError
				if r.Context().Err() == nil {
					// Ruta del patrón, nunca lo recibido
					log.Printf("%s: %v", r.Pattern, sinDatos(err))
				}
			}
			w.WriteHeader(int(f))
			return
		}
		if respuesta == nil {
			respuesta = struct{}{}
		}
		cabeceras.Set("Content-Type", "application/json")
		json.NewEncoder(w).Encode(respuesta)
	})
}

// Los errores de PostgreSQL pueden citar valores en «Detail»: solo el código
func sinDatos(err error) string {
	var pg *pgconn.PgError
	if errors.As(err, &pg) {
		return "PostgreSQL " + pg.Code
	}
	return err.Error()
}

func leer(p *peticion, maximo int64, destino any) error {
	lector := json.NewDecoder(http.MaxBytesReader(nil, p.Body, maximo))
	lector.DisallowUnknownFields()
	if err := lector.Decode(destino); err != nil {
		var grande *http.MaxBytesError
		if errors.As(err, &grande) {
			return fallo(http.StatusRequestEntityTooLarge)
		}
		return fallo(http.StatusBadRequest)
	}
	if _, err := lector.Token(); err != io.EOF {
		return fallo(http.StatusBadRequest)
	}
	return nil
}

func (s *servicio) reconocer(p *peticion) error {
	ficha, ok := strings.CutPrefix(p.Header.Get("Authorization"), "Bearer ")
	if !ok || ficha == "" {
		return fallo(http.StatusUnauthorized)
	}
	// Cada uso la alarga
	err := s.bd.QueryRow(p.Context(),
		`UPDATE sesiones SET usada = now(), caduca = $2 WHERE ficha = $1 AND caduca > now() RETURNING id::text, cuenta::text`,
		huella(ficha), time.Now().Add(vidaSesion)).Scan(&p.sesion, &p.cuenta)
	if errors.Is(err, pgx.ErrNoRows) {
		return fallo(http.StatusUnauthorized)
	}
	return err
}

type ejecutor interface {
	Exec(context.Context, string, ...any) (pgconn.CommandTag, error)
}

func abrirSesion(ctx context.Context, bd ejecutor, cuenta string) (string, error) {
	ficha := base64.RawURLEncoding.EncodeToString(alAzar(32))
	if _, err := bd.Exec(ctx, `INSERT INTO sesiones (id, cuenta, ficha, caduca) VALUES ($1, $2, $3, $4)`,
		nuevoID(), cuenta, huella(ficha), time.Now().Add(vidaSesion)); err != nil {
		return "", err
	}
	_, err := bd.Exec(ctx, `DELETE FROM sesiones WHERE cuenta = $1 AND id NOT IN
		(SELECT id FROM sesiones WHERE cuenta = $1 ORDER BY usada DESC, caduca DESC LIMIT $2)`, cuenta, maxSesiones)
	return ficha, err
}
