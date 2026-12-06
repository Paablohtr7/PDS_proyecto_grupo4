% Etapa 2 - Tarea 6
clear; clc; close all;

% Parámetros (deben coincidir con el ESP32)
puerto = "COM7";      
baud   = 921600;
Fs = 16000;
NB = 321;
num_frames = 100;
N      = 1024;

df    = Fs / N;
f_eje = (0:NB-1).' * df;

% Conexión serial
s = serialport(puerto, baud);
configureTerminator(s, "LF");
s.Timeout = 10;
flush(s);

fprintf("Iniciando grabación de %d cuadros (aprox %.1f segundos)...\n", num_frames, num_frames*N/Fs);
fprintf("¡PREPÁRATE! Haz un sonido que cambie de tono (ej. silbido ascendente).\n");
pause(2);

% Matriz contenedora (Frecuencias x Tiempo)
STFT_matrix = zeros(NB, num_frames);
cuadros_recibidos = 0;
descartados = 0;

% Disparar la captura en la ESP32
writeline(s, "START");

while cuadros_recibidos < num_frames
    linea = readline(s);
    if isempty(linea)
        warning("Timeout al recibir datos de la ESP32.");
        break;
    end
    linea = strtrim(linea);
    if linea == "END", break; end

    if startsWith(linea, "FRAME,")
        datos_num = str2double(split(extractAfter(linea, "FRAME,"), ","));
        if numel(datos_num) == NB
            cuadros_recibidos = cuadros_recibidos + 1;
            STFT_matrix(:, cuadros_recibidos) = datos_num;
            fprintf("Cuadros recibidos: %d / %d\n", cuadros_recibidos, num_frames);
        else
            descartados = descartados + 1;
        end
    end
end

clear s; 
fprintf("¡Captura completada! Recibidos: %d, descartados: %d\n", cuadros_recibidos, descartados);

% Recortar a lo realmente recibido
STFT_matrix = STFT_matrix(:, 1:cuadros_recibidos);
t_eje = (0:cuadros_recibidos-1) * (N / Fs);

% Graficar el espectrograma 
STFT_dB = 20*log10(STFT_matrix + 1e-6);

figure("Name", "Espectrograma STFT (Tarea 6)", "Position", [100 100 800 500]);
imagesc(t_eje, f_eje, STFT_dB);
axis xy;
colormap jet;
cb = colorbar;
ylabel(cb, 'Magnitud [dB]');
title(sprintf('Evolución del Espectro en el Tiempo (Fs = %d Hz)', Fs));
xlabel('Tiempo (segundos)');
ylabel('Frecuencia (Hz)');
ylim([0, 5000]);