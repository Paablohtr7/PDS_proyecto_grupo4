% Etapa 2 - Tarea 4
clear; clc; close all;

% Parámetros 
puerto = "COM7";      % <-- ajustar
baud   = 921600;
Fs     = 10000;
N      = 1024;
kmin   = 5;           
M      = 10;         
tol_dB = -100;        

df = Fs / N;
f  = (0:N/2).' * df;

% Recepción
s = serialport(puerto, baud);
configureTerminator(s, "LF");
s.Timeout = 60;
flush(s);
fprintf("Presiona el pulsador en la ESP32 (con un tono sostenido cerca del micrófono)...\n");

raw = []; a_rect = []; a_hann = []; a_hamm = []; t_us = [];
while isempty(raw) || isempty(a_rect) || isempty(a_hann) || isempty(a_hamm) || isempty(t_us)
    linea = readline(s);
    if isempty(linea), clear s; error("Timeout: ¿presionaste el pulsador? ¿el firmware es el de la Tarea 4?"); end
    linea = strtrim(linea);
    if     startsWith(linea, "RAW,"),   raw    = str2double(split(extractAfter(linea, "RAW,"),   ","));
    elseif startsWith(linea, "FRECT,"), a_rect = str2double(split(extractAfter(linea, "FRECT,"), ","));
    elseif startsWith(linea, "FHANN,"), a_hann = str2double(split(extractAfter(linea, "FHANN,"), ","));
    elseif startsWith(linea, "FHAMM,"), a_hamm = str2double(split(extractAfter(linea, "FHAMM,"), ","));
    elseif startsWith(linea, "TFFT,"),  t_us   = str2double(split(extractAfter(linea, "TFFT,"),  ","));
    end
end
clear s;
raw = raw(:); a_rect = a_rect(:); a_hann = a_hann(:); a_hamm = a_hamm(:);
assert(numel(raw) == N, "RAW: se esperaban %d muestras, llegaron %d", N, numel(raw));
assert(all([numel(a_rect) numel(a_hann) numel(a_hamm)] == N/2+1), "Espectros incompletos");
try
    save(fullfile(getenv('USERPROFILE'),'Documents','captura_ventanas_esp32.mat'), ...
         "raw","a_rect","a_hann","a_hamm","t_us","Fs","N");
catch
    warning("No se pudo guardar el .mat; se continúa sin guardar.");
end

% Referencia en MATLAB 
x = double(raw) / 32768;
x = x - mean(x);
n = (0:N-1).';
W = {ones(N,1), 0.5 - 0.5*cos(2*pi*n/N), 0.54 - 0.46*cos(2*pi*n/N)};
nombres = ["Rectangular", "Hann", "Hamming"];
A_esp   = {a_rect, a_hann, a_hamm};

% Análisis por ventana
fprintf("\nFs = %d Hz, N = %d, df = %.4f Hz\n", Fs, N, df);
fprintf("%-12s %10s %10s %14s %14s %16s  %s\n", "Ventana", "Pico[dB]", "ENBW[bins]", ...
        "Fuga máx[dB]", "Fuga RMS[dB]", "Error L2[dB]", "Validación");
A_ref = cell(1,3); pico_dB = zeros(1,3);
for v = 1:3
    w  = W{v};
    cg = mean(w);
    X  = fft(x .* w);
    a_ref = abs(X(1:N/2+1)) / (N * cg);
    a_ref(2:N/2) = 2 * a_ref(2:N/2);
    A_ref{v} = a_ref;

    a = A_esp{v};
    err_L2_dB = 20*log10(norm(a - a_ref) / norm(a_ref));

    [apk, i] = max(a(kmin+1 : N/2));
    kpk = kmin + i - 1;
    fuera = true(N/2+1, 1);
    fuera(max(1, kpk-M+1) : min(N/2+1, kpk+M+1)) = false;   % excluye lóbulo principal (+/- M bins)
    fuga_max = 20*log10(max(a(fuera)) / apk);
    fuga_rms = 20*log10(sqrt(mean(a(fuera).^2)) / apk);
    enbw     = N * sum(w.^2) / sum(w)^2;                    % ancho de banda de ruido equivalente
    pico_dB(v) = 20*log10(apk);

    fprintf("%-12s %10.2f %10.3f %14.1f %14.1f %16.1f  %s\n", nombres(v), pico_dB(v), enbw, ...
            fuga_max, fuga_rms, err_L2_dB, ternary(err_L2_dB < tol_dB, "OK", "REVISAR"));
end
[~, ip] = max(a_rect(kmin+1:N/2)); kpk = kmin + ip - 1; f_pk = kpk * df;
fprintf("\nPico (rectangular): bin %d -> %.1f Hz\n", kpk, f_pk);
fprintf("Tiempo ventaneo + FFT en la ESP32 [us]: rect %.0f | Hann %.0f | Hamming %.0f\n", t_us);

% Figura
col = [0.85 0.2 0.2; 0.0 0.45 0.74; 0.2 0.65 0.3];
figure("Name", "Comparación de ventanas", "Position", [100 100 950 700]);

subplot(2,1,1); hold on;
for v = 1:3, plot(f, 20*log10(A_esp{v} + 1e-12), "Color", col(v,:), "LineWidth", 1.1); end
grid on; xlim([0 Fs/2]); ylim([-130 5]);
xlabel("f [Hz]"); ylabel("Amplitud [dBFS]");
title(sprintf("Mismo bloque, tres ventanas (N = %d, \\Deltaf = %.2f Hz)", N, df));
legend(nombres, "Location", "northeast");

subplot(2,1,2); hold on;
for v = 1:3, plot(f, 20*log10(A_esp{v} + 1e-12), "-o", "Color", col(v,:), "LineWidth", 1.1, "MarkerSize", 3); end
grid on; xlim([f_pk - 15*df, f_pk + 15*df]); ylim([-130 5]);
xlabel("f [Hz]"); ylabel("Amplitud [dBFS]");
title("Detalle alrededor del pico: ancho del lóbulo principal y fuga");

function out = ternary(c, a, b)
    if c, out = a; else, out = b; end
end
