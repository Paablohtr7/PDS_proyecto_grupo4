%% ETAPA 3 - Diseño de filtros FIR e IIR
clear; close all; clc;

%% Parámetros de ejecución
fs = 16000;                                  % frecuencia de muestreo del sistema (Hz) 
ventana = 'hamming';                         % 'rect' | 'hann' | 'hamming' | 'blackman' | 'kaiser'
archivoAudio = '';                           
rutaHeader = fullfile('..','arduino','etapa3_filtros_dsp','filtros_coef.h');   % destino de la exportación
carpetaFig = 'figuras_etapa3'; carpetaAud = 'audio_etapa3';
if ~exist(carpetaFig,'dir'), mkdir(carpetaFig); end
if ~exist(carpetaAud,'dir'), mkdir(carpetaAud); end
Nfft = 2^15;                                 % puntos para evaluar respuestas en frecuencia
f = (0:Nfft/2)'*fs/Nfft;                     % eje de frecuencia (Hz), 0 .. fs/2
w = 2*pi*f/fs;                               % frecuencia digital (rad/muestra)

%% T1 - Especificaciones del filtro objetivo
fp  = 1000;     % borde de banda de paso (Hz)
fst = 1500;     % borde de banda de rechazo (Hz)
Ap  = 1;        % rizado máximo en la banda de paso (dB)
As  = 40;       % atenuación mínima en la banda de rechazo (dB)
fc  = (fp+fst)/2;                            % frecuencia de corte ideal para la ventana (punto medio)
dfn = (fst-fp)/fs;                           % ancho de transición normalizado (ciclos/muestra)

par = {'Tipo de filtro'; 'Frecuencia de muestreo'; 'Borde banda de paso (fp)'; 'Borde banda de rechazo (fst)'; ...
       'Ancho de transición'; 'Rizado banda de paso (Ap)'; 'Atenuación banda de rechazo (As)'; 'Ganancia en DC'};
val = {'Pasa-bajos'; sprintf('%d Hz',fs); sprintf('%d Hz',fp); sprintf('%d Hz',fst); ...
       sprintf('%d Hz (%.4f ciclos/muestra)',fst-fp,dfn); sprintf('<= %.1f dB',Ap); sprintf('>= %.0f dB',As); '0 dB (unitaria)'};
Tspec = table(par, val, 'VariableNames', {'Parametro','Valor'});
disp('=== T1: TABLA DE ESPECIFICACIONES ==='); disp(Tspec);
writetable(Tspec, 'tabla_especificaciones.csv');

%% T2 - Filtro FIR por ventanas
Cvent = struct('rect',0.9,'hann',3.1,'hamming',3.3,'blackman',5.5);
if strcmp(ventana,'kaiser')
    M = ceil((As-8)/(2.285*2*pi*dfn));
else
    M = ceil(Cvent.(ventana)/dfn);
end
if mod(M,2) == 1, M = M+1; end
h = disenoFIR(M, fc, fs, ventana, As);
[~, Hf] = respuestaFIR(h, fs, Nfft);
dBf = 20*log10(abs(Hf)+1e-12);
fprintf('\n=== T2: FIR (%s) ===\nOrden M = %d  ->  %d coeficientes,  fc = %.0f Hz\n', ventana, M, M+1, fc);

% Verificación de fase lineal: simetría h[n] = h[M-n] y fase de H*e^{j w M/2} = 0
simetria = max(abs(h - fliplr(h)));
Hcero = Hf .* exp(1j*w*M/2);                       % H sin el retardo lineal: debe ser real
imagRel = max(abs(imag(Hcero(f<=fp)))) / max(abs(Hcero));
fprintf('Simetria: max|h[n]-h[M-n]| = %.2e   |  Im{H e^{jwM/2}} (banda de paso) = %.2e (relativo)\n', simetria, imagRel);
fprintf('Retardo de grupo constante = M/2 = %d muestras = %.3f ms\n', M/2, M/2/fs*1000);

%  Comparación de ventanas
vent = {'rect','hann','hamming','blackman','kaiser'};
AsTeo = [21 44 53 74 NaN];
filas = cell(numel(vent), 5);
for v = 1:numel(vent)
    if strcmp(vent{v},'kaiser'), Mv = ceil((As-8)/(2.285*2*pi*dfn)); else, Mv = ceil(Cvent.(vent{v})/dfn); end
    Mv = Mv + mod(Mv,2);
    hv = disenoFIR(Mv, fc, fs, vent{v}, As);
    [fv, Hv] = respuestaFIR(hv, fs, Nfft); dv = 20*log10(abs(Hv)+1e-12);
    Mmin = NaN;                                    % orden mínimo (par) que realmente cumple Ap y As
    for Mt = 10:2:800
        ht = disenoFIR(Mt, fc, fs, vent{v}, As); [~, Ht] = respuestaFIR(ht, fs, 4096); dt = 20*log10(abs(Ht)+1e-12);
        ft = (0:2048)'*fs/4096;
        if max(dt(ft>=fst)) <= -As && min(dt(ft<=fp)) >= -Ap && max(dt(ft<=fp)) <= Ap, Mmin = Mt; break; end
    end
    filas(v,:) = {vent{v}, AsTeo(v), Mv, -max(dv(fv>=fst)), Mmin};
end
Tvent = cell2table(filas, 'VariableNames', {'Ventana','As_teorica_dB','M_formula','As_lograda_dB','M_minimo_real'});
disp('Comparación de ventanas para estas especificaciones:'); disp(Tvent);
writetable(Tvent, 'tabla_ventanas.csv');

%% T3 - Filtros IIR por transformada bilineal
Wp = fp/(fs/2); Ws = fst/(fs/2);                     % normalizadas a Nyquist
[nB, WnB] = buttord(Wp, Ws, Ap, As);
[zB, pB, kB] = butter(nB, WnB);
[sosB, gB] = zp2sos(zB, pB, kB);
sosB = repartirGanancia(sosB, gB);                   % matriz [b0 b1 b2 1 a1 a2], ganancia repartida

[nC, WpC] = cheb1ord(Wp, Ws, Ap, As);
[zC, pC, kC] = cheby1(nC, Ap, WpC);
[sosC, gC] = zp2sos(zC, pC, kC);
sosC = repartirGanancia(sosC, gC);

fprintf('\n=== T3: IIR por transformada bilineal ===\n');
fprintf('Butterworth : orden %d (%d secciones), fn de -3 dB de diseño = %.1f Hz\n', nB, size(sosB,1), WnB*fs/2);
fprintf('Chebyshev I : orden %d (%d secciones), fn de borde de rizado = %.1f Hz\n', nC, size(sosC,1), WpC*fs/2);
disp('Coeficientes Butterworth  [b0 b1 b2 a0 a1 a2] por sección:'); disp(sosB);
disp('Coeficientes Chebyshev I  [b0 b1 b2 a0 a1 a2] por sección:'); disp(sosC);

% Respuestas en frecuencia
HB = respuestaSOS(sosB, Nfft); HC = respuestaSOS(sosC, Nfft);
dBB = 20*log10(abs(HB)+1e-12); dBC = 20*log10(abs(HC)+1e-12);

% Estabilidad: Polos dentro del círculo unitario
polosB = roots_sos(sosB); polosC = roots_sos(sosC);
polosBq = roots_sos(double(single(sosB)));           % idem con coeficientes cuantizados a float32
polosCq = roots_sos(double(single(sosC)));
fprintf('\nEstabilidad (polos dentro del círculo unidad):\n');
fprintf('  Butterworth: max|p| = %.5f (margen %.4f) | con float32: %.5f -> %s\n', max(abs(polosB)), 1-max(abs(polosB)), max(abs(polosBq)), estable(polosBq));
fprintf('  Chebyshev I: max|p| = %.5f (margen %.4f) | con float32: %.5f -> %s\n', max(abs(polosC)), 1-max(abs(polosC)), max(abs(polosCq)), estable(polosCq));

%% 4) Verificación de especificaciones (teórica) y valores para la comparación
nombres = {'FIR','IIR Butterworth','IIR Chebyshev I'};
dBs = {dBf, dBB, dBC};
polos = {[], polosB, polosC};
fprintf('\n=== Verificación de especificaciones (teoría) ===\n');
fprintf('%-18s %12s %12s %12s   %s\n', 'Filtro', 'min banda paso', 'max banda paso', 'max rechazo', 'Resultado');
cumple = false(1,3);
for k = 1:3
    d = dBs{k};
    mn = min(d(f<=fp)); mx = max(d(f<=fp)); rj = max(d(f>=fst));
    cumple(k) = (mn >= -Ap-1e-6) && (mx <= Ap) && (rj <= -As+1e-6);
    fprintf('%-18s %10.3f dB %10.3f dB %10.2f dB   %s\n', nombres{k}, mn, mx, rj, ternario(cumple(k),'CUMPLE','NO CUMPLE'));
end

% Retardo de grupo (muestras) a partir de la derivada de la fase
gdF = (M/2)*ones(size(f));
gdB = retardoGrupo(HB, w); gdC = retardoGrupo(HC, w);
gds = {gdF, gdB, gdC};
enBP = f<=fp;
nCoef = [M+1, 5*size(sosB,1), 5*size(sosC,1)];           % MAC por muestra 
nEst  = [M+1, 2*size(sosB,1), 2*size(sosC,1)];           
ordenes = [M, nB, nC];
f3dB = zeros(1,3);
for k = 1:3, f3dB(k) = cruce(f, dBs{k}, -3.0103); end
Tcomp = table(nombres', ordenes', nCoef', nEst', ...
    cellfun(@(g) sprintf('%.2f - %.2f', min(g(enBP)), max(g(enBP))), gds, 'UniformOutput', false)', ...
    cellfun(@(g) 1000*mean(g(enBP))/fs, gds)', f3dB', ...
    arrayfun(@(k) max(dBs{k}(enBP))-min(dBs{k}(enBP)), 1:3)', ...
    arrayfun(@(k) -max(dBs{k}(f>=fst)), 1:3)', ...
    {'Lineal exacta'; 'No lineal'; 'No lineal'}, ...
    'VariableNames', {'Filtro','Orden','MAC_por_muestra','Estado_floats','Retardo_grupo_BP_muestras','Retardo_medio_BP_ms', ...
                      'f_menos3dB_Hz','Rizado_BP_pp_dB','Atenuacion_rechazo_min_dB','Fase'});
disp('=== T5 (parte teórica): comparación FIR vs IIR ==='); disp(Tcomp);
writetable(Tcomp, 'tabla_comparativa_teorica.csv');

%% 5) Figuras
% 5.1 Respuesta en magnitud
figure('Name','Respuesta en frecuencia','Position',[60 60 1100 700]);
subplot(2,1,1);
plot(f, dBf, 'LineWidth',1.4); hold on; plot(f, dBB, 'LineWidth',1.4); plot(f, dBC, 'LineWidth',1.4);
patch([fst fs/2 fs/2 fst], [-As -As 20 20], [1 0.8 0.8], 'FaceAlpha',0.35, 'EdgeColor','none');   % zona prohibida
yline(-As,'r--','As'); xline(fp,'k:'); xline(fst,'k:');
ylim([-100 5]); xlim([0 fs/2]); grid on; xlabel('Frecuencia (Hz)'); ylabel('|H(f)| (dB)');
title(sprintf('Magnitud: FIR %s (%d coef.), Butterworth (n=%d), Chebyshev I (n=%d)', ventana, M+1, nB, nC));
legend('FIR','IIR Butterworth','IIR Chebyshev I','Zona de rechazo prohibida','Location','southwest');
subplot(2,1,2);
plot(f, dBf, 'LineWidth',1.4); hold on; plot(f, dBB, 'LineWidth',1.4); plot(f, dBC, 'LineWidth',1.4);
yline(-Ap,'r--','-Ap'); yline(Ap,'r--','+Ap'); xline(fp,'k:'); xline(fst,'k:');
xlim([0 2500]); ylim([-6 1.5]); grid on; xlabel('Frecuencia (Hz)'); ylabel('|H(f)| (dB)');
title('Detalle: banda de paso y transición');
guardarFig(carpetaFig, '01_magnitud');

% 5.2 FIR: Coeficientes, ventanas y fase lineal
figure('Name','FIR','Position',[60 60 1100 750]);
subplot(2,2,1); stem(0:M, h, 'filled', 'MarkerSize',3); grid on; xlabel('n'); ylabel('h[n]');
title(sprintf('Coeficientes del FIR (simétricos, M = %d)', M));
subplot(2,2,2); hold on;
for v = 1:numel(vent)
    hv = disenoFIR(M, fc, fs, vent{v}, As); [fv, Hv] = respuestaFIR(hv, fs, Nfft);
    plot(fv, 20*log10(abs(Hv)+1e-12), 'LineWidth',1.1);
end
yline(-As,'r--'); xlim([0 fs/2]); ylim([-120 5]); grid on; xlabel('Frecuencia (Hz)'); ylabel('dB');
title(sprintf('Efecto de la ventana (mismo M = %d)', M)); legend(vent, 'Location','southwest');
subplot(2,2,3); fase = unwrap(angle(Hf));
plot(f(f<=fp), fase(f<=fp), 'LineWidth',1.4); hold on; plot(f(f<=fp), -w(f<=fp)*M/2, 'k--');
grid on; xlabel('Frecuencia (Hz)'); ylabel('Fase (rad)'); legend('Fase de H','-\omega M/2 (recta teórica)','Location','southwest');
title('Fase lineal en la banda de paso');
subplot(2,2,4); plot(f, gdF, 'LineWidth',1.4); hold on; plot(f(f<=fst), gdB(f<=fst), 'LineWidth',1.2); plot(f(f<=fst), gdC(f<=fst), 'LineWidth',1.2);
grid on; xlim([0 fst]); xlabel('Frecuencia (Hz)'); ylabel('Retardo de grupo (muestras)');
legend('FIR (constante)','IIR Butterworth','IIR Chebyshev I','Location','northwest'); title('Retardo de grupo');
guardarFig(carpetaFig, '02_FIR_fase_lineal');

% 5.3 Polos y ceros
figure('Name','Polos y ceros','Position',[60 60 1200 420]);
th = linspace(0, 2*pi, 400);
zerosFIR = roots(h);
titulos = {sprintf('FIR (%d ceros, polos en z=0)', numel(zerosFIR)), sprintf('Butterworth n=%d', nB), sprintf('Chebyshev I n=%d', nC)};
Z = {zerosFIR, zB, zC}; P = {[], pB, pC};
for k = 1:3
    subplot(1,3,k); plot(cos(th), sin(th), 'k:'); hold on; axis equal; grid on;
    plot(real(Z{k}), imag(Z{k}), 'bo', 'MarkerSize',6);
    if k == 1, plot(0, 0, 'rx', 'MarkerSize',9, 'LineWidth',1.5); else, plot(real(P{k}), imag(P{k}), 'rx', 'MarkerSize',8, 'LineWidth',1.5); end
    xlabel('Re'); ylabel('Im'); title(titulos{k}); xlim([-1.3 1.3]); ylim([-1.3 1.3]);
    if k > 1, text(-0.95, 1.18, sprintf('%d ceros en z = -1', sum(abs(Z{k}+1)<1e-6)), 'FontSize',8); end
end
guardarFig(carpetaFig, '03_polos_ceros');
figure('Name','Polos IIR (zoom)','Position',[60 60 900 420]);
subplot(1,2,1); plot(cos(th), sin(th), 'k:'); hold on; plot(real(pB), imag(pB), 'rx', 'LineWidth',1.5); axis equal; grid on;
xlim([0.5 1.05]); ylim([-0.5 0.5]); title(sprintf('Butterworth: polos (max|p| = %.4f)', max(abs(pB)))); xlabel('Re'); ylabel('Im');
subplot(1,2,2); plot(cos(th), sin(th), 'k:'); hold on; plot(real(pC), imag(pC), 'rx', 'LineWidth',1.5); axis equal; grid on;
xlim([0.5 1.05]); ylim([-0.5 0.5]); title(sprintf('Chebyshev I: polos (max|p| = %.4f)', max(abs(pC)))); xlabel('Re'); ylabel('Im');
guardarFig(carpetaFig, '04_polos_zoom');

%% 6) Simulación offline del filtrado de audio
T = 5; t = (0:round(T*fs)-1)'/fs;
f0 = 100; f1 = 7500; r = f1/f0;
xch = 0.5*sin(2*pi*f0*T/log(r)*(r.^(t/T)-1));               % barrido logarítmico 100 Hz -> 7.5 kHz
yF = filter(h, 1, xch); yB = sosfiltrado(sosB, xch); yC = sosfiltrado(sosC, xch);
audiowrite(fullfile(carpetaAud,'barrido_original.wav'), xch, fs);
audiowrite(fullfile(carpetaAud,'barrido_FIR.wav'), yF, fs);
audiowrite(fullfile(carpetaAud,'barrido_IIR_Butterworth.wav'), yB, fs);
audiowrite(fullfile(carpetaAud,'barrido_IIR_Chebyshev.wav'), yC, fs);
figure('Name','Barrido filtrado','Position',[60 60 1200 700]);
ys = {xch, yF, yB, yC}; tt = {'Entrada: barrido 100-7500 Hz','Salida FIR','Salida IIR Butterworth','Salida IIR Chebyshev I'};
for k = 1:4
    subplot(2,2,k); spectrogram(ys{k}, hamming(512), 384, 512, fs, 'yaxis'); caxis([-120 -20]); title(tt{k});
end
guardarFig(carpetaFig, '05_espectrogramas_barrido');

if ~isempty(archivoAudio) && exist(archivoAudio,'file')
    [xa, fsa] = audioread(archivoAudio); xa = mean(xa,2);
    if fsa ~= fs, xa = resample(xa, fs, fsa); end
    audiowrite(fullfile(carpetaAud,'voz_FIR.wav'), filter(h,1,xa), fs);
    audiowrite(fullfile(carpetaAud,'voz_IIR_Butterworth.wav'), sosfiltrado(sosB,xa), fs);
    audiowrite(fullfile(carpetaAud,'voz_IIR_Chebyshev.wav'), sosfiltrado(sosC,xa), fs);
    fprintf('Audio propio filtrado y guardado en %s/\n', carpetaAud);
end

% Atenuación de tonos puros (régimen permanente) vs |H(f)| teórica
ft = [200 500 1000 1250 1500 2000 3000 5000 7000];
fprintf('\n=== Tonos puros: simulación vs teoría (dB) ===\n%8s %10s %10s %10s | %10s %10s %10s\n', 'f (Hz)', 'FIR sim', 'BUT sim', 'CHE sim', 'FIR teo', 'BUT teo', 'CHE teo');
tt2 = (0:2*fs-1)'/fs; sel = tt2 > 1;                          % descartar el transitorio (1 s)
for q = 1:numel(ft)
    x = 0.5*sin(2*pi*ft(q)*tt2);
    rmsv = @(y) sqrt(mean(y.^2));
    g = @(y) 20*log10(rmsv(y(sel))/rmsv(x(sel)) + 1e-12);
    fprintf('%8d %10.2f %10.2f %10.2f | %10.2f %10.2f %10.2f\n', ft(q), g(filter(h,1,x)), g(sosfiltrado(sosB,x)), g(sosfiltrado(sosC,x)), ...
        interp1(f,dBf,ft(q)), interp1(f,dBB,ft(q)), interp1(f,dBC,ft(q)));
end

%% 7) Exportar coeficientes al firmware y guardar el diseño
exportarHeader(rutaHeader, fs, fp, fst, Ap, As, h, sosB, nB, sosC, nC);
save('etapa3_filtros.mat', 'fs','fp','fst','Ap','As','h','M','sosB','sosC','nB','nC','Tcomp');
fprintf('\nListo.\n  - Coeficientes escritos en: %s\n  - Diseño guardado en etapa3_filtros.mat (lo usa etapa3_validacion_medidas.m)\n', rutaHeader);
fprintf('  - Siguiente paso: abrir el sketch en Arduino IDE, cargarlo al ESP32-S3 y ejecutar las mediciones (comandos s, h, p, m).\n');

%% Funciones locales
function h = disenoFIR(M, fc, fs, tipo, As)
% FIR pasa-bajos por ventanas, M par, ganancia unitaria en DC.
n = 0:M;
x = 2*fc/fs*(n - M/2);
hid = 2*fc/fs*ones(1, M+1);                       % sinc(0) = 1
nz = x ~= 0;
hid(nz) = 2*fc/fs*sin(pi*x(nz))./(pi*x(nz));
switch tipo
    case 'rect',     wv = ones(1, M+1);
    case 'hann',     wv = 0.5 - 0.5*cos(2*pi*n/M);
    case 'hamming',  wv = 0.54 - 0.46*cos(2*pi*n/M);
    case 'blackman', wv = 0.42 - 0.5*cos(2*pi*n/M) + 0.08*cos(4*pi*n/M);
    case 'kaiser'
        if As > 50, beta = 0.1102*(As-8.7);
        elseif As >= 21, beta = 0.5842*(As-21)^0.4 + 0.07886*(As-21);
        else, beta = 0; end
        wv = besseli(0, beta*sqrt(1 - (2*n/M - 1).^2)) / besseli(0, beta);
    otherwise, error('Ventana desconocida: %s', tipo);
end
h = hid .* wv;
h = h / sum(h);
end

function [f, H] = respuestaFIR(h, fs, Nfft)
Hc = fft(h, Nfft); H = Hc(1:Nfft/2+1).'; f = (0:Nfft/2)'*fs/Nfft;
end

function H = respuestaSOS(sos, Nfft)
% H = prod_k B_k/A_k evaluada en Nfft/2+1 puntos de 0 a pi
H = ones(Nfft/2+1, 1);
for k = 1:size(sos,1)
    B = fft(sos(k,1:3), Nfft); A = fft(sos(k,4:6), Nfft);
    Hk = (B./A).'; H = H .* Hk(1:Nfft/2+1);
end
end

function gd = retardoGrupo(H, w)
% Retardo de grupo (muestras) = -d(fase)/dw, por diferencias finitas sobre la fase desenrollada
ph = unwrap(angle(H));
d = -diff(ph)./diff(w);
gd = [d; d(end)];
end

function p = roots_sos(sos)
p = [];
for k = 1:size(sos,1), p = [p; roots(sos(k,4:6))]; end 
end

function s = estable(p), s = ternario(all(abs(p) < 1), 'ESTABLE', 'INESTABLE'); end
function s = ternario(c, a, b), if c, s = a; else, s = b; end, end

function fx = cruce(f, d, nivel)
% primera frecuencia en la que la curva d (dB) cae por debajo de 'nivel' (interpolación lineal)
i = find(d < nivel, 1, 'first');
if isempty(i) || i == 1, fx = NaN; return; end
fx = interp1(d([i-1 i]), f([i-1 i]), nivel);
end

function sos = repartirGanancia(sos, g)
% Reparte la ganancia global por igual entre las secciones 
ns = size(sos,1);
sos(:,1:3) = sos(:,1:3) * nthroot(g, ns);
end

function y = sosfiltrado(sos, x)
y = x;
for k = 1:size(sos,1), y = filter(sos(k,1:3), sos(k,4:6), y); end
end

function guardarFig(carpeta, nombre)
drawnow; exportgraphics(gcf, fullfile(carpeta, [nombre '.png']), 'Resolution', 200);
end

function exportarHeader(ruta, fs, fp, fst, Ap, As, h, sosB, nB, sosC, nC)
% Escribe filtros_coef.h con el mismo formato que usa el sketch 
fid = fopen(ruta, 'w'); assert(fid > 0, 'No se pudo abrir %s (revise rutaHeader)', ruta);
c = onCleanup(@() fclose(fid));
fprintf(fid, '// filtros_coef.h  --  GENERADO AUTOMATICAMENTE por etapa3_diseno_filtros.m (no editar a mano)\n');
fprintf(fid, '// Diseno: pasa-bajos, Fs=%d Hz, fp=%d Hz, fst=%d Hz, Ap=%.1f dB, As=%.1f dB\n#pragma once\n\n', fs, fp, fst, Ap, As);
fprintf(fid, '#define FS_HZ %d\n#define SPEC_FP_HZ %d\n#define SPEC_FST_HZ %d\n#define SPEC_AP_DB %.1ff\n#define SPEC_AS_DB %.1ff\n\n', fs, fp, fst, Ap, As);
fprintf(fid, '#define FIR_NTAPS %d\nstatic const float FIR_H[FIR_NTAPS] = {\n', numel(h));
fprintf(fid, '  ');
for i = 1:numel(h)
    fprintf(fid, '%.9ef', h(i)); if i < numel(h), fprintf(fid, ', '); end
    if mod(i,6) == 0 && i < numel(h), fprintf(fid, '\n  '); end
end
fprintf(fid, '\n};\n\n');
escribirSOS(fid, 'BUT', sosB, nB); escribirSOS(fid, 'CHE', sosC, nC);
end

function escribirSOS(fid, tag, sos, n)
ns = size(sos,1);
fprintf(fid, '#define %s_ORDER %d\n#define %s_NSEC %d\n// columnas: b0 b1 b2 a1 a2   (a0 = 1)\n', tag, n, tag, ns);
fprintf(fid, 'static const float %s_SOS[%s_NSEC][5] = {\n', tag, tag);
for k = 1:ns
    fprintf(fid, '  {%.9ef, %.9ef, %.9ef, %.9ef, %.9ef}', sos(k,1), sos(k,2), sos(k,3), sos(k,5), sos(k,6));
    if k < ns, fprintf(fid, ',\n'); else, fprintf(fid, '\n'); end
end
fprintf(fid, '};\n\n');
end
