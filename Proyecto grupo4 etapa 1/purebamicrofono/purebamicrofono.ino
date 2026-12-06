#include "AudioTools.h"

const int sample_rate = 16000;
const int channels = 1;

I2SStream inStream;

void setup() {
  Serial.begin(115200);
  while(!Serial); // Espera a que se abra el monitor serie

  // Configuración de la entrada I2S para el INMP441
  auto config = inStream.defaultConfig(RX_MODE);
  config.sample_rate = sample_rate;
  config.channels = channels;
  config.bits_per_sample = 16;
  
  // ¡Ajusta estos pines según tu conexionado físico en la ESP32-S3!
  config.pin_bck = 4;   // Bit Clock (SCK)
  config.pin_ws = 5;    // Word Select (WS / LRC)
  config.pin_data = 6;  // Serial Data (SD)

  inStream.begin(config);
  Serial.println("Iniciando lectura cruda del INMP441...");
}

void loop() {
  int16_t sample = 0;
  
  // Leer los bytes de la muestra de audio digital
  size_t bytesRead = inStream.readBytes((uint8_t*)&sample, sizeof(sample));
  
  if (bytesRead > 0) {
    // Contador para submuestrear y no saturar el puerto serie
    static int counter = 0;
    if (counter++ % 100 == 0) {
      // Imprime el valor en crudo (signed 16-bit PCM)
      Serial.println(sample);
    }
  }
}