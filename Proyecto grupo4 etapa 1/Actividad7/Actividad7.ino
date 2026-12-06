#include "AudioTools.h"
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

Adafruit_ADS1115 ads; // Instancia para el conversor A/D ADS1115

const int sample_rate = 16000;
const int channels = 1;

I2SStream inStream;
I2SStream outStream;

// Variable global para la ganancia actual (actualizada por el ADS1115)
float current_gain = 1.0; 
int update_counter = 0;

void setup() {
  Serial.begin(115200);
  while(!Serial);
  AudioLogger::instance().begin(Serial, AudioLogger::Info);

  // 1. Inicializar bus I2C y el ADS1115
  // Nota: En muchas placas ESP32-S3 los pines I2C por defecto son SDA = 8, SCL = 9 (ajusta si usas otros)
  Wire.begin(); 
  if (!ads.begin()) {
    Serial.println("¡No se pudo encontrar el ADS1115! Revisa las conexiones I2C.");
    while (1);
  }
  ads.setGain(GAIN_ONE); // Rango de +/- 4.096V (ideal para potenciómetro a 3.3V)
  Serial.println("ADS1115 inicializado correctamente.");

  // 2. Configuración de la entrada I2S (Micrófono INMP441)
  auto configIn = inStream.defaultConfig(RX_MODE);
  configIn.sample_rate = sample_rate;
  configIn.channels = channels;
  configIn.bits_per_sample = 16;
  configIn.pin_bck = 4;   
  configIn.pin_ws = 5;    
  configIn.pin_data = 6;  
  inStream.begin(configIn);

  // 3. Configuración de la salida I2S (Amplificador MAX98357A)
  auto configOut = outStream.defaultConfig(TX_MODE);
  configOut.sample_rate = sample_rate;
  configOut.channels = channels;
  configOut.bits_per_sample = 16;
  configOut.pin_bck = 15;  
  configOut.pin_ws = 16;   
  configOut.pin_data = 17; 
  outStream.begin(configOut);

  Serial.println("Sistema iniciado: Control de ganancia en vivo con ADS1115.");
}

void loop() {
  int16_t input_sample = 0;
  size_t bytesRead = inStream.readBytes((uint8_t*)&input_sample, sizeof(input_sample));

  if (bytesRead > 0) {
    // Leer el ADS1115 cada 500 muestras para no saturar el bus I2C ni bloquear el audio
    update_counter++;
    if (update_counter >= 500) {
      update_counter = 0;
      
      // Leer el canal AIN0 del ADS1115 (conectado al cursor del potenciómetro)
      int16_t adc_value = ads.readADC_SingleEnded(0); 
      
      // Mapear el valor del ADC (0 a 26400 aprox. a 3.3V) a un factor de ganancia (0.0 a 2.5)
      current_gain = (float)adc_value / 10500.0; 
      if (current_gain < 0.0) current_gain = 0.0;
      if (current_gain > 3.0) current_gain = 3.0; // Límite máximo de seguridad
    }

    // Aplicar la ganancia en tiempo real a la muestra de audio
    int32_t processed_sample = (int32_t)(input_sample * current_gain);

    // Protección contra saturación (clipping) de 16 bits (-32768 a 32767)
    if (processed_sample > 32767)  processed_sample = 32767;
    if (processed_sample < -32768) processed_sample = -32768;

    // Enviar la muestra procesada al parlante
    int16_t final_out = (int16_t)processed_sample;
    outStream.write((uint8_t*)&final_out, sizeof(final_out));
  }
}