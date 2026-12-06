#include <driver/i2s.h>

// Parámetros de audio y muestreo
#define SAMPLE_RATE     16000   // 16 kHz (frecuencia estándar óptima para voz)
#define BUFFER_SIZE     512     // Tamaño del buffer DMA

// Definición de pines para el INMP441 (I2S_NUM_0 - Entrada)
#define I2S_MIC_SCK     4
#define I2S_MIC_WS      5
#define I2S_MIC_SD      6

// Definición de pines para el MAX98357A (I2S_NUM_1 - Salida)
#define I2S_AMP_BCK     15
#define I2S_AMP_LRC     16
#define I2S_AMP_DIN     17

void setupI2S() {
  // 1. Configuración del Bus I2S para el Micrófono INMP441 (RX - Maestro Receptor)
  i2s_config_t mic_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT, // El INMP441 transmite en tramas de 32 bits
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = BUFFER_SIZE,
    .use_apll = false,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
  };

  i2s_pin_config_t mic_pins = {
    .bck_io_num = I2S_MIC_SCK,
    .ws_io_num = I2S_MIC_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_MIC_SD
  };

  // 2. Configuración del Bus I2S para el Amplificador MAX98357A (TX - Maestro Transmisor)
  i2s_config_t amp_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = BUFFER_SIZE,
    .use_apll = false,
    .tx_desc_auto_clear = true,
    .fixed_mclk = 0
  };

  i2s_pin_config_t amp_pins = {
    .bck_io_num = I2S_AMP_BCK,
    .ws_io_num = I2S_AMP_LRC,
    .data_out_num = I2S_AMP_DIN,
    .data_in_num = I2S_PIN_NO_CHANGE
  };

  // Instalar y arrancar ambos controladores I2S de forma independiente
  i2s_driver_install(I2S_NUM_0, &mic_config, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &mic_pins);

  i2s_driver_install(I2S_NUM_1, &amp_config, 0, NULL);
  i2s_set_pin(I2S_NUM_1, &amp_pins);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("Iniciando sistema de captura y reproducción directa (Etapa 1)...");
  setupI2S();
}

void loop() {
  int32_t sample = 0;
  size_t bytesRead = 0;
  size_t bytesWritten = 0;

  // Leer la muestra de audio directamente desde el micrófono INMP441
  i2s_read(I2S_NUM_0, &sample, sizeof(sample), &bytesRead, portMAX_DELAY);

  if (bytesRead > 0) {
    // Enviar la muestra obtenida sin alteraciones hacia el amplificador MAX98357A
    i2s_write(I2S_NUM_1, &sample, sizeof(sample), &bytesWritten, portMAX_DELAY);
  }
}