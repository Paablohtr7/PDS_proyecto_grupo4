// Etapa 2 - Tarea 3: analizador de espectro en tiempo real (magnitud) en ESP32-S3
//
// Captura continua del INMP441 -> FFT de N puntos (esp-dsp) por bloque -> serie.
//
// MODO_PLOTTER = 0 : formato para MATLAB (analizador_espectro_matlab.m)
//     "SPEC,a0,...,a(N/2)"   amplitud de cada bin (escala completa = 1.0)
//     "PK,k,f_Hz,amp,t_fft_us"  pico espectral calculado en la ESP32
// MODO_PLOTTER = 1 : un valor por linea (Serial Plotter de Arduino IDE)

#include "AudioTools.h"
#include "esp_dsp.h"
#include "esp_timer.h"

#define MODO_PLOTTER 0

const int sample_rate = 10000;   // Fs = 10 kHz -> Nyquist = 5 kHz
const int channels    = 1;
const int N           = 1024;    // df = Fs/N = 9.766 Hz, T_bloque = 102.4 ms
const int K_MIN       = 5;       // la busqueda del pico ignora f < ~49 Hz (DC/deriva)
const int K_PLOT      = 100;     // modo plotter: bins 1..K_PLOT (hasta ~977 Hz)

I2SStream inStream;

int16_t x_raw[N];
__attribute__((aligned(16))) float y_cf[2 * N];   // complejo intercalado [re, im]
float amp[N / 2 + 1];
static char txbuf[6144];                          // 513 valores x ~7 caracteres

void capturarBloque(int16_t* dst, int n) {
  uint8_t* p = (uint8_t*)dst;
  size_t total = (size_t)n * sizeof(int16_t);
  size_t got = 0;
  while (got < total) got += inStream.readBytes(p + got, total - got);
}

void setup() {
  Serial.begin(921600);
  while (!Serial);
  AudioLogger::instance().begin(Serial, AudioLogger::Warning);

  auto configIn = inStream.defaultConfig(RX_MODE);
  configIn.sample_rate     = sample_rate;
  configIn.channels        = channels;
  configIn.bits_per_sample = 16;
  configIn.pin_bck  = 4;
  configIn.pin_ws   = 5;
  configIn.pin_data = 6;
  inStream.begin(configIn);

  if (dsps_fft2r_init_fc32(NULL, N) != ESP_OK) {
    Serial.println("ERROR init FFT");
    while (true) delay(1000);
  }

  // Arranque del microfono y vaciado inicial del DMA (una sola vez)
  for (int b = 0; b < 4; b++) capturarBloque(x_raw, N);
}

void loop() {
  // 1) Bloque contiguo de N muestras (sin solape; el solape llega con la STFT)
  capturarBloque(x_raw, N);

  // 2) Escala a [-1,1) y resta de la media del bloque (el INMP441 tiene offset DC)
  long suma = 0;
  for (int i = 0; i < N; i++) suma += x_raw[i];
  float media = (float)suma / N / 32768.0f;
  for (int i = 0; i < N; i++) {
    y_cf[2 * i]     = (float)x_raw[i] / 32768.0f - media;
    y_cf[2 * i + 1] = 0.0f;
  }

  // 3) FFT (ventana rectangular)
  int64_t t0 = esp_timer_get_time();
  dsps_fft2r_fc32(y_cf, N);
  dsps_bit_rev_fc32(y_cf, N);
  int64_t t1 = esp_timer_get_time();

  // 4) Amplitud por bin: 2|X[k]|/N  (k=0 y k=N/2 no tienen imagen conjugada: |X|/N)
  for (int k = 0; k <= N / 2; k++) {
    float re = y_cf[2 * k], im = y_cf[2 * k + 1];
    float esc = (k == 0 || k == N / 2) ? 1.0f : 2.0f;
    amp[k] = esc * sqrtf(re * re + im * im) / N;
  }

  // 5) Pico espectral en k >= K_MIN
  int kpk = K_MIN;
  for (int k = K_MIN + 1; k < N / 2; k++) if (amp[k] > amp[kpk]) kpk = k;
  float f_pk = (float)kpk * sample_rate / N;

#if MODO_PLOTTER
  for (int k = 1; k <= K_PLOT; k++) {
    Serial.print("Amp:");
    Serial.println(amp[k], 4);
  }
#else
  int len = snprintf(txbuf, sizeof(txbuf), "SPEC,");
  for (int k = 0; k <= N / 2; k++) {
    len += snprintf(txbuf + len, sizeof(txbuf) - len, "%.4f%c", amp[k], (k < N / 2) ? ',' : '\n');
  }
  Serial.write((const uint8_t*)txbuf, len);
  Serial.printf("PK,%d,%.2f,%.4f,%lld\n", kpk, f_pk, amp[kpk], (long long)(t1 - t0));
#endif
}
