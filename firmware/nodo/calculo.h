// Cálculo puro (sin Arduino) para poder probarlo en el PC: pendiente, tiempo restante y estado.
#pragma once
#include <math.h>

struct Muestra { float t_min; float nivel_cm; };

// Velocidad de subida en cm/min: pendiente de la recta por mínimos cuadrados (aguanta el ruido del sensor).
inline float pendiente(const Muestra* m, int n) {
  if (n < 2) return 0;
  float st = 0, sy = 0, stt = 0, sty = 0;
  for (int i = 0; i < n; i++) { st += m[i].t_min; sy += m[i].nivel_cm; stt += m[i].t_min * m[i].t_min; sty += m[i].t_min * m[i].nivel_cm; }
  float den = n * stt - st * st;
  return den == 0 ? 0 : (n * sty - st * sy) / den;
}

// Minutos hasta el nivel crítico. -1 = el agua no sube (o baja); 0 = ya pasó.
inline float etaMin(float nivel, float vel, float critico, float vel_min) {
  if (nivel >= critico) return 0;
  if (vel < vel_min) return -1;
  return (critico - nivel) / vel;
}

inline const char* estadoDe(float eta, float amarillo_min, float rojo_min) {
  if (eta < 0) return "verde";
  if (eta < rojo_min) return "rojo";   // incluye eta = 0 (ya pasó el nivel crítico)
  if (eta < amarillo_min) return "amarillo";
  return "verde";
}

// Estado por zona de nivel (normal / medio / alto), útil cuando se conoce la altura del depósito.
inline const char* estadoNivel(float nivel, float medio_cm, float alto_cm) {
  if (nivel >= alto_cm) return "rojo";
  if (nivel >= medio_cm) return "amarillo";
  return "verde";
}

// El estado final es el más grave de los dos criterios (zona de nivel y tiempo restante).
inline const char* peorEstado(const char* a, const char* b) {
  auto grado = [](const char* e) { return e[0] == 'r' ? 2 : e[0] == 'a' ? 1 : 0; };
  return grado(a) >= grado(b) ? a : b;
}

// El estado solo sube un escalón por lectura (verde -> amarillo -> rojo); bajar es inmediato.
// Así el amarillo siempre se ve al menos una lectura antes del rojo.
inline const char* subirUnEscalon(const char* anterior, const char* nuevo) {
  auto grado = [](const char* e) { return e[0] == 'r' ? 2 : e[0] == 'a' ? 1 : 0; };
  return grado(nuevo) > grado(anterior) + 1 ? "amarillo" : nuevo;
}
