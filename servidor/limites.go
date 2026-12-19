package main

import (
	"sync"
	"time"
)

// limitador cuenta intentos por clave (IP, cuenta…) en ventanas fijas. En
// memoria: el servicio es un solo proceso, y reiniciarlo solo perdona lo último.
type limitador struct {
	mu       sync.Mutex
	ventanas map[string]*ventana
}

type ventana struct {
	usos int
	fin  time.Time
}

// Con una avalancha de claves distintas no debe crecer sin fin
const maxVentanas = 100_000

func nuevoLimitador() *limitador { return &limitador{ventanas: map[string]*ventana{}} }

// gastar apunta un intento; falso si ya no quedan. Se apunta antes de
// comprobar nada: así, muchas peticiones a la vez no se cuelan
func (l *limitador) gastar(clave string, maximo int, cada time.Duration) bool {
	l.mu.Lock()
	defer l.mu.Unlock()
	ahora := time.Now()
	v := l.ventanas[clave]
	if v == nil || ahora.After(v.fin) {
		if v == nil && len(l.ventanas) >= maxVentanas {
			l.podar(ahora)
			if len(l.ventanas) >= maxVentanas {
				return false
			}
		}
		v = &ventana{fin: ahora.Add(cada)}
		l.ventanas[clave] = v
	}
	if v.usos >= maximo {
		return false
	}
	v.usos++
	return true
}

// devolver deshace un intento que salió bien
func (l *limitador) devolver(clave string) {
	l.mu.Lock()
	defer l.mu.Unlock()
	if v := l.ventanas[clave]; v != nil && v.usos > 0 {
		v.usos--
	}
}

func (l *limitador) podar(ahora time.Time) {
	for clave, v := range l.ventanas {
		if ahora.After(v.fin) {
			delete(l.ventanas, clave)
		}
	}
}

func (l *limitador) limpiar() {
	l.mu.Lock()
	defer l.mu.Unlock()
	l.podar(time.Now())
}
