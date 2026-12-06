// Etapa 2 - Tarea 5: STFT con solapamiento (hop) y espectrograma
//
// Un pulsador inicia una captura de NFR tramas. Por cada hop de H muestras nuevas
// se calcula la FFT de las ultimas N muestras (ventana Hann periodica) y se envia
// una trama binaria por serie:
//
//   [0xA5 0x5A 0xC3 0x3C]   marca de sincronismo (4 bytes)
//   [contador uint16 LE]    numero de trama (0..NFR-1)
//   [H x int16 LE]          las H muestras nuevas (para validar en MATLAB)
//   [N/2+1 x uint8]         nivel por bin: codigo = (dBFS + 100) * 2.5  (0..250)
//
// Al terminar envia una linea de texto: "STAT,t_calculo_max_us,t_envio_max_us".
//
// STFT: X_m[k] = sum_n x[n + m*H] * w[n] * e^{-j 2 pi k n / N}
// Amplitud = 2|X|/(N*CG), CG = (1/N)*sum(w) = 0.5 (Hann) -> 1.0 = escala completa.

#include "AudioTools.h"
#include "esp_dsp.h"
#include "esp_timer.h"

const int sample_rate = 10000;
const int channels    = 1;
const int N           = 1024;   // ventana: T_w = N/Fs = 102.4 ms, df = 9.766 Hz
const int H           = 256;    // hop: 25.6 ms -> solape 75 % -> 39.06 tramas/s
const int NFR         = 300;    // tramas por captura (~7.7 s). Debe coincidir con MATLAB
const int buttonPin   = 18;     // pulsador a GND (INPUT_PULLUP)
const int BLOQUES_DESCARTADOS = 4;
const float DB_MIN    = -100.0f;

const int TX_LEN = 4 + 2 + 2 * H + (N / 2 + 1);

I2SStream inStream;

int16_t x_buf[N];               // ultimas N muestras (se desplaza H por trama)
float   w_hann[N];
__attribute__((aligned(16))) float y_cf[2 * N];
static uint8_t txbuf[TX_LEN];

void capturarMuestras(int16_t* dst, int n) {
  uint8_t* p = (uint8_t*)dst;
  size_t total = (size_t)n * sizeof(int16_t);
  size_t got = 0;
  while (got < total) got += inStream.readBytes(p + got, total - got);
}

void setup() {
  Serial.begin(921600);
  while (!Serial);
  AudioLogger::instance().begin(Serial, AudioLogger::Warning);

  pinMode(buttonPin, INPUT_PULLUP);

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

  for (int n = 0; n < N; n++) w_hann[n] = 0.5f - 0.5f * cosf(2.0f * PI * n / N);   // periodica

  // Marca de sincronismo (fija)
  txbuf[0] = 0xA5; txbuf[1] = 0x5A; txbuf[2] = 0xC3; txbuf[3] = 0x3C;

  Serial.printf("Listo. Fs=%d Hz, N=%d, H=%d, df=%.4f Hz, %d tramas. Presiona el boton (Pin %d).\n",
                sample_rate, N, H, (float)sample_rate / N, NFR, buttonPin);
}

void loop() {
  if (digitalRead(buttonPin) != LOW) return;
  delay(50);
  if (digitalRead(buttonPin) != LOW) return;

  // Vaciar el backlog del DMA y el arranque del microfono; luego buffer en cero
  for (int b = 0; b < BLOQUES_DESCARTADOS; b++) capturarMuestras(x_buf, N);
  memset(x_buf, 0, sizeof(x_buf));

  int64_t t_calc_max = 0, t_tx_max = 0;

  for (uint16_t m = 0; m < NFR; m++) {
    // 1) Desplazar H muestras y leer H nuevas (hop)
    memmove(x_buf, x_buf + H, (N - H) * sizeof(int16_t));
    capturarMuestras(x_buf + (N - H), H);

    int64_t t0 = esp_timer_get_time();

    // 2) Resta de media + ventana Hann + FFT
    long suma = 0;
    for (int i = 0; i < N; i++) suma += x_buf[i];
    float media = (float)suma / N;
    for (int i = 0; i < N; i++) {
      y_cf[2 * i]     = ((float)x_buf[i] - media) / 32768.0f * w_hann[i];
      y_cf[2 * i + 1] = 0.0f;
    }
    dsps_fft2r_fc32(y_cf, N);
    dsps_bit_rev_fc32(y_cf, N);

    // 3) Trama: contador + muestras nuevas + nivel cuantizado por bin
    txbuf[4] = m & 0xFF;
    txbuf[5] = m >> 8;
    memcpy(txbuf + 6, x_buf + (N - H), H * sizeof(int16_t));
    uint8_t* esp = txbuf + 6 + 2 * H;
    const float cg = 0.5f;   // ganancia coherente de la ventana Hann
    for (int k = 0; k <= N / 2; k++) {
      float re = y_cf[2 * k], im = y_cf[2 * k + 1];
      float esc = (k == 0 || k == N / 2) ? 1.0f : 2.0f;
      float a   = esc * sqrtf(re * re + im * im) / ((float)N * cg);
      float db  = 20.0f * log10f(a + 1e-9f);
      if (db < DB_MIN) db = DB_MIN;
      if (db > 0.0f)   db = 0.0f;
      esp[k] = (uint8_t)lroundf((db - DB_MIN) * 2.5f);   // 0..250: nunca coincide con la marca
    }

    int64_t t1 = esp_timer_get_time();
    Serial.write(txbuf, TX_LEN);
    int64_t t2 = esp_timer_get_time();

    if (t1 - t0 > t_calc_max) t_calc_max = t1 - t0;
    if (t2 - t1 > t_tx_max)   t_tx_max   = t2 - t1;
  }

  Serial.printf("STAT,%lld,%lld\n", (long long)t_calc_max, (long long)t_tx_max);

  while (digitalRead(buttonPin) == LOW) delay(10);
  delay(300);
}
