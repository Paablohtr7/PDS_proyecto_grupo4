"""Generador ALTERNATIVO de filtros_coef.h (equivalente a etapa3_diseno_filtros.m).
Solo para quien no tenga MATLAB; el flujo oficial del proyecto es MATLAB -> filtros_coef.h.
Uso: python3 gen_coef_python.py ../arduino/etapa3_filtros_dsp/filtros_coef.h"""
import sys, numpy as np, scipy.signal as sg
fs, fp, fst, Ap, As = 16000, 1000, 1500, 1.0, 40.0

# FIR por ventana de Hamming
M = int(np.ceil(3.3 / ((fst - fp) / fs)));  M += M % 2
fc = (fp + fst) / 2
n = np.arange(M + 1)
h = 2*fc/fs*np.sinc(2*fc/fs*(n - M/2)) * (0.54 - 0.46*np.cos(2*np.pi*n/M))
h /= h.sum()

def sos_gain_distributed(sos_g):
    sos, g = sos_g
    return sos

def iir(kind):
    if kind == 'but':
        N, Wn = sg.buttord(fp, fst, Ap, As, fs=fs); z, p, k = sg.butter(N, Wn, fs=fs, output='zpk')
    else:
        N, Wn = sg.cheb1ord(fp, fst, Ap, As, fs=fs); z, p, k = sg.cheby1(N, Ap, Wn, fs=fs, output='zpk')
    sos = sg.zpk2sos(z, p, k)           # ganancia ya incluida en las secciones
    g = np.prod(sos[:, :3].sum(axis=1)) # (informativo)
    # reparte la ganancia de forma pareja entre secciones (mejor rango dinamico en float32)
    dc = np.array([ (s[0]+s[1]+s[2])/(1+s[4]+s[5]) for s in sos ])
    tot = np.prod(dc); tgt = tot ** (1/len(sos))
    sos[:, :3] *= (tgt / dc)[:, None]
    return N, sos

def arr(a): return ", ".join(f"{v:.9e}f" for v in a)
out = ["// filtros_coef.h  --  GENERADO AUTOMATICAMENTE (no editar a mano)",
       f"// Diseno: pasa-bajos, Fs={fs} Hz, fp={fp} Hz, fst={fst} Hz, Ap={Ap} dB, As={As} dB",
       "#pragma once", "",
       f"#define FS_HZ {fs}", f"#define SPEC_FP_HZ {fp}", f"#define SPEC_FST_HZ {fst}",
       f"#define SPEC_AP_DB {Ap}f", f"#define SPEC_AS_DB {As}f", "",
       f"#define FIR_NTAPS {len(h)}", f"static const float FIR_H[FIR_NTAPS] = {{\n  {arr(h)}\n}};", ""]
for tag, kind in (("BUT", "but"), ("CHE", "che")):
    N, sos = iir(kind)
    rows = ",\n  ".join("{" + arr([s[0], s[1], s[2], s[4], s[5]]) + "}" for s in sos)
    out += [f"#define {tag}_ORDER {N}", f"#define {tag}_NSEC {len(sos)}",
            f"// columnas: b0 b1 b2 a1 a2   (a0 = 1)",
            f"static const float {tag}_SOS[{tag}_NSEC][5] = {{\n  {rows}\n}};", ""]
open(sys.argv[1], "w").write("\n".join(out))
print("escrito", sys.argv[1])
