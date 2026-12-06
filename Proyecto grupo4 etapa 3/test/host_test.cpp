// Prueba en PC del núcleo DSP del firmware (mismo código que corre en el ESP32-S3).
//   g++ -O2 -std=c++17 -I../arduino/etapa3_filtros_dsp host_test.cpp -o host_test && ./host_test > salida.txt
// Genera líneas SWEEP/IMP/BENCH/FFT con el mismo formato que el monitor serie.
#include <cstdio>
#include <chrono>
#include "medidas.h"

static void emit(const char *l) { puts(l); }
static uint32_t us() {
  using namespace std::chrono;
  return (uint32_t)duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

int main() {
  static Banco b; b.init();
  medirImpulso(b, 400, emit);
  medirBarrido(b, 50, 7950, 50, emit);
  medirCosto(b, us, emit);

  // FFT: seno de amplitud 0.5 en el bin 32 (Fs/16 = 1000 Hz con N=512) => debe dar ~ -6.02 dBFS
  static Fft<512> fft; fft.init();
  static float x[512], re[512], im[512], db[257];
  for (int n = 0; n < 512; n++) x[n] = 0.5f * sinf(2.f * (float)M_PI * 32 * n / 512);
  fft.magnitudeDb(x, db, re, im);
  int kmax = 0; for (int k = 1; k <= 256; k++) if (db[k] > db[kmax]) kmax = k;
  printf("FFT,pico_bin,%d,dB,%.3f\n", kmax, db[kmax]);
  for (int k = 0; k <= 256; k++) printf("FFTBIN,%d,%.4f\n", k, db[k]);
  return 0;
}
