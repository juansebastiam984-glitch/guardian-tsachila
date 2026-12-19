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
