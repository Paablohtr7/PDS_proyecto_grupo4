#include <Arduino.h>
#include "esp_dsp.h"
#include "driver/i2s.h"

// --- PINES I2S (ajústalos a tu protoboard) ---
#define I2S_PORT I2S_NUM_0
#define I2S_WS 5
#define I2S_SCK 4
#define I2S_SD 6

// --- PARÁMETROS DEL SISTEMA ---
#define N_SAMPLES 1024
#define FS 16000
#define BAUD_RATE 921600
#define NUM_FRAMES 100
#define NB 321            // bins 0..320 = 0 a 5000 Hz


__attribute__((aligned(16))) float wind_hann[N_SAMPLES];
__attribute__((aligned(16))) float y_cf[N_SAMPLES * 2];
int32_t i2s_read_buff[N_SAMPLES];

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
  dsps_fft2r_init_fc32(NULL, N_SAMPLES);
  dsps_wind_hann_f32(wind_hann, N_SAMPLES);
}

void procesarYEnviarCuadro() {
  size_t bytes_read = 0;
  i2s_read(I2S_PORT, (void*)i2s_read_buff, sizeof(i2s_read_buff), &bytes_read, portMAX_DELAY);

  for (int i = 0; i < N_SAMPLES; i++) {
    float audio_sample = (float)(i2s_read_buff[i] >> 8);   // 24 bits del INMP441
    y_cf[i * 2 + 0] = audio_sample * wind_hann[i];
    y_cf[i * 2 + 1] = 0;
  }

  dsps_fft2r_fc32(y_cf, N_SAMPLES);
  dsps_bit_rev_fc32(y_cf, N_SAMPLES);

  Serial.print("FRAME,");
  for (int i = 0; i < NB; i++) {
    float mag = sqrtf(y_cf[i * 2] * y_cf[i * 2] + y_cf[i * 2 + 1] * y_cf[i * 2 + 1]);
    Serial.print(mag, 0);
    if (i < NB - 1) Serial.print(",");
  }
  Serial.println();
}

void loop() {
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd == "START") {
      i2s_zero_dma_buffer(I2S_PORT);

      // Descartar buffers viejos / ceros antes de capturar
      size_t br;
      for (int k = 0; k < 10; k++) {
        i2s_read(I2S_PORT, (void*)i2s_read_buff, sizeof(i2s_read_buff), &br, portMAX_DELAY);
      }

      for (int f = 0; f < NUM_FRAMES; f++) {
        procesarYEnviarCuadro();
      }
      Serial.println("END");
    }
  }
}