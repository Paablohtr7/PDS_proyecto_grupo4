// medidas.h -- Rutinas de medición de los filtros (portables; usadas por el sketch y por el test en PC)
// El script MATLAB etapa3_validacion_medidas.m lee ese formato desde el log del monitor serie.
#pragma once
#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include "dsp_filtros.h"
#include "filtros_coef.h"

typedef void (*EmitFn)(const char *line);
typedef uint32_t (*MicrosFn)(void);

// Banco con los tres filtros, cada uno con su propio estado.
struct Banco {
  FirFilter<FIR_NTAPS> fir;
  SosFilter<BUT_NSEC> but;
  SosFilter<CHE_NSEC> che;
  void init() { fir.init(FIR_H); but.init(BUT_SOS, BUT_NSEC); che.init(CHE_SOS, CHE_NSEC); }
  void reset() { fir.reset(); but.reset(); che.reset(); }
};

// Respuesta al impulso medida en el micro: IMP,n,fir,but,che
static inline void medirImpulso(Banco &b, int n, EmitFn emit) {
  char ln[96];
  b.reset();
  for (int i = 0; i < n; i++) {
    float x = (i == 0) ? 1.f : 0.f;
    snprintf(ln, sizeof(ln), "IMP,%d,%.9g,%.9g,%.9g", i, b.fir.process(x), b.but.process(x), b.che.process(x));
    emit(ln);
  }
}

// Barrido de tonos puros: ganancia (dB) de cada filtro en regimen permanente.
// Genera el tono dentro del firmware (no usa I2S) => mide solo el filtro, sin micrófono ni parlante.
// SWEEP,f_Hz,fir_dB,but_dB,che_dB
static inline void medirBarrido(Banco &b, float f0, float f1, float df, EmitFn emit, void (*tick)(void) = nullptr) {
  const double fs = FS_HZ, A = 0.5;
  const int SETTLE = 4000, LMAX = 4000;
  char ln[96];
  for (float f = f0; f <= f1 + 1e-3f; f += df) {
    int ciclos = (int)floor(LMAX * (double)f / fs);          // ciclos enteros => RMS sin sesgo
    if (ciclos < 1) ciclos = 1;
    int L = (int)lround(ciclos * fs / f);
    double w = 2.0 * M_PI * f / fs, ph = 0.0;
    double sx = 0, sf = 0, sb = 0, sc = 0;
    b.reset();
    for (int n = 0; n < SETTLE + L; n++) {
      float x = (float)(A * sin(ph)); ph += w; if (ph > 2 * M_PI) ph -= 2 * M_PI;
      float yf = b.fir.process(x), yb = b.but.process(x), yc = b.che.process(x);
      if (n >= SETTLE) { sx += (double)x * x; sf += (double)yf * yf; sb += (double)yb * yb; sc += (double)yc * yc; }
    }
    double r = sqrt(sx);
    snprintf(ln, sizeof(ln), "SWEEP,%.1f,%.3f,%.3f,%.3f", f,
             20 * log10(sqrt(sf) / r + 1e-12), 20 * log10(sqrt(sb) / r + 1e-12), 20 * log10(sqrt(sc) / r + 1e-12));
    emit(ln);
    if (tick) tick();
  }
}

// Costo computacional: us por muestra y % de CPU a Fs.   BENCH,nombre,us_por_muestra,cpu_pct,MAC_por_muestra,estado_floats
static inline void medirCosto(Banco &b, MicrosFn micros_fn, EmitFn emit) {
  const int N = 4096, REP = 8;
  static float buf[N], out[N];
  uint32_t s = 12345u;                                      // ruido blanco determinista
  for (int i = 0; i < N; i++) { s = s * 1664525u + 1013904223u; buf[i] = ((int32_t)s >> 8) / 8388608.f * 0.5f; }
  char ln[128];
  volatile float sink = 0;
  struct Item { const char *name; int mac; int state; } it[3] = {
    {"FIR",     FIR_NTAPS,      FIR_NTAPS},
    {"IIR_BUT", 5 * BUT_NSEC,   2 * BUT_NSEC},
    {"IIR_CHE", 5 * CHE_NSEC,   2 * CHE_NSEC}};
  for (int k = 0; k < 3; k++) {
    b.reset();
    uint32_t t0 = micros_fn();
    for (int r = 0; r < REP; r++) {
      if (k == 0) b.fir.processBlock(buf, out, N);
      else if (k == 1) b.but.processBlock(buf, out, N);
      else b.che.processBlock(buf, out, N);
      sink = sink + out[N - 1];
    }
    uint32_t dt = micros_fn() - t0;
    double us = (double)dt / (N * REP);
    snprintf(ln, sizeof(ln), "BENCH,%s,%.4f,%.3f,%d,%d", it[k].name, us, us * FS_HZ / 1e6 * 100.0, it[k].mac, it[k].state);
    emit(ln);
  }
}
