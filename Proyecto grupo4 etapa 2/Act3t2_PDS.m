% Etapa 2 - Tarea 3
clear; clc; close all;

% Parámetros 
puerto  = "COM7";     
baud    = 921600;
Fs      = 10000;
N       = 1024;
f_tono  = 1000;       
kmin    = 5;          

df = Fs / N;
f  = (0:N/2).' * Fs / N;

% Puerto serie
s = serialport(puerto, baud);
configureTerminator(s, "LF");
s.Timeout = 10;
flush(s);

% Figura
fig = figure("Name", "Analizador de espectro ESP32-S3", "Position", [100 100 950 520]);
h  = plot(f, -120*ones(size(f)), "b", "LineWidth", 1.1); hold on;
hp = plot(NaN, NaN, "rv", "MarkerFaceColor", "r");
if ~isnan(f_tono), xline(f_tono, "g--", sprintf("%g Hz", f_tono)); end
grid on; xlim([0 Fs/2]); ylim([-120 0]);
xlabel("f [Hz]"); ylabel("Amplitud [dBFS]");
ht = title("Esperando datos...");

% Bucle en tiempo real
f_pk_hist = [];
f_fw = NaN; t_us = NaN; f_pk = NaN;
t_ini = tic;
while ishandle(fig)
    linea = readline(s);
    if isempty(linea), continue; end
    linea = strtrim(linea);

    if startsWith(linea, "SPEC,")
        a = str2double(split(extractAfter(linea, "SPEC,"), ","));
        if numel(a) ~= N/2+1 || any(isnan(a)), continue; end   
        amp = a(:);

        seg = amp(kmin+1 : N/2);                
        [apk, i] = max(seg);
        kpk  = kmin + i - 1;
        f_pk = kpk * df;
        f_pk_hist(end+1) = f_pk; 

        set(h,  "YData", 20*log10(amp + 1e-9));
        set(hp, "XData", f_pk, "YData", 20*log10(apk + 1e-9));

    elseif startsWith(linea, "PK,")
        p = str2double(split(extractAfter(linea, "PK,"), ","));
        if numel(p) == 4
            f_fw = p(2);  t_us = p(4);
            fps  = numel(f_pk_hist) / toc(t_ini);
            if ~isnan(f_tono)
                ok = abs(f_pk - f_tono) <= df;
                est = ternary(ok, "OK", "FUERA");
                txt = sprintf("Pico MATLAB %.1f Hz | ESP32 %.1f Hz | tono %.0f Hz (\\pm\\Deltaf = %.2f Hz): %s | FFT %.0f \\mus | %.1f cuadros/s", ...
                    f_pk, f_fw, f_tono, df, est, t_us, fps);
            else
                txt = sprintf("Pico MATLAB %.1f Hz | ESP32 %.1f Hz | FFT %.0f \\mus | %.1f cuadros/s", f_pk, f_fw, t_us, fps);
            end
            set(ht, "String", txt);
        end
        drawnow limitrate;
    end
end
clear s;

% Resumen
if ~isempty(f_pk_hist)
    fprintf("\n===== Resumen (%d cuadros) =====\n", numel(f_pk_hist));
    fprintf("Fs = %d Hz, N = %d, df = %.4f Hz\n", Fs, N, df);
    fprintf("Pico: media = %.2f Hz, desv. estándar = %.2f Hz\n", mean(f_pk_hist), std(f_pk_hist));
    if ~isnan(f_tono)
        err = f_pk_hist - f_tono;
        fprintf("Tono de prueba = %g Hz: error medio = %+.2f Hz, error máx. = %.2f Hz\n", f_tono, mean(err), max(abs(err)));
        fprintf("Cuadros con |error| <= df: %.1f %%\n", 100 * mean(abs(err) <= df));
    end
end

function out = ternary(c, a, b)
if c, out = a; else, out = b; end
end
