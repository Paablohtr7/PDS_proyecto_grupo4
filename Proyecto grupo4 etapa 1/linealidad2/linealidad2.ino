#include "AudioTools.h"

const int sample_rate = 16000; // Frecuencia de muestreo (16 kHz)
const int channels = 1;        // Mono

// Clase generadora con frecuencia fija y amplitud controlable por parámetro
class AdjustableToneGenerator : public SoundGenerator<int16_t> {
  public:
    AdjustableToneGenerator(float freq, float initial_amplitude) {
      frequency = freq;
      amplitude = initial_amplitude; // Parámetro inicial de amplitud (0 a 32767)
      phase = 0.0;
      inc = 2.0 * PI * frequency / sample_rate;
    }

    // Método para cambiar la amplitud en tiempo real desde cualquier parte del código
    void setAmplitude(float new_amplitude) {
      if (new_amplitude < 0) new_amplitude = 0;
      if (new_amplitude > 32767) new_amplitude = 32767; // Límite seguro de 16 bits
      amplitude = new_amplitude;
    }

    virtual int16_t readSample() override {
      int16_t val = (int16_t)(amplitude * sin(phase));
      phase += inc;
      if (phase > 2.0 * PI) {
        phase -= 2.0 * PI;
      }
      return val;
    }

  protected:
    float frequency;
    float amplitude;
    float phase;
    float inc;
};

// Instanciamos el generador: Frecuencia de 440 Hz y amplitud inicial de 3000
AdjustableToneGenerator toneGen(440.0, 32000.0);
GeneratedSoundStream<int16_t> soundStream(toneGen);
I2SStream outStream;
StreamCopy copier(outStream, soundStream);

void setup() {
  Serial.begin(115200);
  AudioLogger::instance().begin(Serial, AudioLogger::Info);

  // Configuración de la salida I2S hacia el amplificador MAX98357A
  auto config = outStream.defaultConfig(TX_MODE);
  config.sample_rate = sample_rate;
  config.channels = channels;
  config.bits_per_sample = 16;
  
  // ¡Ajusta estos pines según tu conexionado físico en la ESP32-S3!
  config.pin_bck = 15;  // BCLK
  config.pin_ws = 16;   // LRC
  config.pin_data = 17; // DIN

  outStream.begin(config);
  soundStream.begin();

  Serial.println("Generador iniciado: Tono fijo de 440Hz con amplitud controlable.");
}

void loop() {
  // Ejemplo de cómo controlar la amplitud por parámetro en tiempo real:
  // Puedes cambiar este valor directamente o vincularlo a la lectura de un potenciómetro (ADS1115).
  
  // toneGen.setAmplitude(1500); // Cambia el volumen dinámicamente si lo deseas

  copier.copy();
}