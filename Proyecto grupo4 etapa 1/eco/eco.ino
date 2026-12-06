#include "AudioTools.h"

const int sample_rate = 44000; // 16 kHz
const int channels = 1;        // Mono
const int duration_seconds = 3; // Duración de la grabación en segundos
const int total_samples = sample_rate * duration_seconds;

// Búfer en RAM para almacenar el audio grabado (~96 KB)
int16_t audioBuffer[total_samples]; 

// Parámetros del efecto de eco
const int delay_ms = 250;      // Tiempo de retardo del eco en milisegundos (250 ms)
const int delay_samples = (sample_rate * delay_ms) / 1000; // Muestras de retardo
const float decay = 0.6;       // Atenuación del eco (entre 0.0 y 1.0)

const int buttonPin = 18;      // Pin físico del pulsador (con resistencia pull-up interna)

I2SStream inStream;
I2SStream outStream;

enum State { IDLE, RECORDING, PLAYING };
State currentState = IDLE;

void setup() {
  Serial.begin(115200);
  while(!Serial);
  AudioLogger::instance().begin(Serial, AudioLogger::Info);

  // Configurar el pin del pulsador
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

  Serial.println("Sistema listo. Presiona el botón para grabar 3 segundos con eco.");
}

void loop() {
  // Esperar a que se presione el pulsador (LOW) estando en reposo (IDLE)
  if (digitalRead(buttonPin) == LOW && currentState == IDLE) {
    delay(50); // Antirrebote básico
    if (digitalRead(buttonPin) == LOW) {
      Serial.println("¡Grabando audio...");
      currentState = RECORDING;

      // Capturar muestras del micrófono y guardarlas en el búfer
      for (int i = 0; i < total_samples; i++) {
        int16_t sample = 0;
        while (inStream.readBytes((uint8_t*)&sample, sizeof(sample)) == 0) {
          // Espera activa de datos
        }
        audioBuffer[i] = sample;
      }

      Serial.println("¡Grabación finalizada! Reproduciendo con efecto de eco...");
      currentState = PLAYING;
    }
  }

  // Si está en modo reproducción, vacía el búfer hacia el parlante aplicando el eco
  if (currentState == PLAYING) {
    for (int i = 0; i < total_samples; i++) {
      int16_t dry_sample = audioBuffer[i]; // Muestra original limpia
      
      // Obtener la muestra retrasada para el eco (si ya transcurrieron suficientes muestras)
      int16_t delayed_sample = (i >= delay_samples) ? audioBuffer[i - delay_samples] : 0;

      // Aplicar la ecuación de convolución discreta: y[n] = x[n] + a * x[n-D]
      int32_t output_sample = dry_sample + (int32_t)(delayed_sample * decay);

      // Protección contra saturación (clipping) de 16 bits (-32768 a 32767)
      if (output_sample > 32767)  output_sample = 32767;
      if (output_sample < -32768) output_sample = -32768;

      // Enviar la muestra procesada al parlante
      int16_t final_out = (int16_t)output_sample;
      outStream.write((uint8_t*)&final_out, sizeof(final_out));
    }

    Serial.println("Reproducción terminada. Listo para grabar de nuevo.");
    currentState = IDLE;
    delay(500); // Pausa para evitar activaciones dobles accidentales
  }
}