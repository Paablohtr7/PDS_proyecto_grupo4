%% ETAPA 3 - Validación de las mediciones del ESP32-S3 contra la teoría
clear; close all; clc;

%% Entradas
archivoLog = 'medidas_serial.txt';           % texto copiado del monitor serie
carpetaFig = 'figuras_etapa3';
if ~exist(carpetaFig,'dir'), mkdir(carpetaFig); end
assert(exist('etapa3_filtros.mat','file') > 0, 'Primero ejecute etapa3_diseno_filtros.m');
assert(exist(archivoLog,'file') > 0, 'No se encuentra %s (copie el texto del monitor serie en ese archivo)', archivoLog);
D = load('etapa3_filtros.mat');
fs = D.fs; fp = D.fp; fst = D.fst; Ap = D.Ap; As = D.As;
L = strsplit(fileread(archivoLog), {'\r\n','\n','\r'});
L = strtrim(L);

nombres = {'FIR','IIR Butterworth','IIR Chebyshev I'};
colores = lines(3);

%% T4 - Barrido de tonos: medido (firmware) vs teórico (MATLAB)
S = tabla_numerica(L, 'SWEEP');                       % columnas: f, FIR_dB, BUT_dB, CHE_dB
if ~isempty(S)
    fm = S(:,1); fT = (0:0.5:fs/2)'; Nf = 2^15;
    teo = {teoriaFIR(D.h, fT, fs), teoriaSOS(D.sosB, fT, fs), teoriaSOS(D.sosC, fT, fs)};
    figure('Name','Atenuación medida vs teórica','Position',[60 60 1100 750]);
    subplot(2,1,1); hold on;
    for k = 1:3, plot(fT, teo{k}, '-', 'Color', colores(k,:), 'LineWidth',1.2); end
    for k = 1:3, plot(fm, S(:,k+1), 'o', 'Color', colores(k,:), 'MarkerSize',4, 'MarkerFaceColor', colores(k,:)); end
    patch([fst fs/2 fs/2 fst], [-As -As 20 20], [1 0.8 0.8], 'FaceAlpha',0.35, 'EdgeColor','none');
    yline(-As,'r--'); xline(fp,'k:'); xline(fst,'k:'); ylim([-100 5]); xlim([0 fs/2]); grid on;
    xlabel('Frecuencia (Hz)'); ylabel('Ganancia (dB)');
    title('Barrido de tonos en el ESP32-S3 (puntos) vs |H(f)| teórica (líneas)');
    legend([nombres, strcat(nombres,' (medido)'), {'Zona prohibida'}], 'Location','southwest', 'NumColumns',2);
    subplot(2,1,2); hold on;
    for k = 1:3, plot(fm, S(:,k+1) - interp1(fT, teo{k}, fm), '.-', 'Color', colores(k,:)); end
    grid on; xlabel('Frecuencia (Hz)'); ylabel('Medido - teórico (dB)'); title('Error de la implementación en float32'); legend(nombres);
    guardarFig(carpetaFig, '06_medido_vs_teorico');

    fprintf('=== T4: ATENUACIÓN MEDIDA vs ESPECIFICADA (barrido en el ESP32-S3) ===\n');
    fprintf('Especificación: banda de paso f<=%d Hz: |G| <= %.1f dB | rechazo f>=%d Hz: G <= -%.0f dB\n\n', fp, Ap, fst, As);
    fprintf('%-18s %14s %14s %16s %14s  %s\n', 'Filtro', 'min paso (dB)', 'max paso (dB)', 'max rechazo (dB)', 'error max (dB)', 'Resultado');
    res = cell(3,6);
    for k = 1:3
        g = S(:,k+1); bp = fm <= fp; br = fm >= fst;
        mn = min(g(bp)); mx = max(g(bp)); rj = max(g(br));
        err = max(abs(g - interp1(fT, teo{k}, fm)).*(interp1(fT, teo{k}, fm) > -90));   % ignora el piso numérico
        ok = (mn >= -Ap-0.05) && (mx <= Ap+0.05) && (rj <= -As+0.05);
        fprintf('%-18s %14.3f %14.3f %16.2f %14.4f  %s\n', nombres{k}, mn, mx, rj, err, ternario(ok,'CUMPLE','NO CUMPLE'));
        res(k,:) = {nombres{k}, mn, mx, rj, err, ternario(ok,'CUMPLE','NO CUMPLE')};
    end
    writetable(cell2table(res, 'VariableNames', {'Filtro','Min_paso_dB','Max_paso_dB','Max_rechazo_dB','Error_max_dB','Resultado'}), 'tabla_atenuacion_medida.csv');
    % atenuación en frecuencias de interés
    fint = [500 1000 1250 1500 2000 3000 5000]; fint = fint(ismember(fint, fm));
    if ~isempty(fint)
        fprintf('\nGanancia medida en frecuencias de interés (dB):\n%8s %10s %10s %10s\n', 'f (Hz)', 'FIR', 'Butter', 'Cheb I');
        for q = fint, i = find(fm == q); fprintf('%8d %10.2f %10.2f %10.2f\n', q, S(i,2), S(i,3), S(i,4)); end
    end
else
    warning('El log no contiene líneas SWEEP (envíe el comando s en el monitor serie).');
end

%% Respuesta al impulso medida vs MATLAB y retardo de grupo en DC
I = tabla_numerica(L, 'IMP');                         % columnas: n, FIR, BUT, CHE
gd0 = nan(1,3);
if ~isempty(I)
    n = I(:,1); N = numel(n); d = [1; zeros(N-1,1)];
    ref = {filter(D.h,1,d), sosfiltrado(D.sosB,d), sosfiltrado(D.sosC,d)};
    figure('Name','Respuesta al impulso','Position',[60 60 1100 650]);
    for k = 1:3
        subplot(3,1,k); stem(n, I(:,k+1), 'filled', 'MarkerSize',2, 'Color', colores(k,:)); hold on; plot(n, ref{k}, 'k-', 'LineWidth',0.8);
        grid on; ylabel('h[n]'); title(sprintf('%s: medida (ESP32-S3) vs MATLAB | max|error| = %.2e', nombres{k}, max(abs(I(:,k+1)-ref{k}))));
        if k == 1, legend('medida','MATLAB'); end
        gd0(k) = sum(n.*I(:,k+1)) / sum(I(:,k+1));          % retardo de grupo en DC = sum(n h[n]) / sum(h[n])
    end
    xlabel('n (muestras)');
    guardarFig(carpetaFig, '07_respuesta_impulso');
    fprintf('\n=== Retardo de grupo en DC calculado de h[n] medida ===\n');
    for k = 1:3, fprintf('%-18s %8.2f muestras = %6.3f ms\n', nombres{k}, gd0(k), 1000*gd0(k)/fs); end
else
    warning('El log no contiene líneas IMP (envíe el comando h).');
end

%% Costo computacional (BENCH, LOAD)
B = lineas_texto(L, 'BENCH');                         
us = nan(1,3); cpu = nan(1,3);
if ~isempty(B)
    orden = {'FIR','IIR_BUT','IIR_CHE'};
    for k = 1:3
        for j = 1:numel(B), if strcmp(B{j}{2}, orden{k}), us(k) = str2double(B{j}{3}); cpu(k) = str2double(B{j}{4}); end, end
    end
    fprintf('\n=== Costo computacional medido en el ESP32-S3 ===\n');
    for k = 1:3, fprintf('%-18s %8.4f us/muestra  -> %6.3f %% de un núcleo a Fs = %d Hz\n', nombres{k}, us(k), cpu(k), fs); end
end
LD = lineas_texto(L, 'LOAD');
if ~isempty(LD), p = LD{end}; fprintf('Carga del lazo de audio completo (3 filtros + E/S): promedio %s %%, máximo %s %% (modo %s)\n', p{3}, p{4}, p{2}); end

%% Tabla comparativa FIR vs IIR con teoría + mediciones (T5)
Tc = D.Tcomp;
Tc.Retardo_DC_medido_ms = round(1000*gd0(:)/fs, 3);
Tc.us_por_muestra = us(:);
Tc.CPU_pct = cpu(:);
disp('=== T5: TABLA COMPARATIVA FIR vs IIR (teoría + mediciones) ==='); disp(Tc);
writetable(Tc, 'tabla_comparativa_final.csv');

%% Espectro entrada/salida (comando x)
SP = tabla_numerica(L, 'SPEC');                       % k, f, in_dB, out_dB
if ~isempty(SP)
    figure('Name','Espectro antes y después','Position',[60 60 1000 450]);
    plot(SP(:,2), SP(:,3), 'LineWidth',1.2); hold on; plot(SP(:,2), SP(:,4), 'LineWidth',1.2);
    xline(fp,'k:'); xline(fst,'k:'); grid on; xlim([0 fs/2]); xlabel('Frecuencia (Hz)'); ylabel('dBFS');
    title('FFT de 512 puntos (Hann): entrada y salida del filtro activo'); legend('Entrada','Salida');
    guardarFig(carpetaFig, '08_espectro_entrada_salida');
end

%% Tonos en vivo (comando m): ganancia del filtro medida con un tono externo
R = lineas_texto(L, 'RMS');                           % RMS,modo,f_pico,rms_in,rms_out,g_rms,g_pico,carga
if ~isempty(R)
    modos = {'FIR','IIR_BUT','IIR_CHE'}; figure('Name','Tonos en vivo','Position',[60 60 1000 450]); hold on;
    fT = (0:0.5:fs/2)'; plot(fT, teoriaFIR(D.h,fT,fs), 'Color',colores(1,:)); plot(fT, teoriaSOS(D.sosB,fT,fs), 'Color',colores(2,:)); plot(fT, teoriaSOS(D.sosC,fT,fs), 'Color',colores(3,:));
    for k = 1:3
        v = [];
        for j = 1:numel(R), if strcmp(R{j}{2}, modos{k}), v(end+1,:) = [str2double(R{j}{3}) str2double(R{j}{7})]; end, end %#ok<AGROW>
        if ~isempty(v), plot(v(:,1), v(:,2), 'o', 'Color', colores(k,:), 'MarkerFaceColor', colores(k,:)); end
    end
    yline(-As,'r--'); ylim([-100 5]); xlim([0 fs/2]); grid on; xlabel('Frecuencia del tono (Hz)'); ylabel('Ganancia (dB)');
    title('Tonos en vivo (puntos) vs |H(f)| teórica'); legend([nombres, strcat(nombres,' (vivo)')], 'Location','southwest');
    guardarFig(carpetaFig, '09_tonos_en_vivo');
end
fprintf('\nListo. Figuras en %s/ y tablas .csv en la carpeta actual.\n', carpetaFig);

%% Funciones locales
function M = tabla_numerica(L, tag)
% Extrae las líneas "TAG,num,num,..." como matriz numérica
M = [];
idx = find(startsWith(L, [tag ',']));
for i = idx(:)'
    v = sscanf(L{i}(numel(tag)+2:end), '%f,').';
    if ~isempty(v) && (isempty(M) || numel(v) == size(M,2)), M(end+1,:) = v; end %#ok<AGROW>
end
end

function C = lineas_texto(L, tag)
% Extrae las líneas "TAG,campo,campo,..." como celdas de campos
C = {};
idx = find(startsWith(L, [tag ',']));
for i = idx(:)', C{end+1} = strsplit(L{i}, ','); end %#ok<AGROW>
end

function d = teoriaFIR(h, f, fs)
d = 20*log10(abs(polyval_dtft(h, 1, f, fs)) + 1e-12);
end
function d = teoriaSOS(sos, f, fs)
H = ones(size(f));
for k = 1:size(sos,1), H = H .* polyval_dtft(sos(k,1:3), sos(k,4:6), f, fs); end
d = 20*log10(abs(H) + 1e-12);
end
function H = polyval_dtft(b, a, f, fs)
z = exp(-1j*2*pi*f(:)/fs);
Bz = zeros(size(z)); Az = zeros(size(z));
for i = 1:numel(b), Bz = Bz + b(i)*z.^(i-1); end
for i = 1:numel(a), Az = Az + a(i)*z.^(i-1); end
H = Bz ./ Az;
end
function y = sosfiltrado(sos, x)
y = x; for k = 1:size(sos,1), y = filter(sos(k,1:3), sos(k,4:6), y); end
end
function s = ternario(c, a, b), if c, s = a; else, s = b; end, end
function guardarFig(carpeta, nombre)
drawnow; exportgraphics(gcf, fullfile(carpeta, [nombre '.png']), 'Resolution', 200);
end
