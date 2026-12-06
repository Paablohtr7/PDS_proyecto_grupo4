#include <Arduino.h>
#include "esp_dsp.h"
#include "driver/i2s.h"
#include "esp_timer.h"

// --- PINES I2S ---
#define I2S_PORT I2S_NUM_0
#define I2S_WS 5
#define I2S_SCK 4
#define I2S_SD 6

#define N_SAMPLES 1024
#define FS 16000
#define BAUD_RATE 115200
#define FRAMES_POR_REPORTE 32   // ventana de promedio (~2 s a 16 kHz)

__attribute__((aligned(16))) float wind_hann[N_SAMPLES];
__attribute__((aligned(16))) float y_cf[N_SAMPLES * 2];
__attribute__((aligned(16))) float mag[N_SAMPLES / 2];
int32_t i2s_read_buff[N_SAMPLES];

bool terminado = false;

void setupI2S() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = FS,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = N_SAMPLES,
    .use_apll = false
  };
  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };
  i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_PORT, &pin_config);
}

void setup() {
  Serial.begin(BAUD_RATE);
  delay(1500);
  setupI2S();
  dsps_fft2r_init_fc32(NULL, N_SAMPLES);
  dsps_wind_hann_f32(wind_hann, N_SAMPLES);
  Serial.println("Iniciando medicion de desempeno (Tarea 8)...");
}

void loop() {
  // Detenido tras una medicion: escribe cualquier caracter + Enter para repetir
  if (terminado) {
    if (Serial.available()) {
      while (Serial.available()) Serial.read();
      terminado = false;
    }
    delay(20);
    return;
  }

  static uint32_t n = 0;
  static uint64_t t_ventana_ini = 0;
  static double   sum_fft = 0, sum_proc = 0;
  static uint32_t min_fft = UINT32_MAX, max_fft = 0;
  static uint32_t max_proc = 0;

  if (n == 0) {
    // Descartar buffers acumulados para que la medicion sea limpia
    size_t br;
    for (int k = 0; k < 10; k++) {
      i2s_read(I2S_PORT, (void*)i2s_read_buff, sizeof(i2s_read_buff), &br, portMAX_DELAY);
    }
    t_ventana_ini = esp_timer_get_time();
    sum_fft = 0; sum_proc = 0;
    min_fft = UINT32_MAX; max_fft = 0; max_proc = 0;
  }

  // 1. Captura (bloqueante: espera a que el I2S llene 1024 muestras)
  size_t bytes_read = 0;
  i2s_read(I2S_PORT, (void*)i2s_read_buff, sizeof(i2s_read_buff), &bytes_read, portMAX_DELAY);

  // 2. Procesamiento completo: ventana + FFT + magnitud
  uint32_t t_proc0 = (uint32_t)esp_timer_get_time();

  for (int i = 0; i < N_SAMPLES; i++) {
    float s = (float)(i2s_read_buff[i] >> 8);
    y_cf[2 * i]     = s * wind_hann[i];
    y_cf[2 * i + 1] = 0.0f;
  }

  uint32_t t_fft0 = (uint32_t)esp_timer_get_time();
  dsps_fft2r_fc32(y_cf, N_SAMPLES);
  dsps_bit_rev_fc32(y_cf, N_SAMPLES);
  uint32_t t_fft1 = (uint32_t)esp_timer_get_time();

  for (int i = 0; i < N_SAMPLES / 2; i++) {
    mag[i] = sqrtf(y_cf[2 * i] * y_cf[2 * i] + y_cf[2 * i + 1] * y_cf[2 * i + 1]);
  }
  uint32_t t_proc1 = (uint32_t)esp_timer_get_time();

  uint32_t dt_fft  = t_fft1 - t_fft0;    // solo la FFT [us]
  uint32_t dt_proc = t_proc1 - t_proc0;  // ventana + FFT + magnitud [us]

  sum_fft  += dt_fft;
  sum_proc += dt_proc;
  if (dt_fft < min_fft) min_fft = dt_fft;
  if (dt_fft > max_fft) max_fft = dt_fft;
  if (dt_proc > max_proc) max_proc = dt_proc;
  n++;

  // 3. Reporte unico
  if (n >= FRAMES_POR_REPORTE) {
    uint64_t t_ventana_fin = esp_timer_get_time();
    double elapsed_s = (t_ventana_fin - t_ventana_ini) / 1e6;

    double fft_ms_prom  = (sum_fft  / n) / 1000.0;
    double proc_ms_prom = (sum_proc / n) / 1000.0;
    double fps_real     = n / elapsed_s;                    // cuadros/s efectivos
    double periodo_ms   = 1000.0 * N_SAMPLES / FS;          // duracion del bloque de audio
    double fps_teorico  = (double)FS / N_SAMPLES;           // limite por captura
    double fps_max_cpu  = 1000.0 / proc_ms_prom;            // si no se esperara al audio
    double carga_cpu    = 100.0 * proc_ms_prom / periodo_ms;

    Serial.println("--- RESULTADOS TAREA 8 ---");
    Serial.print("Cuadros promediados: ");         Serial.println(n);
    Serial.print("FFT 1024 pts (prom): ");         Serial.print(fft_ms_prom, 3);  Serial.println(" ms");
    Serial.print("FFT min / max: ");               Serial.print(min_fft / 1000.0, 3);
    Serial.print(" / ");                           Serial.print(max_fft / 1000.0, 3); Serial.println(" ms");
    Serial.print("Ventana+FFT+magnitud (prom): "); Serial.print(proc_ms_prom, 3); Serial.println(" ms");
    Serial.print("Ventana+FFT+magnitud (max): ");  Serial.print(max_proc / 1000.0, 3); Serial.println(" ms");
    Serial.print("Duracion del bloque de audio: ");Serial.print(periodo_ms, 3);  Serial.println(" ms");
    Serial.print("Carga de CPU del analisis: ");   Serial.print(carga_cpu, 2);   Serial.println(" %");
    Serial.print("Tasa de refresco medida: ");     Serial.print(fps_real, 2);    Serial.println(" cuadros/s");
    Serial.print("Tasa maxima teorica (Fs/N): ");  Serial.print(fps_teorico, 2); Serial.println(" cuadros/s");
    Serial.print("Tasa maxima por CPU: ");         Serial.print(fps_max_cpu, 1); Serial.println(" cuadros/s");
    Serial.println("--------------------------");
    Serial.println("Medicion terminada. Escribe cualquier tecla y Enter para repetir.");

    n = 0;
    terminado = true;
  }
}