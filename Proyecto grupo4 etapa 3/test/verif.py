import re,numpy as np,scipy.signal as sg
fs=16000
txt=open('salida_host.txt').read().splitlines()
def getc(path):
    s=open(path).read()
    fir=np.array([float(v.strip().rstrip('f')) for v in re.search(r'FIR_H\[FIR_NTAPS\] = \{(.*?)\}',s,re.S).group(1).replace('\n',' ').split(',')])
    def sos(tag):
        body=re.search(tag+r'_SOS\[.*?\] = \{(.*?)\};',s,re.S).group(1)
        rows=re.findall(r'\{(.*?)\}',body,re.S)
        return np.array([[float(v.strip().rstrip('f')) for v in r.split(',')] for r in rows])
    return fir,sos('BUT'),sos('CHE')
fir,but,che=getc('../arduino/etapa3_filtros_dsp/filtros_coef.h')
def full(s): return np.hstack([s[:,:3],np.ones((len(s),1)),s[:,3:]])
sw=np.array([[float(v) for v in l.split(',')[1:]] for l in txt if l.startswith('SWEEP')])
im=np.array([[float(v) for v in l.split(',')[1:]] for l in txt if l.startswith('IMP,')])
f=sw[:,0]
_,Hf=sg.freqz(fir,1,f,fs=fs); _,Hb=sg.sosfreqz(full(but),f,fs=fs); _,Hc=sg.sosfreqz(full(che),f,fs=fs)
for name,col,H in (('FIR',1,Hf),('BUT',2,Hb),('CHE',3,Hc)):
    ref=20*np.log10(abs(H)); d=sw[:,col]-ref
    m=ref>-90
    print(name,'max|err| dB (ref>-90dB):',abs(d[m]).max().round(4),' en f=',f[m][abs(d[m]).argmax()])
x=np.zeros(400);x[0]=1
for name,col,y in (('FIR',1,sg.lfilter(fir,1,x)),('BUT',2,sg.sosfilt(full(but),x)),('CHE',3,sg.sosfilt(full(che),x))):
    print(name,'impulso max|err|',abs(im[:,col]-y).max())
# spec checks
for name,col in (('FIR',1),('BUT',2),('CHE',3)):
    pas=sw[f<=1000,col]; st=sw[f>=1500,col]
    print(name,'pasabanda min/max dB',pas.min().round(3),pas.max().round(3),'| rechazo max dB',st.max().round(2))
# polos
for name,s in (('BUT',but),('CHE',che)):
    print(name,'max|polo|',max(abs(np.roots([1,r[3],r[4]])).max() for r in s).round(5))
