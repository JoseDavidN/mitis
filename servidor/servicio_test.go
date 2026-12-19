package main

// Pruebas de seguridad del servicio, contra un PostgreSQL de verdad.
// MITIS_BD_PRUEBAS: una base desechable (tests/boveda.sh la crea). Cada prueba
// usa la suya, así que van en paralelo.

import (
	"bytes"
	"context"
	"encoding/base64"
	"encoding/json"
	"fmt"
	"log"
	"math"
	"net/http"
	"net/http/httptest"
	"net/url"
	"os"
	"slices"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/jackc/pgx/v5"
)

type banco struct {
	*testing.T
	s   *servicio
	url string
	dsn string
}

func montar(t *testing.T) *banco {
	t.Helper()
	t.Parallel()
	dsn := os.Getenv("MITIS_BD_PRUEBAS")
	if dsn == "" {
		t.Skip("sin MITIS_BD_PRUEBAS")
	}
	ctx := context.Background()
	admin, err := pgx.Connect(ctx, dsn)
	if err != nil {
		t.Fatal(err)
	}
	defer admin.Close(ctx)
	nombre := "prueba_" + strings.ReplaceAll(nuevoID(), "-", "")
	if _, err := admin.Exec(ctx, "CREATE DATABASE "+nombre); err != nil {
		t.Fatal(err)
	}
	u, _ := url.Parse(dsn)
	u.Path = "/" + nombre
	s, err := nuevoServicio(ctx, u.String(), bytes.Repeat([]byte{7}, 32))
	if err != nil {
		t.Fatal(err)
	}
	servidor := httptest.NewServer(s.rutas())
	t.Cleanup(func() { servidor.Close(); s.bd.Close() })
	return &banco{t, s, servidor.URL, u.String()}
}

type objeto = map[string]any

func (b *banco) pedir(verbo, ruta, ficha string, cuerpo any) (int, objeto) {
	b.Helper()
	var datos []byte
	switch c := cuerpo.(type) {
	case nil:
	case string:
		datos = []byte(c)
	default:
		datos, _ = json.Marshal(c)
	}
	r, _ := http.NewRequest(verbo, b.url+ruta, bytes.NewReader(datos))
	if ficha != "" {
		r.Header.Set("Authorization", "Bearer "+ficha)
	}
	respuesta, err := http.DefaultClient.Do(r)
	if err != nil {
		b.Fatal(err)
	}
	defer respuesta.Body.Close()
	var o objeto
	json.NewDecoder(respuesta.Body).Decode(&o)
	return respuesta.StatusCode, o
}

func (b *banco) espera(codigo int, verbo, ruta, ficha string, cuerpo any) objeto {
	b.Helper()
	obtenido, o := b.pedir(verbo, ruta, ficha, cuerpo)
	if obtenido != codigo {
		b.Fatalf("%s %s: %d, se esperaba %d", verbo, ruta, obtenido, codigo)
	}
	return o
}

func rep(c byte, n int) []byte { return bytes.Repeat([]byte{c}, n) }

func (b *banco) datosDe(usuario string, marca byte) objeto {
	b.Helper()
	invitacion, err := b.s.invitar(context.Background())
	if err != nil {
		b.Fatal(err)
	}
	return objeto{"usuario": usuario, "invitacion": invitacion, "sal": rep(marca, 16), "bloques": 65536, "pasadas": 3,
		"acceso": rep(marca, 32), "clave": rep(marca, 72), "bloque": rep(marca, 500)}
}

func (b *banco) cuenta(usuario string, marca byte) string {
	b.Helper()
	return b.espera(200, "POST", "/v1/registrar", "", b.datosDe(usuario, marca))["ficha"].(string)
}

func contenido(o objeto, campo string) []byte {
	texto, _ := o[campo].(string)
	datos, _ := base64.StdEncoding.DecodeString(texto)
	return datos
}

func cambio(prueba, marca byte, revision int) objeto {
	return objeto{"prueba": rep(prueba, 32), "revision": revision, "sal": rep(marca, 16), "bloques": 65536, "pasadas": 3,
		"acceso": rep(marca, 32), "clave": rep(marca, 72), "bloque": rep(marca, 500)}
}

func TestRecorrido(t *testing.T) {
	b := montar(t)
	a := b.cuenta("ana", 'a')
	b.espera(200, "PUT", "/v1/boveda", a, objeto{"revision": 1, "bloque": rep('n', 900)})
	o := b.espera(200, "POST", "/v1/entrar", "", objeto{"usuario": " ANA ", "acceso": rep('a', 32)})
	if !bytes.Equal(contenido(o, "bloque"), rep('n', 900)) || !bytes.Equal(contenido(o, "clave"), rep('a', 72)) || o["revision"] != 2.0 {
		t.Fatal("no devuelve lo guardado")
	}
	if n := len(b.espera(200, "GET", "/v1/sesiones", a, nil)["sesiones"].([]any)); n != 2 {
		t.Fatalf("%d sesiones", n)
	}
}

// Base robada: nada de lo que identifica a alguien ni de lo que sirve para
// entrar o para probar contraseñas maestras está en ella
func TestBaseRobada(t *testing.T) {
	b := montar(t)
	ficha := b.cuenta("ana.perez@correo.com", 'a')
	b.espera(200, "PUT", "/v1/recuperacion", ficha, objeto{"prueba": rep('a', 32), "acceso": rep('r', 32), "clave": rep('q', 72)})
	sobrante, _ := b.s.invitar(context.Background())

	var volcado bytes.Buffer
	con, err := pgx.Connect(context.Background(), b.dsn)
	if err != nil {
		t.Fatal(err)
	}
	defer con.Close(context.Background())
	for _, tabla := range []string{"cuentas", "sesiones", "invitaciones"} {
		if _, err := con.PgConn().CopyTo(context.Background(), &volcado, "COPY "+tabla+" TO STDOUT (FORMAT binary)"); err != nil {
			t.Fatal(err)
		}
	}
	if !bytes.Contains(volcado.Bytes(), rep('a', 500)) {
		t.Fatal("el volcado no incluye el bloque: la prueba no comprueba nada")
	}
	// El bloque cifrado sí está; se quita para buscar lo demás
	resto := bytes.ReplaceAll(volcado.Bytes(), rep('a', 500), nil)
	for nombre, secreto := range map[string][]byte{
		"usuario": []byte("ana.perez"), "dominio": []byte("correo.com"), "sesión": []byte(ficha), "invitación": []byte(sobrante),
		"clave de acceso": rep('a', 32), "código de recuperación": rep('r', 32), "clave envuelta": rep('q', 72),
		"huella del usuario sin secreto": huella("ana.perez@correo.com"),
	} {
		if bytes.Contains(resto, secreto) {
			t.Errorf("la base contiene: %s", nombre)
		}
	}
}

// La cuenta A no lee, cambia ni borra nada de B
func TestAccesoAjeno(t *testing.T) {
	b := montar(t)
	a, otra := b.cuenta("ana", 'a'), b.cuenta("beto", 'b')
	suya := b.espera(200, "GET", "/v1/sesiones", otra, nil)["sesiones"].([]any)[0].(objeto)["id"].(string)

	if bytes.Contains(contenido(b.espera(200, "GET", "/v1/boveda", a, nil), "bloque"), []byte("b")) {
		t.Fatal("A ve el bloque de B")
	}
	b.espera(404, "DELETE", "/v1/sesiones/"+suya, a, nil)
	b.espera(404, "DELETE", "/v1/sesiones/x'%20OR%20'1'='1", a, nil)
	b.espera(400, "PUT", "/v1/boveda", a, objeto{"revision": 1, "bloque": rep('z', 500), "cuenta": "beto"})
	b.espera(401, "POST", "/v1/cambiar", a, cambio('b', 'z', 1))
	b.espera(401, "POST", "/v1/borrar", a, objeto{"prueba": rep('b', 32)})
	b.espera(200, "POST", "/v1/borrar", a, objeto{"prueba": rep('a', 32)})

	if o := b.espera(200, "GET", "/v1/boveda", otra, nil); !bytes.Equal(contenido(o, "bloque"), rep('b', 500)) || o["revision"] != 1.0 {
		t.Fatal("A cambió lo de B")
	}
	b.espera(401, "GET", "/v1/boveda", a, nil)
}

func TestSesiones(t *testing.T) {
	b := montar(t)
	a := b.cuenta("ana", 'a')
	for _, mala := range []string{"", "x", a + "x", a[:len(a)-1], strings.ToUpper(a), "' OR 1=1 --"} {
		b.espera(401, "GET", "/v1/boveda", mala, nil)
	}
	// Con la sesión sola no se cambia la cuenta ni se borra
	b.espera(400, "POST", "/v1/borrar", a, objeto{})
	b.espera(401, "POST", "/v1/borrar", a, objeto{"prueba": rep('x', 32)})
	b.espera(401, "PUT", "/v1/recuperacion", a, objeto{"prueba": rep('x', 32), "acceso": rep('r', 32), "clave": rep('r', 72)})

	if _, err := b.s.bd.Exec(context.Background(), "UPDATE sesiones SET caduca = now() - interval '1 second'"); err != nil {
		t.Fatal(err)
	}
	b.espera(401, "GET", "/v1/boveda", a, nil)
	a = b.espera(200, "POST", "/v1/entrar", "", objeto{"usuario": "ana", "acceso": rep('a', 32)})["ficha"].(string)
	b.espera(200, "DELETE", "/v1/sesion", a, nil)
	b.espera(401, "GET", "/v1/boveda", a, nil)
}

// Cambiar la maestra echa a los demás equipos y anula maestra y código anteriores
func TestCambiarMaestra(t *testing.T) {
	b := montar(t)
	a := b.cuenta("ana", 'a')
	robada := b.espera(200, "POST", "/v1/entrar", "", objeto{"usuario": "ana", "acceso": rep('a', 32)})["ficha"].(string)
	b.espera(200, "PUT", "/v1/recuperacion", a, objeto{"prueba": rep('a', 32), "acceso": rep('r', 32), "clave": rep('q', 72)})
	b.espera(409, "POST", "/v1/cambiar", a, cambio('a', 'n', 9))
	nueva := b.espera(200, "POST", "/v1/cambiar", a, cambio('a', 'n', 1))["ficha"].(string)

	b.espera(401, "GET", "/v1/boveda", robada, nil)
	b.espera(401, "PUT", "/v1/boveda", a, objeto{"revision": 2, "bloque": rep('z', 500)})
	b.espera(401, "POST", "/v1/entrar", "", objeto{"usuario": "ana", "acceso": rep('a', 32)})
	b.espera(401, "POST", "/v1/recuperar", "", objeto{"usuario": "ana", "acceso": rep('r', 32)})
	b.espera(200, "GET", "/v1/boveda", nueva, nil)
	b.espera(200, "POST", "/v1/entrar", "", objeto{"usuario": "ana", "acceso": rep('n', 32)})
}

func TestRecuperacion(t *testing.T) {
	b := montar(t)
	a := b.cuenta("ana", 'a')
	// Sin código puesto no hay nada que adivinar
	b.espera(401, "POST", "/v1/recuperar", "", objeto{"usuario": "ana", "acceso": rep(0, 32)})
	b.espera(200, "PUT", "/v1/recuperacion", a, objeto{"prueba": rep('a', 32), "acceso": rep('r', 32), "clave": rep('q', 72)})
	// La maestra no vale como código ni el código como maestra
	b.espera(401, "POST", "/v1/recuperar", "", objeto{"usuario": "ana", "acceso": rep('a', 32)})
	b.espera(401, "POST", "/v1/entrar", "", objeto{"usuario": "ana", "acceso": rep('r', 32)})
	o := b.espera(200, "POST", "/v1/recuperar", "", objeto{"usuario": "ana", "acceso": rep('r', 32)})
	ficha := o["ficha"].(string)
	b.espera(401, "POST", "/v1/borrar", ficha, objeto{"prueba": rep('r', 32)})
	b.espera(200, "POST", "/v1/cambiar", ficha, cambio('r', 'n', 1))
	b.espera(401, "POST", "/v1/recuperar", "", objeto{"usuario": "ana", "acceso": rep('r', 32)})
}

func TestInvitaciones(t *testing.T) {
	b := montar(t)
	ctx := context.Background()
	b.cuenta("ana", 'a')
	datos := b.datosDe("beto", 'b')
	buena := datos["invitacion"]
	for _, mala := range []string{"", "inventada", buena.(string) + "x"} {
		datos["invitacion"] = mala
		b.espera(403, "POST", "/v1/registrar", "", datos)
		// Sin invitación no se sabe si un usuario existe
		datos["usuario"] = "ana"
		b.espera(403, "POST", "/v1/registrar", "", datos)
		datos["usuario"] = "beto"
	}
	datos["invitacion"] = buena
	datos["usuario"] = "ANA"
	b.espera(409, "POST", "/v1/registrar", "", datos) // y no la gasta

	// Muchos a la vez con la misma: solo entra uno
	var grupo sync.WaitGroup
	var mu sync.Mutex
	entraron := 0
	for i := range 12 {
		d := b.datosDe(fmt.Sprintf("u%d", i), 'u')
		d["invitacion"] = buena
		grupo.Go(func() {
			if codigo, _ := b.pedir("POST", "/v1/registrar", "", d); codigo == 200 {
				mu.Lock()
				entraron++
				mu.Unlock()
			}
		})
	}
	grupo.Wait()
	if entraron != 1 {
		t.Fatalf("una invitación sirvió %d veces", entraron)
	}
	datos = b.datosDe("caro", 'c')
	b.s.bd.Exec(ctx, "UPDATE invitaciones SET caduca = now() - interval '1 second'")
	b.espera(403, "POST", "/v1/registrar", "", datos)
}

// Dos equipos suben a la vez: solo uno gana y nadie pisa a nadie
func TestSubidasALaVez(t *testing.T) {
	b := montar(t)
	a := b.cuenta("ana", 'a')
	var grupo sync.WaitGroup
	codigos := make([]int, 20)
	for i := range codigos {
		grupo.Go(func() {
			codigos[i], _ = b.pedir("PUT", "/v1/boveda", a, objeto{"revision": 1, "bloque": rep(byte('A'+i), 500)})
		})
	}
	grupo.Wait()
	slices.Sort(codigos)
	if codigos[0] != 200 || codigos[1] != 409 || codigos[19] != 409 {
		t.Fatal(codigos)
	}
	if o := b.espera(200, "GET", "/v1/boveda", a, nil); o["revision"] != 2.0 {
		t.Fatal(o["revision"])
	}
}

func TestFuerzaBruta(t *testing.T) {
	b := montar(t)
	b.cuenta("ana", 'a')
	// A la vez, para que no se cuelen entre la comprobación y la cuenta
	var grupo sync.WaitGroup
	var mu sync.Mutex
	probadas := 0
	for i := range 40 {
		grupo.Go(func() {
			codigo, _ := b.pedir("POST", "/v1/entrar", "", objeto{"usuario": "ana", "acceso": rep(byte(i), 32)})
			if codigo != 429 {
				mu.Lock()
				probadas++
				mu.Unlock()
			}
		})
	}
	grupo.Wait()
	if probadas != intentosPar {
		t.Fatalf("se probaron %d contraseñas", probadas)
	}
	// Ni con la buena; y una cuenta que no existe se comporta igual
	b.espera(429, "POST", "/v1/entrar", "", objeto{"usuario": "ana", "acceso": rep('a', 32)})

	// Desde muchas IP: el tope es por cuenta
	b.s.trasProxy = true
	aceptados := 0
	for i := range intentosCuenta + 20 {
		cuerpo, _ := json.Marshal(objeto{"usuario": "ana", "acceso": rep('x', 32)})
		r, _ := http.NewRequest("POST", b.url+"/v1/entrar", bytes.NewReader(cuerpo))
		r.Header.Set("X-Forwarded-For", fmt.Sprintf("203.0.%d.%d", i/200, i%200+1))
		respuesta, err := http.DefaultClient.Do(r)
		if err != nil {
			t.Fatal(err)
		}
		respuesta.Body.Close()
		if respuesta.StatusCode == 401 {
			aceptados++
		}
	}
	if aceptados != intentosCuenta-intentosPar {
		t.Fatalf("%d intentos desde otras IP", aceptados)
	}
}

// Quien escribe su propio X-Forwarded-For no estrena IP en cada intento
func TestIPFingida(t *testing.T) {
	s := &servicio{trasProxy: true}
	r := httptest.NewRequest("GET", "/", nil)
	r.Header.Add("X-Forwarded-For", "1.1.1.1, 2.2.2.2")
	r.Header.Add("X-Forwarded-For", "198.51.100.7")
	if ip := s.ipDe(r); ip != "198.51.100.7" {
		t.Fatal(ip)
	}
	s.trasProxy = false
	r.RemoteAddr = "[2001:db8:1:2:aaaa::1]:99"
	if ip := s.ipDe(r); ip != "2001:db8:1:2::/64" {
		t.Fatal(ip)
	}
}

// Las respuestas no distinguen un usuario con cuenta de uno sin ella
func TestAveriguarUsuarios(t *testing.T) {
	b := montar(t)
	b.cuenta("ana", 'a')
	existe := b.espera(200, "POST", "/v1/parametros", "", objeto{"usuario": "ana"})
	no := b.espera(200, "POST", "/v1/parametros", "", objeto{"usuario": "nadie"})
	otra := b.espera(200, "POST", "/v1/parametros", "", objeto{"usuario": "nadie"})
	if len(contenido(no, "sal")) != len(contenido(existe, "sal")) || no["bloques"] != existe["bloques"] ||
		no["pasadas"] != existe["pasadas"] || no["sal"] != otra["sal"] {
		t.Fatal("se distingue por los parámetros")
	}
	c1, o1 := b.pedir("POST", "/v1/entrar", "", objeto{"usuario": "ana", "acceso": rep('x', 32)})
	c2, o2 := b.pedir("POST", "/v1/entrar", "", objeto{"usuario": "nadie", "acceso": rep('x', 32)})
	if c1 != c2 || len(o1) != len(o2) {
		t.Fatal("se distingue por la respuesta")
	}

	// Por el tiempo: medianas, alternando para repartir el ruido
	b.s.limites = nuevoLimitador()
	var si, nadie []float64
	medir := func(usuario string) float64 {
		b.s.limites = nuevoLimitador()
		inicio := time.Now()
		b.pedir("POST", "/v1/entrar", "", objeto{"usuario": usuario, "acceso": rep('x', 32)})
		return float64(time.Since(inicio).Microseconds())
	}
	for range 400 {
		si, nadie = append(si, medir("ana")), append(nadie, medir("nadie"))
	}
	slices.Sort(si)
	slices.Sort(nadie)
	diferencia := math.Abs(si[200] - nadie[200])
	t.Logf("medianas: existe %.0f µs, no existe %.0f µs", si[200], nadie[200])
	if diferencia > 1000 {
		t.Errorf("%.0f µs de diferencia", diferencia)
	}
}

func TestInyeccionYBasura(t *testing.T) {
	b := montar(t)
	a := b.cuenta("ana", 'a')
	for _, usuario := range []string{"' OR '1'='1", "ana'; DROP TABLE cuentas; --", "ana\" --", "%", "ana\\", "😀"} {
		b.espera(401, "POST", "/v1/entrar", "", objeto{"usuario": usuario, "acceso": rep('a', 32)})
	}
	for _, usuario := range []string{"", "  ", "ana\x00", strings.Repeat("a", 201)} {
		b.espera(400, "POST", "/v1/entrar", "", objeto{"usuario": usuario, "acceso": rep('a', 32)})
	}
	for _, cuerpo := range []string{"", "null", "[]", "{", `"x"`, `{"usuario":1}`, `{"usuario":"ana","acceso":"%%%"}`,
		`{"usuario":"ana"}{"x":1}`, strings.Repeat("[", 4000), `{"revision":1e99}`} {
		for _, ruta := range []string{"/v1/entrar", "/v1/parametros"} {
			b.s.limites = nuevoLimitador()
			if codigo, _ := b.pedir("POST", ruta, "", cuerpo); codigo != 400 {
				t.Errorf("%s con %.20q: %d", ruta, cuerpo, codigo)
			}
		}
		b.espera(400, "PUT", "/v1/boveda", a, cuerpo)
	}
	for campo, valor := range map[string]any{"sal": rep('s', 15), "bloques": 1024, "pasadas": 1, "acceso": rep('a', 31),
		"clave": rep('c', 71), "bloque": rep('b', 10)} {
		b.s.limites = nuevoLimitador()
		datos := b.datosDe("beto", 'b')
		datos[campo] = valor
		b.espera(400, "POST", "/v1/registrar", "", datos)
	}
	b.espera(405, "DELETE", "/v1/boveda", a, nil)
	b.espera(200, "GET", "/v1/boveda", a, nil)
}

func TestPeticionesEnormes(t *testing.T) {
	b := montar(t)
	a := b.cuenta("ana", 'a')
	b.espera(413, "PUT", "/v1/boveda", a, objeto{"revision": 1, "bloque": rep('b', 6<<20)})
	b.espera(400, "PUT", "/v1/boveda", a, objeto{"revision": 1, "bloque": rep('b', maxBloque+1)})
	b.espera(413, "POST", "/v1/entrar", "", objeto{"usuario": strings.Repeat("a", 20000), "acceso": rep('a', 32)})
	b.espera(413, "PUT", "/v1/equipo", a, objeto{"nombre": rep('n', 20000)})
	b.espera(200, "PUT", "/v1/boveda", a, objeto{"revision": 1, "bloque": rep('b', maxBloque)})
}

func TestPeticionesRepetidas(t *testing.T) {
	b := montar(t)
	ultimo := 0
	for range intentosIP + 1 {
		ultimo, _ = b.pedir("POST", "/v1/parametros", "", objeto{"usuario": "ana"})
	}
	if ultimo != 429 {
		t.Fatal(ultimo)
	}
	l := nuevoLimitador()
	for i := range maxVentanas + 500 {
		l.gastar(fmt.Sprint(i), 1, time.Hour)
	}
	if len(l.ventanas) > maxVentanas {
		t.Fatal("el limitador crece sin fin")
	}
}

// Ni con errores se escribe en el registro nada de lo recibido
func TestRegistroSinDatos(t *testing.T) {
	b := montar(t)
	a := b.cuenta("ana", 'a')
	var registro bytes.Buffer
	var mu sync.Mutex
	log.SetOutput(escritor(func(p []byte) (int, error) { mu.Lock(); defer mu.Unlock(); return registro.Write(p) }))
	defer log.SetOutput(os.Stderr)
	b.s.bd.Exec(context.Background(), "ALTER TABLE cuentas ADD CONSTRAINT nunca CHECK (revision < 2)")
	b.espera(500, "PUT", "/v1/boveda", a, objeto{"revision": 1, "bloque": rep('S', 500)})
	b.espera(401, "POST", "/v1/entrar", "", objeto{"usuario": "secreta", "acceso": rep('S', 32)})
	mu.Lock()
	defer mu.Unlock()
	texto := registro.String()
	if !strings.Contains(texto, "23514") {
		t.Fatalf("no se registró el error: %q", texto)
	}
	for _, dato := range []string{"secreta", "SSSS", base64.StdEncoding.EncodeToString(rep('S', 30)), a, "5353"} {
		if strings.Contains(texto, dato) {
			t.Errorf("el registro contiene %.12q: %s", dato, texto)
		}
	}
}

type escritor func([]byte) (int, error)

func (e escritor) Write(p []byte) (int, error) { return e(p) }
