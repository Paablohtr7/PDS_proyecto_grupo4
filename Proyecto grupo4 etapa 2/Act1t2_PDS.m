% Etapa 2 - Tarea 1
clear; clc; close all;

% Parámetros 
puerto = "COM7";         
baud   = 921600;
Fs     = 10000;
N      = 1024;
tol_dB = -100;            % criterio de aceptación (error relativo < -100 dB)

% Recepción
s = serialport(puerto, baud);
configureTerminator(s, "LF");
s.Timeout = 60;
flush(s);
fprintf("Presiona el pulsador en la ESP32 (genera un tono conocido cerca del micrófono)...\n");

raw = []; mag_esp = []; t_fft_us = NaN;
while isempty(raw) || isempty(mag_esp) || isnan(t_fft_us)
    linea = strtrim(readline(s));
    if startsWith(linea, "RAW,")
        raw = str2double(split(extractAfter(linea, "RAW,"), ","));
    elseif startsWith(linea, "FFT,")
        mag_esp = str2double(split(extractAfter(linea, "FFT,"), ","));
    elseif startsWith(linea, "TFFT,")
        t_fft_us = str2double(extractAfter(linea, "TFFT,"));
    end
end
clear s;
raw = raw(:); mag_esp = mag_esp(:);
assert(numel(raw) == N,          "Se esperaban %d muestras RAW, llegaron %d", N, numel(raw));
assert(numel(mag_esp) == N/2+1,  "Se esperaban %d bins FFT, llegaron %d", N/2+1, numel(mag_esp));

save("captura_fft_esp32.mat", "raw", "mag_esp", "t_fft_us", "Fs", "N");   % respaldo offline

% Referencia en MATLAB 
x       = raw / 32768;                 % misma escala que el firmware
X       = fft(x, N);
mag_ref = abs(X(1:N/2+1));
f       = (0:N/2).' * Fs / N;          % f_k = k*Fs/N
df      = Fs / N;

%Valores de discrepancia
err      = mag_esp - mag_ref;
err_max  = max(abs(err));
err_rel_pico = err_max / max(mag_ref);                 % respecto al peak
err_L2_dB    = 20*log10(norm(err) / norm(mag_ref));    % error relativo global
pasa = err_L2_dB < tol_dB;

% Pico espectral 
[~, kpk_ref] = max(mag_ref(2:end)); kpk_ref = kpk_ref + 1;
[~, kpk_esp] = max(mag_esp(2:end)); kpk_esp = kpk_esp + 1;
f_pk_ref = f(kpk_ref);  f_pk_esp = f(kpk_esp);

% Parseval sum|x|^2 = (1/N) sum|X|^2
E_t = sum(x.^2);  E_f = sum(abs(X).^2) / N;

fprintf("\n===== Validación FFT ESP32 vs MATLAB =====\n");
fprintf("Fs = %d Hz, N = %d, df = Fs/N = %.4f Hz\n", Fs, N, df);
fprintf("Pico ESP32  : bin %d -> %.2f Hz\n", kpk_esp-1, f_pk_esp);
fprintf("Pico MATLAB : bin %d -> %.2f Hz\n", kpk_ref-1, f_pk_ref);
fprintf("Error max abs        : %.3e\n", err_max);
fprintf("Error max / pico     : %.3e (%.1f dB)\n", err_rel_pico, 20*log10(err_rel_pico));
fprintf("Error L2 relativo    : %.1f dB (criterio < %d dB) -> %s\n", ...
    err_L2_dB, tol_dB, ternary(pasa, "APRUEBA", "NO APRUEBA"));
fprintf("Parseval: E_t = %.6e, E_f = %.6e (dif. rel. %.2e)\n", E_t, E_f, abs(E_t-E_f)/E_t);
fprintf("Tiempo FFT en ESP32  : %.1f us\n", t_fft_us);

% Figuras
figure("Name", "Comparación de espectros", "Position", [100 100 900 650]);

subplot(3,1,1);
plot((0:N-1)/Fs*1e3, x); grid on;
xlabel("t [ms]"); ylabel("x[n]"); title("Bloque capturado (entrada común de ambas FFT)");

subplot(3,1,2);
plot(f, 20*log10(mag_ref + eps), "b-", "LineWidth", 1.4); hold on;
plot(f, 20*log10(mag_esp + eps), "r--", "LineWidth", 1.0);
grid on; xlabel("f [Hz]"); ylabel("|X(f)| [dB]");
legend("MATLAB (double)", "ESP32-S3 esp-dsp (float32)", "Location", "best");
title(sprintf("Espectro de magnitud, N = %d, \\Deltaf = %.2f Hz", N, df));

%subplot(3,1,3);
%semilogy(f, abs(err) + eps, "k"); grid on;
%xlabel("f [Hz]"); ylabel("|error| absoluto");
%title(sprintf("Discrepancia por bin (L2 relativo = %.1f dB)", err_L2_dB));

function out = ternary(c, a, b)
if c, out = a; else, out = b; end
end
