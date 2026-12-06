#include <Arduino.h>
#include <Wire.h>
#include "driver/i2s_std.h"
#include "dsp_filtros.h"
#include "medidas.h"

#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "Este sketch requiere el core esp32 de Espressif version 3.0.0 o superior (driver I2S nuevo)."
#endif

// Pines
#define PIN_BCLK   4
#define PIN_WS     5
#define PIN_DIN    6     // SD del INMP441
#define PIN_DOUT   7     // DIN del MAX98357A
#define PIN_SDA    8
#define PIN_SCL    9
#define ADS_ADDR   0x48

// Parámetros de audio
#define BLOCK        64        // frames por bloque = 4 ms a 16 kHz
#define FFT_N        512       // resolución espectral = Fs/N = 31.25 Hz
#define RING         1024      // potencia de 2
#define STAT_N       8000      // ventana de RMS = 0.5 s
#define SWEEP_F0     100.0f    // barrido continuo (fuente W)
#define SWEEP_F1     7500.0f
#define SWEEP_T      12.0f     // segundos por barrido

enum Modo { M_BYPASS = 0, M_FIR, M_BUT, M_CHE };
enum Fuente { S_MIC = 0, S_TONO, S_BARRIDO };
static const char *NOMBRE_MODO[] = {"BYPASS", "FIR", "IIR_BUT", "IIR_CHE"};

// Etado compartido (loop <-> audio)
static volatile uint8_t  g_modo = M_FIR;
static volatile uint8_t  g_fuente = S_MIC;
static volatile float    g_toneHz = 1000.f;
static volatile float    g_vol = 0.25f;
static volatile bool     g_volPot = false;
static volatile float    g_micGain = 8.f;
static volatile uint32_t g_wr = 0;
static float g_ringIn[RING], g_ringOut[RING];
static volatile float g_rmsIn = 0, g_rmsOut = 0;
static volatile bool  g_statNuevo = false;
static volatile float g_loadAvg = 0, g_loadMax = 0;

static Banco g_live;     // filtros del lazo de audio (corren los tres siempre => conmutar sin clics)
static Banco g_meas;     // filtros para las mediciones del loop() (estado independiente)
static Fft<FFT_N> g_fft;

static i2s_chan_handle_t g_tx = nullptr, g_rx = nullptr;
static bool g_adsOk = false;

// I2S
static bool i2sInit() {
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  cc.dma_desc_num = 4;
  cc.dma_frame_num = BLOCK;
  cc.auto_clear = true;                       // si hay subdesborde, el parlante recibe silencio
  if (i2s_new_channel(&cc, &g_tx, &g_rx) != ESP_OK) return false;

  i2s_std_config_t sc = {
    .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(FS_HZ),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
      .mclk = I2S_GPIO_UNUSED,
      .bclk = (gpio_num_t)PIN_BCLK,
      .ws   = (gpio_num_t)PIN_WS,
      .dout = (gpio_num_t)PIN_DOUT,
      .din  = (gpio_num_t)PIN_DIN,
      .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
    },
  };
  if (i2s_channel_init_std_mode(g_tx, &sc) != ESP_OK) return false;
  if (i2s_channel_init_std_mode(g_rx, &sc) != ESP_OK) return false;
  if (i2s_channel_enable(g_tx) != ESP_OK) return false;
  if (i2s_channel_enable(g_rx) != ESP_OK) return false;
  return true;
}

// Lazo de audio (núcleo 0, prioridad alta)
static void audioTask(void *) {
  static int32_t rx[BLOCK * 2], tx[BLOCK * 2];
  float ph = 0.f, phSw = 0.f, fSw = SWEEP_F0;
  const float rSw = powf(SWEEP_F1 / SWEEP_F0, 1.f / (SWEEP_T * FS_HZ));   // Razón por muestra del barrido log
  float dcX = 0.f, dcY = 0.f;
  double sIn = 0, sOut = 0; int cnt = 0;
  float loadEma = 0.f;

  for (;;) {
    size_t nb = 0;
    if (i2s_channel_read(g_rx, rx, sizeof(rx), &nb, portMAX_DELAY) != ESP_OK) continue;
    const int frames = nb / (2 * sizeof(int32_t));
    const uint32_t t0 = micros();
    const uint8_t modo = g_modo, fuente = g_fuente;
    const float vol = g_vol, mg = g_micGain, wTone = 2.f * (float)M_PI * g_toneHz / FS_HZ;

    for (int i = 0; i < frames; i++) {
      float x;
      if (fuente == S_MIC) {                                   // INMP441: dato de 24 bits justificado a la izquierda
        float m = (float)rx[2 * i] * (1.f / 2147483648.f) * mg;
        dcY = m - dcX + 0.995f * dcY; dcX = m;                 // bloqueador de DC (fc ~ 13 Hz); el INMP441 tiene offset
        x = dcY;
      } else if (fuente == S_TONO) {
        x = 0.5f * sinf(ph); ph += wTone; if (ph > 2.f * (float)M_PI) ph -= 2.f * (float)M_PI;
      } else {
        x = 0.5f * sinf(phSw);
        phSw += 2.f * (float)M_PI * fSw / FS_HZ; if (phSw > 2.f * (float)M_PI) phSw -= 2.f * (float)M_PI;
        fSw *= rSw; if (fSw > SWEEP_F1) fSw = SWEEP_F0;
      }

      const float yf = g_live.fir.process(x);                  // los tres filtros procesan siempre la misma entrada
      const float yb = g_live.but.process(x);
      const float yc = g_live.che.process(x);
      const float y = (modo == M_FIR) ? yf : (modo == M_BUT) ? yb : (modo == M_CHE) ? yc : x;

      float o = y * vol; if (o > 0.99f) o = 0.99f; else if (o < -0.99f) o = -0.99f;
      const int32_t s = (int32_t)(o * 2147483647.f);
      tx[2 * i] = s; tx[2 * i + 1] = s;                        // mono -> ambos canales

      const uint32_t w = g_wr & (RING - 1);
      g_ringIn[w] = x; g_ringOut[w] = y; g_wr = g_wr + 1;
      sIn += (double)x * x; sOut += (double)y * y;
      if (++cnt >= STAT_N) {
        g_rmsIn = sqrtf((float)(sIn / cnt)); g_rmsOut = sqrtf((float)(sOut / cnt));
        g_statNuevo = true; sIn = sOut = 0; cnt = 0;
      }
    }

    const float us = (float)(micros() - t0);                   // carga de CPU del bloque
    const float load = us / (frames * 1e6f / FS_HZ) * 100.f;
    loadEma += 0.02f * (load - loadEma);
    g_loadAvg = loadEma; if (load > g_loadMax) g_loadMax = load;

    size_t nw = 0;
    i2s_channel_write(g_tx, tx, frames * 2 * sizeof(int32_t), &nw, portMAX_DELAY);
  }
}

// ADS1115 (I2C, sin librería)
static bool adsWrite(uint8_t reg, uint16_t v) {
  Wire.beginTransmission(ADS_ADDR); Wire.write(reg); Wire.write(v >> 8); Wire.write(v & 0xFF);
  return Wire.endTransmission() == 0;
}
static bool adsRead(uint8_t reg, int16_t &v) {
  Wire.beginTransmission(ADS_ADDR); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)ADS_ADDR, (uint8_t)2) != 2) return false;
  v = (int16_t)((Wire.read() << 8) | Wire.read());
  return true;
}
static bool adsInit() {
  Wire.begin(PIN_SDA, PIN_SCL); Wire.setClock(400000);
  // 0x4283: AIN0 vs GND, PGA +-4.096 V, conversión continua, 128 SPS, comparador desactivado
  return adsWrite(0x01, 0x4283);
}

// Utilidades de espectro
static float g_x[FFT_N], g_re[FFT_N], g_im[FFT_N], g_dbIn[FFT_N / 2 + 1], g_dbOut[FFT_N / 2 + 1];

static void espectroActual() {                                 // últimas FFT_N muestras de entrada y salida
  const uint32_t w = g_wr;
  for (int i = 0; i < FFT_N; i++) g_x[i] = g_ringIn[(w - FFT_N + i) & (RING - 1)];
  g_fft.magnitudeDb(g_x, g_dbIn, g_re, g_im);
  for (int i = 0; i < FFT_N; i++) g_x[i] = g_ringOut[(w - FFT_N + i) & (RING - 1)];
  g_fft.magnitudeDb(g_x, g_dbOut, g_re, g_im);
}
static int binPico(const float *db) {                          // bin del máximo (se ignoran DC y los 2 primeros bins)
  int k = 2; for (int i = 3; i < FFT_N / 2; i++) if (db[i] > db[k]) k = i;
  return k;
}
static float frecuenciaPico(const float *db, int k) {          // interpolación parabólica (en dB)
  float a = db[k - 1], b = db[k], c = db[k + 1], den = a - 2 * b + c;
  float d = (fabsf(den) > 1e-9f) ? 0.5f * (a - c) / den : 0.f;
  return (k + d) * (float)FS_HZ / FFT_N;
}

static void emitSerial(const char *l) { Serial.println(l); }
static uint32_t microsFn() { return micros(); }
static void tickYield() { vTaskDelay(1); }

// Comandos
static void ayuda() {
  Serial.printf("\nINFO,Fs=%d Hz,FFT N=%d (df=%.2f Hz),FIR %d coef (retardo de grupo %.1f muestras = %.2f ms),"
                "IIR Butterworth orden %d (%d secciones),IIR Chebyshev I orden %d (%d secciones)\n",
                FS_HZ, FFT_N, (float)FS_HZ / FFT_N, FIR_NTAPS, (FIR_NTAPS - 1) / 2.f, (FIR_NTAPS - 1) / 2.f * 1000.f / FS_HZ,
                BUT_ORDER, BUT_NSEC, CHE_ORDER, CHE_NSEC);
  Serial.printf("INFO,Espec: pasa-bajos fp=%d Hz fst=%d Hz Ap=%.1f dB As=%.1f dB | ADS1115 %s\n",
                SPEC_FP_HZ, SPEC_FST_HZ, SPEC_AP_DB, SPEC_AS_DB, g_adsOk ? "detectado" : "NO detectado (volumen fijo)");
  Serial.println("Comandos: b f i c | M T<Hz> W | v<0..1> V g<x> | m a x | s h p | ?");
}

static void comando(char *ln) {
  const char c = ln[0]; const float arg = atof(ln + 1);
  switch (c) {
    case 'b': g_modo = M_BYPASS; break;
    case 'f': g_modo = M_FIR; break;
    case 'i': g_modo = M_BUT; break;
    case 'c': g_modo = M_CHE; break;
    case 'M': g_fuente = S_MIC; break;
    case 'T': if (arg >= 20.f && arg < FS_HZ / 2) g_toneHz = arg; g_fuente = S_TONO; break;
    case 'W': g_fuente = S_BARRIDO; break;
    case 'v': g_volPot = false; g_vol = constrain(arg, 0.f, 1.f); break;
    case 'V': g_volPot = g_adsOk; break;
    case 'g': if (arg > 0.f) g_micGain = arg; break;
    case 'x': {
      espectroActual();
      for (int k = 0; k <= FFT_N / 2; k++) Serial.printf("SPEC,%d,%.2f,%.2f,%.2f\n", k, k * (float)FS_HZ / FFT_N, g_dbIn[k], g_dbOut[k]);
      break; }
    case 's': Serial.println("SWEEP_START"); medirBarrido(g_meas, 50, 7950, 50, emitSerial, tickYield); Serial.println("SWEEP_END"); break;
    case 'h': Serial.println("IMP_START"); medirImpulso(g_meas, 400, emitSerial); Serial.println("IMP_END"); break;
    case 'p': {
      medirCosto(g_meas, microsFn, emitSerial);
      Serial.printf("LOAD,%s,%.2f,%.2f\n", NOMBRE_MODO[g_modo], (float)g_loadAvg, (float)g_loadMax);
      g_loadMax = 0; break; }
    case '?': ayuda(); break;
    default: break;
  }
}

// Setup / loop
void setup() {
  Serial.begin(115200);
  uint32_t t = millis(); while (!Serial && millis() - t < 2000) delay(10);
  g_live.init(); g_meas.init(); g_fft.init();
  g_adsOk = adsInit();
  if (g_adsOk) g_volPot = true;
  if (!i2sInit()) { Serial.println("ERROR: no se pudo inicializar I2S (revise pines/core >= 3.0)"); while (true) delay(1000); }
  xTaskCreatePinnedToCore(audioTask, "audio", 8192, nullptr, configMAX_PRIORITIES - 2, nullptr, 0);
  ayuda();
}

void loop() {
  static char buf[32]; static uint8_t n = 0;
  static bool monRms = false, monSpec = false;
  static uint32_t tAds = 0, tSpec = 0;

  while (Serial.available()) {                                 // línea de comando
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (n) { buf[n] = 0;
        if (buf[0] == 'm') monRms = !monRms;
        else if (buf[0] == 'a') monSpec = !monSpec;
        else comando(buf);
        n = 0; }
    } else if (n < sizeof(buf) - 1) buf[n++] = ch;
  }

  if (g_volPot && millis() - tAds > 50) {                      // potenciómetro -> volumen (con suavizado)
    tAds = millis(); int16_t raw;
    if (adsRead(0x00, raw)) {
      float u = constrain(raw / 26400.f, 0.f, 1.f);            // 3.3 V a fondo de escala del potenciómetro
      g_vol = g_vol + 0.3f * (u - g_vol);
    }
  }

  if (monRms && g_statNuevo) {                                 // nivel, atenuación y frecuencia del pico (cada 0.5 s)
    g_statNuevo = false; espectroActual();
    const float rin = g_rmsIn, rout = g_rmsOut;
    const int kp = binPico(g_dbIn);                            // ganancia "de tono": salida/entrada en el bin del pico (inmune al ruido de fondo)
    Serial.printf("RMS,%s,%.1f,%.2f,%.2f,%.2f,%.2f,%.1f\n", NOMBRE_MODO[g_modo], frecuenciaPico(g_dbIn, kp),
                  20 * log10f(rin + 1e-9f), 20 * log10f(rout + 1e-9f), 20 * log10f((rout + 1e-9f) / (rin + 1e-9f)),
                  g_dbOut[kp] - g_dbIn[kp], (float)g_loadAvg);
  }

  if (monSpec && millis() - tSpec > 300) {                     // Serial Plotter: dos trazas (Entrada, Salida), bins 0..4 kHz
    tSpec = millis(); espectroActual();
    for (int k = 0; k < FFT_N / 4; k++)
      Serial.printf("Entrada:%.1f,Salida:%.1f\n", fmaxf(g_dbIn[k], -90.f), fmaxf(g_dbOut[k], -90.f));
  }
  delay(2);
}
