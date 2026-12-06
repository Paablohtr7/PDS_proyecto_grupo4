// Etapa 2 - Tarea 1: FFT de N puntos con esp-dsp sobre un bloque del INMP441
// y envío por serie de x[n] y |X[k]| para validar contra MATLAB.
//
// Flujo: pulsador -> captura de N muestras -> FFT (esp-dsp, float32)
//        -> serie: "RAW,x0,...,x(N-1)"  "FFT,|X0|,...,|X(N/2)|"  "TFFT,us"

#include "AudioTools.h"
#include "esp_dsp.h"        // esp-dsp: dsps_fft2r_fc32, dsps_bit_rev_fc32
#include "esp_timer.h"

const int sample_rate = 10000;   // Fs = 10 kHz  -> Nyquist = 5 kHz
const int channels    = 1;
const int N           = 1024;    // potencia de 2 (radix-2). df = Fs/N = 9.766 Hz
const int buttonPin   = 18;
const int BLOQUES_DESCARTADOS = 4;  // vaciar backlog de DMA y arranque del micrófono

I2SStream inStream;

int16_t x_raw[N];
// Formato esp-dsp: complejo intercalado [re0, im0, re1, im1, ...]; alineado a 16 B (SIMD del S3)
__attribute__((aligned(16))) float y_cf[2 * N];

void capturarBloque(int16_t* dst, int n) {
  uint8_t* p = (uint8_t*)dst;
  size_t total = (size_t)n * sizeof(int16_t);
  size_t got = 0;
  while (got < total) {
    got += inStream.readBytes(p + got, total - got);
  }
}

void setup() {
  Serial.begin(921600);
  while (!Serial);
  AudioLogger::instance().begin(Serial, AudioLogger::Warning);  // no ensuciar el puerto serie

  pinMode(buttonPin, INPUT_PULLUP);

  auto configIn = inStream.defaultConfig(RX_MODE);
  configIn.sample_rate     = sample_rate;
  configIn.channels        = channels;
  configIn.bits_per_sample = 16;
  configIn.pin_bck  = 4;
  configIn.pin_ws   = 5;
  configIn.pin_data = 6;
  inStream.begin(configIn);

  // Tabla de twiddle factors e^{-j2*pi*k/N} (se calcula una sola vez)
  esp_err_t ret = dsps_fft2r_init_fc32(NULL, N);
  if (ret != ESP_OK) {
    Serial.printf("ERROR init FFT: %d\n", ret);
    while (true) delay(1000);
  }

  Serial.printf("Listo. Fs=%d Hz, N=%d, df=%.4f Hz. Presiona el boton.\n",
                sample_rate, N, (float)sample_rate / N);
}

void loop() {
  if (digitalRead(buttonPin) != LOW) return;
  delay(50);                                   // antirrebote
  if (digitalRead(buttonPin) != LOW) return;

  // 1) Captura (los primeros bloques se descartan)
  for (int b = 0; b < BLOQUES_DESCARTADOS; b++) capturarBloque(x_raw, N);
  capturarBloque(x_raw, N);

  // 2) int16 -> float en [-1,1): la división por 2^15 es exacta en float32
  for (int i = 0; i < N; i++) {
    y_cf[2 * i]     = (float)x_raw[i] / 32768.0f;
    y_cf[2 * i + 1] = 0.0f;
  }

  // 3) FFT radix-2 (sin ventana = ventana rectangular), sin normalizar
  int64_t t0 = esp_timer_get_time();
  dsps_fft2r_fc32(y_cf, N);       // mariposas in-place (salida en orden bit-reverso)
  dsps_bit_rev_fc32(y_cf, N);     // reordenamiento -> X[k], k = 0..N-1
  int64_t t1 = esp_timer_get_time();

  // 4) Envío por serie: bloque de entrada y magnitud de los N/2+1 bins únicos
  Serial.print("RAW,");
  for (int i = 0; i < N; i++) {
    Serial.print(x_raw[i]);
    if (i < N - 1) Serial.print(',');
  }
  Serial.println();

  Serial.print("FFT,");
  for (int k = 0; k <= N / 2; k++) {
    float re = y_cf[2 * k], im = y_cf[2 * k + 1];
    Serial.print(sqrtf(re * re + im * im), 6);
    if (k < N / 2) Serial.print(',');
  }
  Serial.println();

  Serial.printf("TFFT,%lld\n", (long long)(t1 - t0));

  while (digitalRead(buttonPin) == LOW) delay(10);   // esperar a soltar
  delay(300);
}
