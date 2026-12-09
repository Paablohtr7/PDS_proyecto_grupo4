================================================================================
PROYECTO PDS - GRUPO 4 (ESP32-S3 + MATLAB)
543 728 - Procesamiento Digital de Señales (Universidad de Concepción)
Adquisición de Audio I2S, Análisis Espectral (FFT/STFT) y Filtrado Digital FIR/IIR
================================================================================

1. TÍTULO Y RESUMEN GENERAL DEL PROYECTO
--------------------------------------------------------------------------------
Proyecto de la asignatura 543 728 - Procesamiento Digital de Señales (Depto. de
Ingeniería Eléctrica, Universidad de Concepción), implementado sobre placas de
desarrollo ESP32-S3 con micrófono digital I2S (INMP441), amplificador
I2S (MAX98357A) y potenciómetro vía ADC externo I2C (ADS1115), acompañado de
scripts en MATLAB para análisis espectral, diseño de filtros y validación
experimental.

El proyecto evoluciona en tres etapas progresivas:
  - Etapa 1: Pruebas de hardware I2S/I2C, captura y reproducción de audio en RAM
             y tiempo real, efecto de eco discreto, pruebas de linealidad y
             control de ganancia con ADS1115.
  - Etapa 2: Análisis espectral embebido en el ESP32-S3 mediante la librería
             esp-dsp (FFT de 1024 puntos, comparación de ventanas, espectrogramas
             STFT con y sin solapamiento, detección de notas musicales y medición
             de carga de CPU) con recepción, graficación y validación en MATLAB.
  - Etapa 3: Diseño en MATLAB de filtros digitales pasa-bajos (FIR por ventana
             de Hamming, IIR Butterworth e IIR Chebyshev Tipo I), exportación de
             coeficientes a C (filtros_coef.h), ejecución en tiempo real en
             ESP32-S3 (núcleo 0 dedicado, conmutación de filtros con estados conservados e
             instrumentación serial integrada) y validación en MATLAB frente a
             las respuestas teóricas (más banco de pruebas C++ en PC).


2. ARQUITECTURA Y ESTRUCTURA DE CARPETAS
--------------------------------------------------------------------------------
Repositorio: https://github.com/Paablohtr7/PDS_proyecto_grupo4

Estructura de referencia del directorio raíz (PDS_proyecto_grupo4-main/):

PDS_proyecto_grupo4-main/
├── README.txt
├── Proyecto grupo4 etapa 1/
│   ├── purebamicrofono/purebamicrofono.ino   Lectura cruda INMP441 por Serial
│   ├── PruebaParalante/PruebaParalante.ino   Tono 440 Hz hacia MAX98357A
│   ├── sketch_oct12d/sketch_oct12d.ino       Passthrough directo (<driver/i2s.h>)
│   ├── Etapa1/Etapa1.ino                     Grabación en RAM y reproducción (botón)
│   ├── eco/eco.ino                           Grabación y reproducción con eco
│   ├── Linealidad/Linealidad.ino             Secuencia 440 Hz, 2000 Hz y suma
│   ├── linealidad2/linealidad2.ino           Tono 440 Hz con amplitud ajustable
│   └── Actividad7/Actividad7.ino             Ganancia en vivo con ADS1115
│
├── Proyecto grupo4 etapa 2/
│   ├── Actividad1/Actividad1.ino             Tarea 1: FFT de bloque por botón
│   ├── Act1t2_PDS.m                          Tarea 1: Validación FFT vs MATLAB
│   ├── Actividad3/Actividad3.ino             Tarea 3: Analizador de espectro continuo
│   ├── Act3t2_PDS.m                          Tarea 3: Visualización en tiempo real
│   ├── Actividad4/Actividad4.ino             Tarea 4: Rect vs Hann vs Hamming
│   ├── Act4t2_PDS.m                          Tarea 4: ENBW, fuga y error L2
│   ├── Actividad5/Actividad5.ino             Tarea 5: STFT binaria (75% solape)
│   ├── Act5t2_PDS.m                          Tarea 5: Escala Do5-Do6 y espectrograma
│   ├── etqpa2_tarea6INO/etqpa2_tarea6INO.ino Tarea 6: STFT por comando START
│   ├── tarea6_etapa2.m                       Tarea 6: Disparo y espectrograma
│   ├── tarea7_etapa2/tarea7_etapa2.ino       Tarea 7: Detector de notas musicales
│   └── etapa2_tarea8/etapa2_tarea8.ino       Tarea 8: Medición de desempeño/CPU
│
└── Proyecto grupo4 etapa 3/
    ├── etapa3_diseno_filtros.m               Diseño FIR/IIR, simulación y exportación
    ├── etapa3_validacion_medidas.m           Validación de logs del ESP32-S3
    ├── etapa3_filtros_dsp/
    │   ├── etapa3_filtros_dsp.ino            Firmware tiempo real (ESP32-S3, core >=3.0)
    │   ├── dsp_filtros.h                     Plantillas C++: FirFilter, SosFilter, Fft
    │   ├── filtros_coef.h                    Coeficientes exportados (FIR, BUT, CHE)
    │   └── medidas.h                         Rutinas portables IMP, SWEEP y BENCH
    └── test/
        ├── host_test.cpp                     Prueba offline en PC del núcleo DSP
        ├── salida_host.txt                   Salida capturada de host_test
        └── stubs/                            Stubs mínimos para compilar en PC
            ├── Arduino.h
            ├── Wire.h
            └── driver/i2s_std.h

Nota: El árbol anterior describe la organización prevista para la entrega. Si los
archivos .ino están sueltos al descomprimir una etapa, crear una carpeta con el
mismo nombre de cada sketch (sin la extensión .ino). En la Etapa 3, mantener los
archivos .h junto a etapa3_filtros_dsp.ino.
Los archivos tools/gen_coef_python.py y test/verif.py son herramientas auxiliares
y no son necesarios para el flujo principal basado en MATLAB.

Asociación entre tareas de la pauta del curso y archivos del repositorio:

  Etapa 1 (Configuración del setup y sistemas lineales):
    - Tarea 1 (Montaje INMP441 + MAX98357A):
        Pruebas individuales en purebamicrofono.ino y PruebaParalante.ino.
    - Tarea 2 (Entrada/salida I2S y loopback):
        sketch_oct12d.ino (loopback directo) y Etapa1.ino (grabación/reproducción).
    - Tarea 3 (Muestreo y aliasing) y Tarea 4 (Respuesta al impulso h[n]):
        No existen archivos ni scripts (.m o .ino) incluidos en la carpeta
        Proyecto grupo4 etapa 1/ para estas dos tareas (las demostraciones se documentan
        en el video y el informe; los archivos específicos no están incluidos
        en la copia de código revisada).
    - Tarea 5 (Retardo/eco por convolución):
        eco.ino.
    - Tarea 6 (Linealidad: aditividad y homogeneidad):
        Linealidad.ino (aditividad/superposición: 440 Hz, 2000 Hz y suma) y
        linealidad2.ino (homogeneidad/escalamiento de amplitud).
    - Tarea 7 (Control en vivo con ADS1115 y potenciómetro):
        Actividad7.ino.

  Etapa 2 (FFT y análisis de señales):
    - Tarea 1 (FFT de N puntos con esp-dsp vs referencia):
        Actividad1/Actividad1.ino + Act1t2_PDS.m.
    - Tarea 2 (Definir Fs, N y calcular df = Fs/N):
        Tarea analítica sin archivo separado; los parámetros y el cálculo
        df = Fs/N están integrados en los scripts y firmwares de las demás
        tareas (Fs = 10 kHz, N = 1024 -> df = 9.77 Hz en Act. 1/3/4/5;
        Fs = 16 kHz, N = 1024 -> df = 15.63 Hz en Tareas 6/7/8).
    - Tarea 3 (Analizador de espectro en tiempo real):
        Actividad3/Actividad3.ino + Act3t2_PDS.m.
    - Tarea 4 (Comparación de ventanas Rect vs Hann/Hamming):
        Actividad4/Actividad4.ino + Act4t2_PDS.m.
    - Tarea 5 (STFT con solapamiento y espectrograma):
        Actividad5/Actividad5.ino + Act5t2_PDS.m.
    - Tarea 6 (Señal no estacionaria y evolución temporal):
        etqpa2_tarea6INO/etqpa2_tarea6INO.ino + tarea6_etapa2.m.
    - Tarea 7 (Aplicación: detección de nota/tono):
        tarea7_etapa2/tarea7_etapa2.ino.
    - Tarea 8 (Desempeño: ms por FFT y cuadros/s):
        etapa2_tarea8/etapa2_tarea8.ino.

  Etapa 3 (Diseño de filtros IIR y FIR):
    - Tarea 1 (Especificaciones del filtro objetivo):
        etapa3_diseno_filtros.m (sección %% T1 -> tabla_especificaciones.csv).
    - Tarea 2 (Filtro FIR por ventanas y fase lineal):
        etapa3_diseno_filtros.m (sección %% T2) + FirFilter en dsp_filtros.h.
    - Tarea 3 (Filtros IIR Butterworth/Chebyshev y estabilidad):
        etapa3_diseno_filtros.m (sección %% T3) + SosFilter en dsp_filtros.h.
    - Tarea 4 (Filtrado en vivo y validación de atenuación):
        etapa3_filtros_dsp.ino (modos f/i/c, comandos s/m) +
        etapa3_validacion_medidas.m (sección %% T4).
    - Tarea 5 (Comparación FIR vs IIR: orden, retardo, carga CPU):
        etapa3_diseno_filtros.m (T5 teórico) + etapa3_filtros_dsp.ino (comandos
        h/p) + etapa3_validacion_medidas.m (T5 final -> tabla_comparativa_final.csv).
    - Tarea 6 (Sistema integrado captura -> análisis -> filtrado -> salida):
        etapa3_filtros_dsp.ino (I2S RX -> filtros en paralelo -> selección de salida
        -> volumen -> I2S TX; análisis FFT 512 / RMS de entrada y salida
        antes del volumen, y control mediante ADS1115).

Conexión entre etapas y módulos:
  1) Flujo hardware -> firmware:
     INMP441 (I2S RX) ---> ESP32-S3 (procesamiento DSP) ---> MAX98357A (I2S TX)
                                ^
                                | (I2C, Act.7 y Etapa 3)
                             ADS1115 + Potenciómetro

  2) Flujo Etapa 2 (ESP32-S3 <-> MATLAB):
     Los sketches de las Tareas 1, 3, 4, 5 y 6 transmiten muestras crudas y/o
     espectros por puerto serie (921600 baud) en texto CSV (RAW, FFT, TFFT,
     SPEC, PK, FRECT, FHANN, FHAMM, FRAME) o paquetes binarios sincronizados
     (Tarea 5: cabecera 0xA5 0x5A 0xC3 0x3C). Los scripts .m reciben los datos,
     calculan referencias con fft() de MATLAB y grafican/validan las métricas.

  3) Flujo Etapa 3 (MATLAB -> Firmware -> Validación):
     etapa3_diseno_filtros.m genera los coeficientes FIR/SOS y los exporta a
     filtros_coef.h, además de guardar etapa3_filtros.mat. El firmware
     etapa3_filtros_dsp.ino incluye dsp_filtros.h, filtros_coef.h y medidas.h,
     ejecuta los tres filtros en paralelo en el núcleo 0 y reporta mediciones
     internas (SWEEP, IMP, BENCH, LOAD, SPEC, RMS) por el Monitor Serie (115200
     baud). Al guardar esa salida en medidas_serial.txt, el script
     etapa3_validacion_medidas.m contrasta las mediciones reales contra el
     diseño teórico almacenado en etapa3_filtros.mat.
     El mismo núcleo C++ (dsp_filtros.h + medidas.h + filtros_coef.h) puede
     compilarse en PC mediante test/host_test.cpp y test/stubs/.


3. REQUISITOS, INSTALACIÓN Y CONFIGURACIÓN
--------------------------------------------------------------------------------
3.1 Hardware requerido
  - Placa de desarrollo ESP32-S3 (la Etapa 2 utiliza esp-dsp y la Etapa 3 aprovecha la
    arquitectura dual-core del ESP32-S3; algunos sketches de la Etapa 1 pueden
    adaptarse a otras placas ESP32, verificando antes GPIO y librerías).
  - Micrófono digital I2S INMP441.
  - Amplificador/DAC mono I2S MAX98357A + parlante.
  - Pulsador momentáneo conectado entre GPIO 18 y GND (usa INPUT_PULLUP interno;
    requerido en Etapa 1: Etapa1/eco; Etapa 2: Actividades 1, 4 y 5).
  - Módulo ADC I2C ADS1115 (dirección 0x48) + potenciómetro en AIN0 (requerido en
    Etapa 1 Actividad7; opcional en Etapa 3, si no se detecta usa volumen fijo).
  - Protoboard, cables de conexión y cable USB de datos.

3.2 Mapa de pines (GPIO) por etapa
  IMPORTANTE: Los tres pines I2S del MAX98357A cambian en la Etapa 3.

  Señal / Componente        Etapa 1 y Etapa 2             Etapa 3
  ------------------------- ----------------------------- ----------------------
  INMP441 BCK / SCK         GPIO 4                        GPIO 4 (bus compartido)
  INMP441 WS  / LRCK        GPIO 5                        GPIO 5 (bus compartido)
  INMP441 SD  / DATA IN     GPIO 6                        GPIO 6
  MAX98357A BCK             GPIO 15                       GPIO 4 (bus compartido)
  MAX98357A LRC / WS        GPIO 16                       GPIO 5 (bus compartido)
  MAX98357A DIN / DATA OUT  GPIO 17                       GPIO 7  <-- CAMBIA
  Pulsador (a GND)          GPIO 18                       No usado
  ADS1115 I2C SDA / SCL     Pines I2C por defecto (Act.7) GPIO 8 (SDA) / GPIO 9 (SCL)

  * En Etapa 3, INMP441 y MAX98357A comparten BCLK (GPIO 4) y WS (GPIO 5).
  * Los sketches de análisis de la Etapa 2 solo requieren el micrófono y, en
    las tareas indicadas, el pulsador. No necesitan el amplificador.

  Alimentación y conexiones complementarias (montaje final):
    INMP441: VDD a 3V3; GND y L/R a GND (canal izquierdo).
    MAX98357A: VIN a 5V; GND a GND; SD y GAIN sin conexión externa en el
      módulo utilizado. Conectar el parlante entre SPK+ y SPK-, no a GND.
    ADS1115: VDD a 3V3; GND y ADDR a GND (dirección I2C 0x48).
    Potenciómetro: extremos a 3V3 y GND; terminal central a A0 del ADS1115.
    Todos los módulos deben compartir tierra. Desconectar la alimentación
    antes de modificar el cableado. Verificar los pines I2C por defecto de
    la placa seleccionada para Actividad7 de la Etapa 1.

3.3 Software y librerías
  - Arduino IDE con paquete de placas "esp32" by Espressif Systems:
      * Etapa 1 y Etapa 2 (sketch_oct12d, etqpa2_tarea6INO, tarea7_etapa2,
        etapa2_tarea8): usan la API I2S legada <driver/i2s.h> (API legada; comprobar la
        compatibilidad con la versión instalada del core y de AudioTools).
      * Etapa 3 (etapa3_filtros_dsp.ino): requiere core esp32 >= 3.0.0
        (verificado en tiempo de compilación con #if ESP_ARDUINO_VERSION_MAJOR < 3)
        debido al nuevo driver <driver/i2s_std.h>.
  - Librerías de Arduino detectadas en los #include:
      * AudioTools ("AudioTools.h", arduino-audio-tools): usada en Etapa 1
        (todos excepto sketch_oct12d) y Etapa 2 (Actividades 1, 3, 4 y 5).
      * Adafruit ADS1X15 ("Adafruit_ADS1X15.h"): usada únicamente en Etapa 1
        Actividad7. (Etapa 3 accede al ADS1115 directamente por Wire.h sin
        librerías externas).
      * esp-dsp ("esp_dsp.h"): usada en toda la Etapa 2. Verificar que
        esp_dsp.h esté disponible para la placa y el core instalados.
      * Etapa 3: FIR, IIR y FFT se implementan en dsp_filtros.h; no requiere
        AudioTools, Adafruit ADS1X15 ni esp-dsp. Usa Wire y el driver I2S
        del core ESP32.
  - MATLAB R2020a o posterior (probado en Windows; usa serialport,
    audioplayer y exportgraphics):
      * Signal Processing Toolbox requerido en Etapa 3 (buttord, butter,
        cheb1ord, cheby1, zp2sos, spectrogram).
      * Configuración de puerto serie en los scripts .m de Etapa 2:
        ajustar la variable `puerto = "COM7";` al puerto COM real del ESP32-S3.
  - Compilador C++17 (opcional, solo para test/host_test.cpp en PC, ej. g++).


4. CÓMO EJECUTAR O PROBAR CADA ETAPA PASO A PASO
--------------------------------------------------------------------------------
--------------------------------------------------------------------------------
ETAPA 1: Pruebas I2S, grabación, eco, linealidad y ganancia
--------------------------------------------------------------------------------
Todos los sketches de Etapa 1 usan Monitor Serie a 115200 baud.
1. Cablear INMP441 (4,5,6), MAX98357A (15,16,17) y pulsador en GPIO 18.
2. Abrir en Arduino IDE el sketch deseado, compilar y subir al ESP32-S3:
   a) purebamicrofono/purebamicrofono.ino:
      Abrir Monitor Serie (115200). Hablar al micrófono y verificar valores PCM
      de 16 bits con signo (imprime 1 de cada 100 muestras).
   b) PruebaParalante/PruebaParalante.ino:
      Al arrancar reproduce de forma continua un tono senoidal de 440 Hz a 16 kHz.
   c) sketch_oct12d/sketch_oct12d.ino:
      Reenvía en tiempo real el audio del micrófono hacia el parlante (32 bits,
      16 kHz) usando <driver/i2s.h>.
   d) Etapa1/Etapa1.ino:
      Presionar el pulsador (GPIO 18) para capturar un bloque en audioBuffer y
      reproducirlo automáticamente una vez por el parlante.
   e) eco/eco.ino:
      Presionar el pulsador (GPIO 18) para grabar 3 segundos y reproducirlos
      aplicando un eco de 250 ms con factor de atenuación 0.6.
   f) Linealidad/Linealidad.ino:
      Reproduce automáticamente el ciclo: 4 s a 440 Hz -> 1 s silencio -> 4 s a
      2000 Hz -> 1 s silencio -> 4 s mezcla (440 + 2000 Hz) -> 1 s silencio.
   g) linealidad2/linealidad2.ino:
      Emite un tono fijo de 440 Hz (amplitud inicial 32000; modificable en código
      mediante toneGen.setAmplitude(...)).
   h) Actividad7/Actividad7.ino:
      Conectar el ADS1115 por I2C (potenciómetro en AIN0). Al girar el
      potenciómetro varía la ganancia nominal entre 0.0 y aproximadamente 2.5
      (con límite de seguridad de 3.0). La frecuencia de muestreo es 16 kHz.

   Nota: Etapa1.ino usa Fs = 10 kHz; eco.ino usa Fs = 44 kHz y un retardo
   de 11000 muestras. La respuesta al impulso teórica del eco es
   h[n] = delta[n] + 0.6*delta[n-11000]. La prueba de muestreo y aliasing
   se describe en el informe y en el video de la Etapa 1.

--------------------------------------------------------------------------------
ETAPA 2: FFT, Ventanas, STFT y Medición de Desempeño
--------------------------------------------------------------------------------
En todos los scripts .m de Etapa 2, editar primero `puerto = "COM7";` si su
ESP32-S3 aparece en otro puerto COM, y cerrar el Monitor Serie de Arduino IDE
antes de ejecutar el script en MATLAB (ambos usan 921600 baud, salvo Tarea 8).

  - Tarea 1 (Validación FFT de 1024 puntos a Fs = 10 kHz):
    1. Subir Actividad1/Actividad1.ino al ESP32-S3.
    2. Ejecutar Act1t2_PDS.m en MATLAB.
    3. Emitir un tono cercano al micrófono y presionar el pulsador (GPIO 18).
    4. MATLAB guarda `captura_fft_esp32.mat`, imprime el error L2 (criterio de aceptación: < -100 dB) y
       la comprobación de Parseval, y grafica la señal y ambos espectros.

  - Tarea 3 (Analizador de espectro en tiempo real a Fs = 10 kHz):
    1. Subir Actividad3/Actividad3.ino (con `MODO_PLOTTER 0` para MATLAB o `1`
       para Serial Plotter de Arduino).
    2. Ejecutar Act3t2_PDS.m en MATLAB (por defecto compara contra `f_tono = 1000`
       Hz). Al cerrar la ventana de la figura, imprime el resumen estadístico.

  - Tarea 4 (Comparación de ventanas Rectangular, Hann y Hamming):
    1. Subir Actividad4/Actividad4.ino (opcional: cambiar `#define
       USAR_TONO_SINTETICO 1` para usar un tono interno de 1000 Hz sin micrófono).
    2. Ejecutar Act4t2_PDS.m en MATLAB y presionar el pulsador (GPIO 18).
    3. MATLAB guarda `captura_ventanas_esp32.mat` en `%USERPROFILE%\Documents`,
       muestra tabla de ENBW, fuga máxima/RMS y error L2, y grafica el espectro
       completo y el detalle del lóbulo principal.

  - Tarea 5 (Espectrograma STFT con solapamiento del 75 %):
    1. Subir Actividad5/Actividad5.ino (N = 1024, H = 256, 300 tramas, ~7.7 s).
    2. Ejecutar Act5t2_PDS.m en MATLAB y presionar el pulsador (GPIO 18).
    3. Al recibir la primera trama, MATLAB reproduce la escala de Do5 a Do6 por
       los altavoces del PC mientras grafica en vivo el espectrograma recibido.
    4. Al finalizar guarda `captura_stft_esp32.mat` en `%USERPROFILE%\Documents`,
       evalúa la diferencia contra `stft_hann` (criterio <= 0.3 dB) y compara el
       resultado con un análisis sin solapamiento (H = N).

  - Tarea 6 (Espectrograma STFT bajo demanda a Fs = 16 kHz):
    1. Subir etqpa2_tarea6INO/etqpa2_tarea6INO.ino.
    2. Ejecutar tarea6_etapa2.m en MATLAB; tras 2 s de espera envía `"START"`,
       captura 100 cuadros (0 a 5000 Hz) y grafica el espectrograma en dB.

  - Tarea 7 (Detector de notas musicales):
    1. Subir tarea7_etapa2/tarea7_etapa2.ino.
    2. Abrir el Monitor Serie a 921600 baud y producir un tono (> 80 Hz) para ver
       la frecuencia principal y la nota musical detectada (`Do`..`Si` + octava).

  - Tarea 8 (Benchmark de CPU de FFT):
    1. Subir etapa2_tarea8/etapa2_tarea8.ino.
    2. Abrir el Monitor Serie a 115200 baud. Tras promediar 32 cuadros imprime
       tiempos min/prom/max, carga de CPU (%) y tasas de refresco. Enviar
       cualquier tecla + Enter para repetir la medición.

--------------------------------------------------------------------------------
ETAPA 3: Diseño, Ejecución en Tiempo Real y Validación de Filtros FIR / IIR
--------------------------------------------------------------------------------
Paso 1 - Diseño en MATLAB y exportación de coeficientes:
  1. Abrir MATLAB con directorio de trabajo en `Proyecto grupo4 etapa 3/`.
  2. IMPORTANTE: En `etapa3_diseno_filtros.m`, buscar la variable rutaHeader y ajustar la ruta de
     exportación de:
       rutaHeader = fullfile('..','arduino','etapa3_filtros_dsp','filtros_coef.h');
     a:
       rutaHeader = fullfile('etapa3_filtros_dsp','filtros_coef.h');
     Si la estructura ya está corregida, no es necesario repetir el cambio.
     Confirmar que existe la carpeta de destino y que contiene el sketch.
     Si se trabaja desde una carpeta distinta, ajustar la ruta en consecuencia.
  3. Ejecutar `etapa3_diseno_filtros.m`.
     Genera:
       - `etapa3_filtros_dsp/filtros_coef.h`
       - `etapa3_filtros.mat`
       - `tabla_especificaciones.csv`, `tabla_ventanas.csv`,
         `tabla_comparativa_teorica.csv`
       - Figuras `01_magnitud.png` .. `05_espectrogramas_barrido.png` en
         `figuras_etapa3/`
       - Audios de simulación en `audio_etapa3/` (`barrido_original.wav`,
         `barrido_FIR.wav`, `barrido_IIR_Butterworth.wav`,
         `barrido_IIR_Chebyshev.wav`).

Paso 2 (Opcional) - Prueba offline del núcleo DSP en PC (C++):
  Desde `Proyecto grupo4 etapa 3/test/`:
    g++ -O2 -std=c++17 -I../etapa3_filtros_dsp -Istubs host_test.cpp -o host_test
    ./host_test > salida_host.txt
  En Windows, desde PowerShell, ejecutar .\host_test.exe > salida_host.txt
  si g++ genera el ejecutable con extensión .exe.
  (El repositorio ya incluye una corrida previa en `test/salida_host.txt`).

Paso 3 - Carga del firmware en el ESP32-S3:
  1. Verificar el cableado específico de Etapa 3: MAX98357A DIN en GPIO 7, bus
     compartido BCLK=4 y WS=5, INMP441 SD=6, ADS1115 en SDA=8 / SCL=9.
  2. Asegurar core `esp32` versión >= 3.0.0 en Arduino IDE. Seleccionar
     ESP32S3 Dev Module y el puerto COM correcto. Si se utiliza el USB
     nativo, revisar la opción USB CDC On Boot.
  3. Abrir `etapa3_filtros_dsp/etapa3_filtros_dsp.ino`, compilar y subir.
  4. Abrir el Monitor Serie a 115200 baudios con terminación "Nueva línea"
     (LF o CR+LF). Enviar ? para comprobar los parámetros del firmware.
     Comenzar con v0.1 y separar el micrófono del parlante para reducir la
     realimentación acústica. Subir el volumen gradualmente.

  Comandos disponibles por puerto serie en Etapa 3:
    Modo de filtro (los estados de los filtros se conservan):
      b        -> Bypass (sin filtrar)
      f        -> Filtro FIR (Hamming, 107 taps)
      i        -> Filtro IIR Butterworth (orden 13, 7 SOS)
      c        -> Filtro IIR Chebyshev I (orden 7, 4 SOS)
    Fuente de señal:
      M        -> Micrófono INMP441 (con bloqueador DC fc ~ 13 Hz)
      T<Hz>    -> Tono senoidal interno (20 a 7999 Hz, ej. `T2000`)
      W        -> Barrido logarítmico interno continuo (100 a 7500 Hz en 12 s)
    Volumen y ganancia:
      v<0..1>  -> Volumen fijo por software (ej. `v0.4`)
      V        -> Devolver control de volumen al potenciómetro (ADS1115)
      g<x>     -> Ganancia digital del micrófono (por defecto 8.0, ej. `g4`)
    Mediciones y monitoreo:
      s        -> Barrido interno de tonos (50 a 7950 Hz, paso 50 Hz): emite SWEEP,...
      h        -> Respuesta al impulso (400 muestras): emite IMP,...
      p        -> Costo computacional y carga del lazo: emite BENCH,... y LOAD,...
      x        -> Espectro instantáneo entrada/salida (FFT 512): emite SPEC,...
      m        -> Activa/desactiva reporte RMS y pico cada 0.5 s: emite RMS,...
      a        -> Activa/desactiva trazas para Arduino Serial Plotter
      ?        -> Imprime resumen de parámetros y lista de comandos

Paso 4 - Pruebas de filtrado y registro de mediciones:
  1. Enviar b, T500 y m (un comando por línea). Verificar que el modo BYPASS
     reproduce el tono interno. Con f, i y c comparar los filtros. Repetir
     con T2000 para observar la atenuación en la banda de rechazo. El reporte
     RMS incluye la ganancia global y la ganancia en el pico espectral.
  2. Enviar m nuevamente para detener los reportes periódicos. Enviar s y
     esperar SWEEP_END; después h y esperar IMP_END; finalmente p y x.
     Cada medición debe terminar antes de enviar el siguiente comando.
  3. Para la prueba con audio real, enviar M, seleccionar un filtro y ajustar
     el volumen con v0.1 o V (si el ADS1115 fue detectado). Se puede usar W
     para el barrido interno y a para visualizar entrada y salida en el
     Serial Plotter. No mezclar las trazas del Plotter con el log de medidas.
  4. Copiar la salida completa de las mediciones del Monitor Serie en un
     archivo de texto llamado medidas_serial.txt. Guardarlo en la misma
     carpeta de trabajo que etapa3_validacion_medidas.m y etapa3_filtros.mat.
     Conservar los registros SWEEP, IMP, BENCH, LOAD, SPEC y RMS cuando estén
     disponibles. Para comparar varios espectros con x, guardar cada captura
     por separado (el script grafica las líneas SPEC del archivo como una
     sola serie de frecuencias).

Paso 5 - Validación en MATLAB:
  1. Comprobar que etapa3_filtros.mat corresponde a los mismos coeficientes
     cargados en el firmware. Abrir MATLAB en la carpeta de la Etapa 3.
  2. Ejecutar etapa3_validacion_medidas.m con F5. Según los datos presentes,
     el script genera:
       - tabla_atenuacion_medida.csv (si hay registros SWEEP).
       - tabla_comparativa_final.csv (teoría y mediciones disponibles).
       - figuras_etapa3/06_medido_vs_teorico.png (SWEEP).
       - figuras_etapa3/07_respuesta_impulso.png (IMP).
       - figuras_etapa3/08_espectro_entrada_salida.png (SPEC).
       - figuras_etapa3/09_tonos_en_vivo.png (RMS).
  3. Revisar los criterios de aceptación de cada filtro. Las mediciones
     ausentes no deben sustituirse por resultados inventados; los campos
     sin medición pueden aparecer como NaN en la tabla comparativa.

Parámetros del diseño final (Etapa 3):
  - Frecuencia de muestreo: 16000 Hz; frecuencia de Nyquist: 8000 Hz.
  - Filtros pasa-bajos: fp = 1000 Hz, fst = 1500 Hz, Ap = 1 dB, As = 40 dB.
  - FIR Hamming: orden 106 (107 coeficientes), retardo de grupo de 53
    muestras (3.3125 ms). IIR Butterworth: orden 13 (7 SOS); IIR Chebyshev
    tipo I: orden 7 (4 SOS).
  - Audio: 64 muestras temporales por bloque (4 ms nominales a 16 kHz),
    I2S con dos canales de 32 bits por trama; se usa el canal izquierdo del
    micrófono (24 bits de datos) y se replica la salida mono en ambos canales.
  - FFT: 512 puntos, ventana Hann y separación entre bins de 31.25 Hz.
  - Los tres filtros procesan continuamente la misma entrada; el selector
    determina cuál se envía a la salida, o permite BYPASS.
  - La duración del bloque y el retardo de grupo no equivalen a la latencia
    total entrada-salida del sistema, que requiere una medición independiente.


5. CONSIDERACIONES PARA LA REPRODUCCIÓN Y VALIDACIÓN
--------------------------------------------------------------------------------
- Si MATLAB no puede abrir el puerto COM, cerrar primero el Monitor Serie y
  el Serial Plotter. Comprobar el puerto en Arduino IDE y ajustar puerto en
  el script MATLAB. Los programas de Etapa 2 usan 921600 baudios, salvo
  la Tarea 8 (115200); la Etapa 3 usa 115200 baudios.
- Si MATLAB informa que no puede escribir filtros_coef.h, revisar la carpeta
  de trabajo y rutaHeader. No modificar los coeficientes manualmente.
- Si no hay sonido, verificar el cableado I2S, la alimentación del MAX98357A
  y el volumen. Probar primero b y T1000 a volumen bajo. Evitar la conexión
  de cualquiera de las salidas del parlante a tierra.
- Los archivos de respaldo de las capturas de la Etapa 2 permiten volver a
  graficar los resultados sin repetir la adquisición, si están disponibles.
  Conservar captura_fft_esp32.mat, captura_ventanas_esp32.mat y
  captura_stft_esp32.mat junto con las evidencias del informe.
- Los resultados de MATLAB corresponden al diseño y a la simulación; los
  registros SWEEP e IMP del ESP32-S3 verifican el procesamiento digital
  interno y no la respuesta acústica completa del micrófono y el parlante.
- BENCH mide el costo de los filtros individualmente. LOAD estima la carga
  del procesamiento del bloque de audio antes de la escritura I2S, incluyendo
  los tres filtros y otras operaciones internas. No corresponde al uso total
  de ambos núcleos ni incluye todas las esperas de entrada/salida.
- Las pruebas de test/host_test.cpp comprueban el núcleo DSP en PC. Sus
  tiempos de ejecución no son mediciones de desempeño de la ESP32-S3.
