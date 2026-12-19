// Servicio que guarda las contraseñas sincronizadas de Mitis. Solo ve datos
// cifrados: no tiene con qué abrirlos. Diseño completo: docs/contrasenas.md.
//
//	boveda               atiende peticiones
//	boveda invitar [n]   crea n invitaciones (valen 7 días y una sola vez)
//	boveda salud         sale con 0 si el servicio responde (Docker)
package main

import (
	"context"
	"encoding/base64"
	"errors"
	"fmt"
	"log"
	"net/http"
	"os"
	"os/signal"
	"strconv"
	"strings"
	"syscall"
	"time"
)

func entorno(nombre, porDefecto string) string {
	if valor := os.Getenv(nombre); valor != "" {
		return valor
	}
	return porDefecto
}

// El secreto, en un archivo (MITIS_SECRETO_ARCHIVO) o en el entorno: 32 bytes en base64
func leerSecreto() ([]byte, error) {
	texto := os.Getenv("MITIS_SECRETO")
	if ruta := os.Getenv("MITIS_SECRETO_ARCHIVO"); ruta != "" {
		datos, err := os.ReadFile(ruta)
		if err != nil {
			return nil, err
		}
		texto = string(datos)
	}
	secreto, err := base64.StdEncoding.DecodeString(strings.TrimSpace(texto))
	if err != nil || len(secreto) != 32 {
		return nil, errors.New("MITIS_SECRETO debe ser 32 bytes en base64 (openssl rand -base64 32)")
	}
	return secreto, nil
}

func principal() error {
	orden := ""
	if len(os.Args) > 1 {
		orden = os.Args[1]
	}
	escucha := entorno("MITIS_ESCUCHA", ":8087")
	if orden == "salud" {
		cliente := http.Client{Timeout: 3 * time.Second}
		respuesta, err := cliente.Get("http://127.0.0.1" + escucha[strings.LastIndex(escucha, ":"):] + "/salud")
		if err != nil {
			return err
		}
		defer respuesta.Body.Close()
		if respuesta.StatusCode != http.StatusOK {
			return errors.New(respuesta.Status)
		}
		return nil
	}

	secreto, err := leerSecreto()
	if err != nil {
		return err
	}
	ctx, parar := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer parar()
	s, err := nuevoServicio(ctx, os.Getenv("MITIS_BD"), secreto)
	if err != nil {
		return err
	}
	defer s.bd.Close()
	s.trasProxy = os.Getenv("MITIS_PROXY") == "1"

	switch orden {
	case "invitar":
		cuantas := 1
		if len(os.Args) > 2 {
			if cuantas, err = strconv.Atoi(os.Args[2]); err != nil || cuantas < 1 || cuantas > 100 {
				return errors.New("cuántas invitaciones: de 1 a 100")
			}
		}
		for range cuantas {
			codigo, err := s.invitar(ctx)
			if err != nil {
				return err
			}
			fmt.Println(codigo)
		}
		return nil
	case "":
	default:
		return fmt.Errorf("orden desconocida: %s", orden)
	}

	servidor := &http.Server{
		Addr:              escucha,
		Handler:           s.rutas(),
		ReadHeaderTimeout: 5 * time.Second,
		ReadTimeout:       60 * time.Second,
		WriteTimeout:      60 * time.Second,
		IdleTimeout:       90 * time.Second,
		MaxHeaderBytes:    8 << 10,
	}
	go s.limpiar(ctx)
	go func() {
		<-ctx.Done()
		fin, cancelar := context.WithTimeout(context.Background(), 10*time.Second)
		defer cancelar()
		servidor.Shutdown(fin)
	}()
	log.Printf("Escuchando en %s", escucha)
	if err := servidor.ListenAndServe(); !errors.Is(err, http.ErrServerClosed) {
		return err
	}
	return nil
}

func main() {
	if err := principal(); err != nil {
		log.Fatal(err)
	}
}
