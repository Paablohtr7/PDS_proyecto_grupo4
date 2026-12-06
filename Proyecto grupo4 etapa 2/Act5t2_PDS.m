% Etapa 2 - Tarea 5
clear; clc; close all;
cd(fullfile(getenv('USERPROFILE'),'Documents'));   

% Parámetros
puerto = "COM7";       
baud   = 921600;
Fs     = 10000;
N      = 1024;
H      = 256;
NFR    = 300;          
DB_MIN = -100;
tol_dB = 0.3;

% Escala de Do mayor (Do5 ... Do6)
reproducir = true;     
nombres = ["Do5" "Re5" "Mi5" "Fa5" "Sol5" "La5" "Si5" "Do6"];
f_nota  = 440 * 2.^((3 + [0 2 4 5 7 9 11 12]) / 12);   % [Hz]
t_nota  = 0.65;  t_gap = 0.10;                         % [s]

df = Fs / N;
f  = (0:N/2).' * df;
t  = ((1:NFR) * H - N/2) / Fs;            % tiempo del centro de cada ventana [s]
magic = uint8([165 90 195 60]);           % A5 5A C3 3C

% Escala a reproducir
if reproducir
    fa = 44100;
    y = [];
    for q = 1:numel(f_nota)
        tn  = (0:1/fa:t_nota).';
        env = min(1, min(tn, t_nota - tn) / 0.015);
        y   = [y; 0.6 * env .* sin(2*pi*f_nota(q)*tn); zeros(round(t_gap*fa), 1)]; 
    end
    player = audioplayer(y, fa);
end

% Figura 
L = DB_MIN * ones(N/2+1, NFR);
fig = figure("Name", "Espectrograma STFT - escala", "Position", [80 30 1000 900]);
ax1 = subplot(3,1,1);
him = imagesc(t, f, L); axis xy; colormap(ax1, jet); caxis([-90 -10]);
cb = colorbar; cb.Label.String = "Amplitud [dBFS]";
ylim([300 1300]); xlabel("t [s]"); ylabel("f [Hz]");
title(sprintf("ESP32-S3 con solape (N = %d, H = %d, solape %.0f %%, \\Deltaf = %.2f Hz)", N, H, 100*(1-H/N), df));

% Recepción
s = serialport(puerto, baud);
configureTerminator(s, "LF");
s.Timeout = 60;
flush(s);
fprintf("Presiona el pulsador en la ESP32 (captura de %.1f s)...\n", NFR*H/Fs);

audio = zeros(NFR*H, 1, "int16");
stat  = [NaN NaN];
try
    for m = 1:NFR
        hdr = read(s, 4, "uint8");
        if ~isequal(hdr(:).', magic), sincronizar(s, magic); end
        cnt  = read(s, 1, "uint16");
        if cnt ~= m-1
            error("Trama %d: contador = %d. Se perdieron tramas; repite la captura.", m, cnt);
        end
        chunk = read(s, H, "int16");
        cod   = read(s, N/2+1, "uint8");

        audio((m-1)*H+1 : m*H) = chunk(:);
        L(:, m) = double(cod(:)) / 2.5 + DB_MIN;

        if m == 1 && reproducir, play(player); end
        if mod(m, 5) == 0 || m == NFR
            set(him, "CData", L); drawnow limitrate;
        end
    end
    ln = readline(s);
    if ~isempty(ln) && startsWith(strtrim(ln), "STAT,")
        stat = str2double(split(extractAfter(strtrim(ln), "STAT,"), ","));
    end
catch ME
    clear s; rethrow(ME);
end
clear s;
try
    save(fullfile(getenv('USERPROFILE'),'Documents','captura_stft_esp32.mat'), ...
         "audio","L","Fs","N","H","NFR");
catch
    warning("No se pudo guardar el .mat; se continúa sin guardar.");
end

% STFT de referencia en MATLAB sobre el mismo audio
x    = double(audio) / 32768;
xp   = [zeros(N-H, 1); x];                       
Lref = stft_hann(xp, N, H, NFR, DB_MIN);
dif  = L - Lref;

% Mismo audio SIN solape (H = N)
nfr2 = floor(numel(x) / N);
L2   = stft_hann(x, N, N, nfr2, DB_MIN);
t2   = ((0:nfr2-1) * N + N/2) / Fs;

% Detección de notas: cresta espectral en la banda 400-1300 Hz
kb = round(400/df) : round(1300/df);
[pk, ip] = max(L(kb+1, :), [], 1);
f_pk = kb(ip) * df;
val  = pk > max(pk) - 25;                         
D    = abs(f_pk(:) - f_nota);                     
[dmin, inota] = min(D, [], 2);
ok   = val(:) & dmin < 15;                        

% Resultados
fprintf("\n===== STFT en la ESP32-S3 =====\n");
fprintf("Fs = %d Hz, N = %d (T_w = %.1f ms), H = %d (%.1f ms), solape = %.0f %%, df = %.3f Hz, %.2f tramas/s\n", ...
        Fs, N, 1e3*N/Fs, H, 1e3*H/Fs, 100*(1-H/N), df, Fs/H);
fprintf("Sin solape (H = N): %.2f tramas/s (%d columnas) vs con solape: %.2f tramas/s (%d columnas)\n", ...
        Fs/N, nfr2, Fs/H, NFR);
fprintf("Validación vs MATLAB: |dif| media = %.3f dB, máxima = %.3f dB (criterio <= %.1f dB) -> %s\n", ...
        mean(abs(dif(:))), max(abs(dif(:))), tol_dB, ternary(max(abs(dif(:))) <= tol_dB, "OK", "REVISAR"));

fprintf("\n%-6s %12s %12s %10s %12s %9s %9s %7s\n", "Nota", "f esp.[Hz]", "f med.[Hz]", ...
        "Err[Hz]", "Err[bins]", "t ini[s]", "t fin[s]", "tramas");
for q = 1:numel(f_nota)
    idx = find(ok & inota == q);
    if isempty(idx)
        fprintf("%-6s %12.1f %12s   no detectada\n", nombres(q), f_nota(q), "-");
        continue;
    end
    fm = median(f_pk(idx));
    fprintf("%-6s %12.1f %12.1f %10.1f %12.2f %9.2f %9.2f %7d\n", nombres(q), f_nota(q), fm, ...
            fm - f_nota(q), (fm - f_nota(q))/df, t(idx(1)), t(idx(end)), numel(idx));
end
if ~any(isnan(stat))
    fprintf("\nTiempo de cálculo máx. por trama = %.0f us; envío = %.0f us; presupuesto por hop = %.0f us\n", ...
            stat(1), stat(2), 1e6*H/Fs);
end

% Figura final
etiq = nombres + " " + string(round(f_nota));
set(him, "CData", L);
axes(ax1); hold(ax1, "on");
plot(ax1, t(ok), f_pk(ok), "w.", "MarkerSize", 6);
hold(ax1, "off");
yticks(ax1, f_nota); yticklabels(ax1, etiq);

ax2 = subplot(3,1,2);
imagesc(t, f, Lref); axis xy; colormap(ax2, jet); caxis([-90 -10]);
cb2 = colorbar; cb2.Label.String = "Amplitud [dBFS]";
ylim([300 1300]); yticks(f_nota); yticklabels(etiq);
xlabel("t [s]"); ylabel("f [Hz]");
title("Referencia: STFT en MATLAB sobre el mismo audio (con solape)");

ax3 = subplot(3,1,3);
imagesc(t2, f, L2); axis xy; colormap(ax3, jet); caxis([-90 -10]);
cb3 = colorbar; cb3.Label.String = "Amplitud [dBFS]";
ylim([300 1300]); yticks(f_nota); yticklabels(etiq);
xlabel("t [s]"); ylabel("f [Hz]");
title(sprintf("Mismo audio SIN solape (H = N = %d): una columna cada %.0f ms", N, 1e3*N/Fs));
linkaxes([ax1 ax2 ax3], "x");

% Funciones locales
function Lx = stft_hann(xp, N, Hh, nfr, dbmin)
    w  = 0.5 - 0.5*cos(2*pi*(0:N-1).'/N);   % Hann periódica
    cg = mean(w);
    Lx = zeros(N/2+1, nfr);
    for m = 1:nfr
        seg = xp((m-1)*Hh+1 : (m-1)*Hh+N);
        seg = seg - mean(seg);
        X = fft(seg .* w);
        a = abs(X(1:N/2+1)) / (N * cg);
        a(2:N/2) = 2 * a(2:N/2);
        Lx(:, m) = min(max(20*log10(a + 1e-9), dbmin), 0);
    end
end

function sincronizar(s, magic)
    buf = zeros(1, 4, "uint8");
    while true
        b = read(s, 1, "uint8");
        buf = [buf(2:end) b];
        if isequal(buf, magic), return; end
    end
end

function out = ternary(c, a, b)
    if c, out = a; else, out = b; end
end