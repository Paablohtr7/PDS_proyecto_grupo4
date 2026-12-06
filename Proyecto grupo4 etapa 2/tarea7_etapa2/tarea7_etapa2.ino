#include <Arduino.h>
#include "esp_dsp.h"
#include "driver/i2s.h"
#include <math.h>

// --- PINES I2S ---
#define I2S_PORT I2S_NUM_0
#define I2S_WS 5
#define I2S_SCK 4
#define I2S_SD 6

// --- PARÁMETROS DEL SISTEMA ---
#define N_SAMPLES 1024
#define FS 16000
#define BAUD_RATE 921600 // Velocidad máxima
#define UMBRAL_RUIDO 50000.0 

__attribute__((aligned(16))) float wind_hann[N_SAMPLES];
__attribute__((aligned(16))) float y_cf[N_SAMPLES * 2];
int32_t i2s_read_buff[N_SAMPLES];

const String nombres_notas[] = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};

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
  setupI2S();
  dsps_fft2r_init_fc32(NULL, CONFIG_DSP_MAX_FFT_SIZE);
  dsps_wind_hann_f32(wind_hann, N_SAMPLES);
  Serial.println("Iniciando detector de notas... Toca un tono.");
}

String hzANota(float freq) {
  if (freq < 20.0) return "Desconocida";
  int midi = round(12.0 * log2(freq / 440.0)) + 69;
  int indice_nota = midi % 12;
  int octava = (midi / 12) - 1;
  return nombres_notas[indice_nota] + String(octava);
}

void loop() {
  size_t bytes_read = 0;
  i2s_read(I2S_PORT, (void*)i2s_read_buff, sizeof(i2s_read_buff), &bytes_read, portMAX_DELAY);

  for (int i = 0; i < N_SAMPLES; i++) {
    float audio_sample = (float)(i2s_read_buff[i] >> 8);
    y_cf[i * 2 + 0] = audio_sample * wind_hann[i];
    y_cf[i * 2 + 1] = 0;
  }

  dsps_fft2r_fc32(y_cf, N_SAMPLES);
  dsps_bit_rev_fc32(y_cf, N_SAMPLES);
  dsps_cplx2reC_fc32(y_cf, N_SAMPLES);

  float max_magnitud = 0;
  int max_indice = 0;
  int spec_size = N_SAMPLES / 2;

  for (int i = 1; i < spec_size; i++) {
    float mag = sqrt(y_cf[i * 2] * y_cf[i * 2] + y_cf[i * 2 + 1] * y_cf[i * 2 + 1]);
    if (mag > max_magnitud) {
      max_magnitud = mag;
      max_indice = i;
    }
  }

  if (max_magnitud > UMBRAL_RUIDO) {
    float freq_detectada = (float)max_indice * FS / N_SAMPLES;
    
    if(freq_detectada > 80.0) {
        String nota = hzANota(freq_detectada);
        Serial.print("Frecuencia principal: ");
        Serial.print(freq_detectada, 1);
        Serial.print(" Hz | Nota detectada: ");
        Serial.println(nota);
    }
  }
  
  delay(100); 
}