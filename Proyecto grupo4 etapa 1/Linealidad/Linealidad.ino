#include "AudioTools.h"

const int sample_rate = 44000; // Frecuencia de muestreo (16 kHz)
const int channels = 1;        // Mono

// Clase generadora que secuencia los tonos y silencios por tiempo
class SequenceToneGenerator : public SoundGenerator<int16_t> {
  public:
    SequenceToneGenerator(int sr) {
      sample_rate = sr;
      sample_counter = 0;
      
      // Cálculo de muestras para cada bloque de tiempo
      dur_440_1    = sample_rate * 4.0; // 4 segundos a 440Hz
      silence_1    = sample_rate * 1.0; // 1 segundo de silencio
      dur_2000     = sample_rate * 4.0; // 4 segundos a 2000Hz
      silence_2    = sample_rate * 1.0; // 1 segundo de silencio
      dur_mixed    = sample_rate * 4.0; // 4 segundos de ambas frecuencias (Superposición)
      silence_3    = sample_rate * 1.0; // 1 segundo de silencio
      
      total_cycle  = dur_440_1 + silence_1 + dur_2000 + silence_2 + dur_mixed + silence_3;
      
      // Inicialización de fases y incrementos angulares
      angle1 = 0.0;
      angle2 = 0.0;
      inc1 = 2.0 * PI * 440.0 / sample_rate;
      inc2 = 2.0 * PI * 2000.0 / sample_rate;
    }

    virtual int16_t readSample() override {
      long t = sample_counter % total_cycle;
      int16_t val = 0;

      // 1. Tono de 440 Hz (4 segundos)
      if (t < dur_440_1) {
        val = (int16_t)(8000 * sin(angle1));
        angle1 += inc1;
        if (angle1 > 2.0 * PI) angle1 -= 2.0 * PI;
      }
      // 2. Silencio (1 segundo)
      else if (t < (dur_440_1 + silence_1)) {
        val = 0;
        angle1 = 0; angle2 = 0;
      }
      // 3. Tono de 2000 Hz (4 segundos)
      else if (t < (dur_440_1 + silence_1 + dur_2000)) {
        val = (int16_t)(8000 * sin(angle2));
        angle2 += inc2;
        if (angle2 > 2.0 * PI) angle2 -= 2.0 * PI;
      }
      // 4. Silencio (1 segundo)
      else if (t < (dur_440_1 + silence_1 + dur_2000 + silence_2)) {
        val = 0;
        angle1 = 0; angle2 = 0;
      }
      // 5. Ambas frecuencias juntas: 440 Hz + 2000 Hz (4 segundos - Superposición / Linealidad)
      else if (t < (dur_440_1 + silence_1 + dur_2000 + silence_2 + dur_mixed)) {
        float sample1 = 4000 * sin(angle1);
        float sample2 = 4000 * sin(angle2);
        val = (int16_t)(sample1 + sample2); // Suma de señales (Aditividad)
        
        angle1 += inc1;
        if (angle1 > 2.0 * PI) angle1 -= 2.0 * PI;
        
        angle2 += inc2;
        if (angle2 > 2.0 * PI) angle2 -= 2.0 * PI;
      }
      // 6. Silencio final de ciclo (1 segundo)
      else {
        val = 0;
        angle1 = 0; angle2 = 0;
      }

      sample_counter++;
      return val;
    }

  protected:
    long sample_rate;
    long sample_counter;
    long dur_440_1, silence_1, dur_2000, silence_2, dur_mixed, silence_3, total_cycle;
    float angle1, angle2, inc1, inc2;
};

AudioInfo info(16000, 1, 16);
SequenceToneGenerator toneGen(16000);
GeneratedSoundStream<int16_t> soundStream(toneGen);
I2SStream outStream;
StreamCopy copier(outStream, soundStream);

void setup() {
  Serial.begin(115200);
  AudioLogger::instance().begin(Serial, AudioLogger::Info);

  // Configuración de la salida I2S hacia el amplificador MAX98357A
  auto config = outStream.defaultConfig(TX_MODE);
  config.setAudioInfo(info);
  
  // ¡Ajusta estos pines según tu conexionado físico en la ESP32-S3!
  config.pin_bck = 15;  // BCLK
  config.pin_ws = 16;   // LRC
  config.pin_data = 17; // DIN

  outStream.begin(config);
  soundStream.begin(info);

  Serial.println("Secuencia iniciada: 440Hz -> Silencio -> 2000Hz -> Silencio -> Mezcla (440+2000Hz)");
}

void loop() {
  // Transfiere la secuencia generada hacia el parlante de forma continua
  copier.copy();
}