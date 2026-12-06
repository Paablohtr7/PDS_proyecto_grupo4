#include "AudioTools.h"

AudioInfo info(16000, 1, 16); // 16 kHz, Mono, 16 bits

SineWaveGenerator<int16_t> sineWave(440); // Tono de 440 Hz
GeneratedSoundStream<int16_t> soundStream(sineWave);
I2SStream outStream;
StreamCopy copier(outStream, soundStream);

void setup() {
  Serial.begin(115200);
  AudioLogger::instance().begin(Serial, AudioLogger::Info);

  auto config = outStream.defaultConfig(TX_MODE);
  config.setAudioInfo(info); // Método actualizado
  
  config.pin_bck = 15;  // BCLK
  config.pin_ws = 16;   // LRC
  config.pin_data = 17; // DIN

  outStream.begin(config);

  sineWave.begin(info, 440);
  soundStream.begin(info);

  Serial.println("Prueba de parlante iniciada: Reproduciendo tono de 440 Hz...");
}

void loop() {
  copier.copy();
}