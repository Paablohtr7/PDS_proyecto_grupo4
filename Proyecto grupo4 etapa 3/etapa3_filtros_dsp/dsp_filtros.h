#pragma once
#include <math.h>
#include <string.h>
#include <stdint.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// FIR
// y[n] = sum_{k=0}^{N-1} h[k] x[n-k]
// hist[] guarda las N últimas muestras DOS veces (posición p y p+N) para que la
template <int NTAPS>
struct FirFilter {
  const float *h = nullptr;
  float hist[2 * NTAPS];
  int p = 0;

  void init(const float *coef) { h = coef; reset(); }
  void reset() { memset(hist, 0, sizeof(hist)); p = 0; }

  inline float process(float x) {
    p = (p == 0) ? NTAPS - 1 : p - 1;        // la muestra más nueva va en hist[p]
    hist[p] = x;
    hist[p + NTAPS] = x;
    const float *w = &hist[p];               // w[0]=x[n], w[1]=x[n-1], ...
    float acc0 = 0.f, acc1 = 0.f;            // dos acumuladores: algo más de ILP
    int k = 0;
    for (; k + 1 < NTAPS; k += 2) {
      acc0 += h[k] * w[k];
      acc1 += h[k + 1] * w[k + 1];
    }
    if (k < NTAPS) acc0 += h[k] * w[k];
    return acc0 + acc1;
  }
  void processBlock(const float *in, float *out, int n) {
    for (int i = 0; i < n; i++) out[i] = process(in[i]);
  }
};

// IIR (SOS)
// Cada sección: {b0,b1,b2,a1,a2} con a0=1. Forma directa II transpuesta:
//   y  = b0 x + z1
//   z1 = b1 x - a1 y + z2
//   z2 = b2 x - a2 y
template <int MAXSEC>
struct SosFilter {
  const float (*sos)[5] = nullptr;
  int ns = 0;
  float z[MAXSEC][2];

  void init(const float (*coef)[5], int nsec) { sos = coef; ns = nsec; reset(); }
  void reset() { memset(z, 0, sizeof(z)); }

  inline float process(float x) {
    for (int s = 0; s < ns; s++) {
      const float *c = sos[s];
      float y = c[0] * x + z[s][0];
      z[s][0] = c[1] * x - c[3] * y + z[s][1];
      z[s][1] = c[2] * x - c[4] * y;
      x = y;
    }
    return x;
  }
  void processBlock(const float *in, float *out, int n) {
    for (int i = 0; i < n; i++) out[i] = process(in[i]);
  }
};

// FFT
// FFT compleja radix-2 in-place (decimación en tiempo). N debe ser potencia de 2.
template <int N>
struct Fft {
  float cs[N / 2], sn[N / 2];   // twiddles
  float win[N];                 // Hann periódica
  uint16_t rev[N];

  void init() {
    for (int k = 0; k < N / 2; k++) { cs[k] = cosf(2.f * (float)M_PI * k / N); sn[k] = -sinf(2.f * (float)M_PI * k / N); }
    for (int n = 0; n < N; n++) win[n] = 0.5f - 0.5f * cosf(2.f * (float)M_PI * n / N);
    int bits = 0; while ((1 << bits) < N) bits++;
    for (int i = 0; i < N; i++) {
      int r = 0; for (int b = 0; b < bits; b++) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
      rev[i] = (uint16_t)r;
    }
  }
  void transform(float *re, float *im) const {
    for (int i = 0; i < N; i++) {
      int j = rev[i];
      if (j > i) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= N; len <<= 1) {
      int half = len >> 1, step = N / len;
      for (int i = 0; i < N; i += len) {
        for (int k = 0; k < half; k++) {
          float wr = cs[k * step], wi = sn[k * step];
          int a = i + k, b = a + half;
          float tr = re[b] * wr - im[b] * wi;
          float ti = re[b] * wi + im[b] * wr;
          re[b] = re[a] - tr; im[b] = im[a] - ti;
          re[a] += tr;        im[a] += ti;
        }
      }
    }
  }
  // Magnitud en dBFS de los N/2+1 bins de una señal real x[N] (ventana de Hann aplicada).
  // Un seno de amplitud 1 da ~0 dBFS (se compensa la ganancia coherente de Hann = 0.5).
  void magnitudeDb(const float *x, float *dbOut, float *re, float *im) const {
    for (int n = 0; n < N; n++) { re[n] = x[n] * win[n]; im[n] = 0.f; }
    transform(re, im);
    const float norm = 2.f / (0.5f * N);     // 2/N (unilateral) / 0.5 (Hann)
    for (int k = 0; k <= N / 2; k++) {
      float m = sqrtf(re[k] * re[k] + im[k] * im[k]) * norm;
      dbOut[k] = 20.f * log10f(m + 1e-9f);
    }
  }
};
