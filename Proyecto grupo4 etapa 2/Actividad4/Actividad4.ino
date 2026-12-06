// Etapa 2 - Tarea 4: comparación de ventanas (rectangular vs Hann vs Hamming)
// sobre LA MISMA señal. Un pulsador captura un bloque de N muestras; el
// firmware calcula tres FFT del mismo bloque y envía todo por serie:
//
//   "RAW,x0,...,x(N-1)"          bloque capturado (int16)
//   "FRECT,a0,...,a(N/2)"        amplitud por bin, ventana rectangular
//   "FHANN,a0,...,a(N/2)"        amplitud por bin, ventana Hann
//   "FHAMM,a0,...,a(N/2)"        amplitud por bin, ventana Hamming
//   "TFFT,t_rect_us,t_hann_us,t_hamm_us"   (ventaneo + FFT)
//
// Amplitud = 2|X[k]|/(N*CG), con CG = (1/N)*sum(w): un tono de amplitud A que
// cae justo en un bin se lee A con cualquier ventana (1.0 = escala completa).
// Ventanas "periodicas" (DFT-even): w[n] = a - b*cos(2*pi*n/N), n = 0..N-1.

#include "AudioTools.h"
#include "esp_dsp.h"
#include "esp_timer.h"

// 1 = ignora el micrófono y usa un tono sintético (cuantizado a int16):
//     muestra la fuga teórica sin el ruido de fondo del micrófono.
#define USAR_TONO_SINTETICO 0
const float F_TONO_SINT = 1000.0f;   // 1000/9.766 = 102.4 bins -> NO cae en un bin
const float A_TONO_SINT = 0.5f;

const int sample_rate = 10000;
const int channels    = 1;
const int N           = 1024;        // df = Fs/N = 9.766 Hz
const int buttonPin   = 18;          // pulsador a GND (INPUT_PULLUP)
const int BLOQUES_DESCARTADOS = 4;

I2SStream inStream;

int16_t x_raw[N];
float   x_f[N];                      // bloque en [-1,1) sin componente DC
float   w_hann[N], w_hamm[N];
float   cg_hann, cg_hamm;
__attribute__((aligned(16))) float y_cf[2 * N];
float   amp[N / 2 + 1];
static char txbuf[8192];             // 513 valores x ~13 caracteres

void capturarBloque(int16_t* dst, int n) {
  uint8_t* p = (uint8_t*)dst;
  size_t total = (size_t)n * sizeof(int16_t);
  size_t got = 0;
  while (got < total) got += inStream.readBytes(p + got, total - got);
}

// FFT del bloque x_f multiplicado por la ventana w (w == NULL -> rectangular).
// Deja la amplitud normalizada en amp[] y devuelve el tiempo (ventaneo + FFT).
int64_t espectro(const float* w, float cg) {
  int64_t t0 = esp_timer_get_time();
  for (int i = 0; i < N; i++) {
    y_cf[2 * i]     = (w ? x_f[i] * w[i] : x_f[i]);
    y_cf[2 * i + 1] = 0.0f;
  }
  dsps_fft2r_fc32(y_cf, N);
  dsps_bit_rev_fc32(y_cf, N);
  int64_t t1 = esp_timer_get_time();

  for (int k = 0; k <= N / 2; k++) {
    float re = y_cf[2 * k], im = y_cf[2 * k + 1];
    float esc = (k == 0 || k == N / 2) ? 1.0f : 2.0f;
    amp[k] = esc * sqrtf(re * re + im * im) / ((float)N * cg);
  }
  return t1 - t0;
}

void enviarEspectro(const char* etiqueta) {
  int len = snprintf(txbuf, sizeof(txbuf), "%s,", etiqueta);
  for (int k = 0; k <= N / 2; k++) {
    len += snprintf(txbuf + len, sizeof(txbuf) - len, "%.6e%c", amp[k], (k < N / 2) ? ',' : '\n');
  }
  Serial.write((const uint8_t*)txbuf, len);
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

  // Ventanas periodicas y ganancia coherente CG = (1/N) * sum(w)
  double s_hann = 0.0, s_hamm = 0.0;
  for (int n = 0; n < N; n++) {
    float c = cosf(2.0f * PI * n / N);
    w_hann[n] = 0.5f  - 0.5f  * c;
    w_hamm[n] = 0.54f - 0.46f * c;
    s_hann += w_hann[n];
    s_hamm += w_hamm[n];
  }
  cg_hann = (float)(s_hann / N);   // = 0.5
  cg_hamm = (float)(s_hamm / N);   // = 0.54

  Serial.printf("Listo. Fs=%d Hz, N=%d, df=%.4f Hz. Presiona el boton (Pin %d).\n",
                sample_rate, N, (float)sample_rate / N, buttonPin);
}

void loop() {
  if (digitalRead(buttonPin) != LOW) return;
  delay(50);
  if (digitalRead(buttonPin) != LOW) return;

  // 1) Un unico bloque x[n], compartido por las tres ventanas
#if USAR_TONO_SINTETICO
  for (int i = 0; i < N; i++) {
    x_raw[i] = (int16_t)lroundf(A_TONO_SINT * 32767.0f * sinf(2.0f * PI * F_TONO_SINT * i / sample_rate));
  }
#else
  for (int b = 0; b < BLOQUES_DESCARTADOS; b++) capturarBloque(x_raw, N);
  capturarBloque(x_raw, N);
#endif

  // 2) A float en [-1,1) y resta de la media (el DC no es sonido y se filtra
  //    hacia los bins vecinos con la ventana rectangular)
  long suma = 0;
  for (int i = 0; i < N; i++) suma += x_raw[i];
  float media = (float)suma / N / 32768.0f;
  for (int i = 0; i < N; i++) x_f[i] = (float)x_raw[i] / 32768.0f - media;

  // 3) Envio del bloque
  Serial.print("RAW,");
  for (int i = 0; i < N; i++) {
    Serial.print(x_raw[i]);
    if (i < N - 1) Serial.print(',');
  }
  Serial.println();

  // 4) Tres FFT del mismo bloque
  int64_t t_rect = espectro(NULL,   1.0f);    enviarEspectro("FRECT");
  int64_t t_hann = espectro(w_hann, cg_hann); enviarEspectro("FHANN");
  int64_t t_hamm = espectro(w_hamm, cg_hamm); enviarEspectro("FHAMM");

  Serial.printf("TFFT,%lld,%lld,%lld\n", (long long)t_rect, (long long)t_hann, (long long)t_hamm);

  while (digitalRead(buttonPin) == LOW) delay(10);
  delay(300);
}
