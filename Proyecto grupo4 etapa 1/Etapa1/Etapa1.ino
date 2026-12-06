#include "AudioTools.h"

const int sample_rate = 10000; // 16 kHz
const int channels = 1;        // Mono
const int duration_seconds = 10; // Duración de la grabación en segundos
const int total_samples = sample_rate * duration_seconds;

// Búfer en RAM para almacenar los segundos de audio (aprox. 96 KB)
int16_t audioBuffer[total_samples]; 

const int buttonPin = 18; // Pin físico donde conectaste el pulsador

I2SStream inStream;
I2SStream outStream;

enum State { IDLE, RECORDING, PLAYING };
State currentState = IDLE;

void setup() {
  Serial.begin(115200);
  while(!Serial);
  AudioLogger::instance().begin(Serial, AudioLogger::Info);

  // Configurar el pin del pulsador con resistencia pull-up interna
  pinMode(buttonPin, INPUT_PULLUP);

  // 1. Configuración de la entrada I2S (Micrófono INMP441)
  auto configIn = inStream.defaultConfig(RX_MODE);
  configIn.sample_rate = sample_rate;
  configIn.channels = channels;
  configIn.bits_per_sample = 16;
  configIn.pin_bck = 4;   
  configIn.pin_ws = 5;    
  configIn.pin_data = 6;  
  inStream.begin(configIn);

  // 2. Configuración de la salida I2S (Amplificador MAX98357A)
  auto configOut = outStream.defaultConfig(TX_MODE);
  configOut.sample_rate = sample_rate;
  configOut.channels = channels;
  configOut.bits_per_sample = 16;
  configOut.pin_bck = 15;  
  configOut.pin_ws = 16;   
  configOut.pin_data = 17; 
  outStream.begin(configOut);

  Serial.println("Sistema listo. Presiona el botón para grabar 3 segundos.");
}

void loop() {
  // Esperar a que se presione el pulsador (lee LOW) estando en reposo (IDLE)
  if (digitalRead(buttonPin) == LOW && currentState == IDLE) {
    delay(50); // Antirrebote básico
    if (digitalRead(buttonPin) == LOW) {
      Serial.println("¡Grabando audio...");
      currentState = RECORDING;

      // Capturar muestras del micrófono y guardarlas en el búfer
      for (int i = 0; i < total_samples; i++) {
        int16_t sample = 0;
        // Leer hasta conseguir una muestra válida
        while (inStream.readBytes((uint8_t*)&sample, sizeof(sample)) == 0) {
          // Espera activa de datos
        }
        audioBuffer[i] = sample;
      }

      Serial.println("¡Grabación finalizada! Reproduciendo por el parlante...");
      currentState = PLAYING;
    }
  }

  // Si está en modo reproducción, vacía el búfer hacia el parlante una vez
  if (currentState == PLAYING) {
    for (int i = 0; i < total_samples; i++) {
      outStream.write((uint8_t*)&audioBuffer[i], sizeof(audioBuffer[i]));
    }
    Serial.println("Reproducción terminada. Listo para grabar de nuevo.");
    currentState = IDLE;
    delay(500); // Pausa para evitar activaciones dobles accidentales
  }
}