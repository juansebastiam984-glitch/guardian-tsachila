// Prueba en el PC: g++ -I firmware/nodo tests/calculo_test.cpp -o /tmp/calculo_test && /tmp/calculo_test
#include <cassert>
#include <cstdio>
#include <cstring>
#include "calculo.h"

int main() {
  Muestra m[4] = {{0, 10}, {1, 13}, {2, 16}, {3, 19}};              // sube 3 cm/min
  assert(fabs(pendiente(m, 4) - 3.0) < 1e-4);
  Muestra q[3] = {{0, 10}, {1, 10}, {2, 10}};                       // quieto
  assert(fabs(pendiente(q, 3)) < 1e-4);
  assert(pendiente(m, 1) == 0);                                     // una muestra: sin velocidad

  assert(etaMin(50, 0.1f, 80, 0.5f) == -1);                         // no sube
  assert(etaMin(50, 3, 80, 0.5f) == 10);                            // (80-50)/3
  assert(etaMin(85, 3, 80, 0.5f) == 0);                             // ya pasó

  assert(!strcmp(estadoDe(-1, 30, 10), "verde"));
  assert(!strcmp(estadoDe(45, 30, 10), "verde"));
  assert(!strcmp(estadoDe(29.9f, 30, 10), "amarillo"));
  assert(!strcmp(estadoDe(10, 30, 10), "amarillo"));
  assert(!strcmp(estadoDe(9.9f, 30, 10), "rojo"));
  assert(!strcmp(estadoDe(0, 30, 10), "rojo"));

  assert(!strcmp(estadoNivel(5, 13, 27), "verde"));
  assert(!strcmp(estadoNivel(13, 13, 27), "amarillo"));
  assert(!strcmp(estadoNivel(26.9f, 13, 27), "amarillo"));
  assert(!strcmp(estadoNivel(27, 13, 27), "rojo"));
  assert(!strcmp(peorEstado("verde", "amarillo"), "amarillo"));
  assert(!strcmp(peorEstado("rojo", "amarillo"), "rojo"));
  assert(!strcmp(peorEstado("verde", "verde"), "verde"));
  assert(!strcmp(subirUnEscalon("verde", "rojo"), "amarillo"));      // no salta de golpe
  assert(!strcmp(subirUnEscalon("amarillo", "rojo"), "rojo"));
  assert(!strcmp(subirUnEscalon("rojo", "verde"), "verde"));         // bajar es inmediato
  assert(!strcmp(subirUnEscalon("verde", "verde"), "verde"));
  puts("calculo_test: ok");
}
