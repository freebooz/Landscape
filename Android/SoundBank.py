"""Original mono combat cues, generated offline and cooked as UE SoundWaves."""
from math import sin,pi,exp,tanh
import struct,random,sys,wave,pathlib
out=pathlib.Path(sys.argv[1]);out.mkdir(exist_ok=True,parents=True)
rng=random.Random(551)
def tone(f,t,bend=0):return sin(2*pi*t*(f+.5*t*bend))
def chime(t,notes,lag,fall):
 return sum((tone(f,t-j*lag)+.29*tone(2.01*f,t-j*lag))*exp(-fall*(t-j*lag)) for j,f in enumerate(notes) if t>=j*lag)
for k,length in enumerate([1.15,.77,.87,1.65,1.4,.39,.56,.69,.49,.56,.87,1.06,1.15,1.25,.64]):
 lo=lp=0
 with wave.open(str(out/('Cue%d.wav'%k)),'wb') as w:
  w.setparams((1,2,32000,0,'NONE','NONE'))
  raw=bytearray()
  for n in range(int(length*32000)):
   t=n/32000
   a=rng.uniform(-1,1);lo+=.061*(a-lo);lp+=.37*(a-lp)
   hiss=a-lp
   if k==0:
    d=t%.29;x=(2.4*lo+.36*tone(390,d,1580)+.17*tone(820,d,-760))*sin(pi*d/.29)**2*exp(-1.3*t)
   elif k==1:x=(5*lo+lp+.32*tone(180,t,-300))*exp(-4*t)*min(1,t*19)+.14*hiss*exp(-5*t)
   elif k==2:x=.24*chime(t,[1396,2093,2637,3136],.039,6)+(.8*hiss+1.5*lp)*exp(-7*t)
   elif k==3:x=.24*chime(t,[523.25,659.25,783.99,1046.5,1318.5],.112,3.3)+lo*exp(-3*t)
   elif k==4:x=.24*chime(t,[261.6,523.25,784,1046.5,1576],.015,3.7)+2.8*lo*exp(-8*t)
   elif k in [5,6,7,8]:
    x=(.77*tone(193,t,-450)+3.6*lo+.69*hiss*exp(-45*t))*exp(-13*t)
    if k==5:x+=.25*tone(1050,t,-1500)*exp(-11*t)
    if k==6:x+=3.5*lo*exp(-6*t)
    if k==7:x+=.24*chime(t,[2093,2443,3700],.023,10)+.4*hiss*exp(-10*t)
   elif k==9:x=.35*chime(t,[470,941,1745],.009,7)+2*lp*exp(-24*t)
   elif k==11: # Charge tell with increasingly close hoofbeats
    d=(t*3.7+t*t*2.45)%1
    x=(1.7*lo+.44*tone(93,t,64)+.18*tone(191,t,123))*min(1,t*6)*(.6+.24*sin(28*t))
    x+=(4.2*lo+.76*tone(118,d,-520))*exp(-d*10)
   elif k==12: # Initial impact, then the body landing
    x=(4*lo+1.1*lp+.86*tone(123,t,-206))*exp(-9*t)
    if t>.49:
     d=t-.49
     x+=(4.8*lo+.64*tone(84,d,-88)+.46*hiss*exp(-d*40))*exp(-8*d)
   elif k==13: # Two shimmering pitches drifting apart
    x=(.24*tone(1290,t,-123)+.21*tone(1294,t,-109)+.13*tone(2592,t,-173))*exp(-2*t)*min(1,t*22)
   elif k==14:
    x=(1.5*lo+.35*lp+.22*tone(510,t,-725))*sin(pi*t/.64)*exp(-1.4*t)
   else:x=.28*chime(t,[392,587,784],.061,5)+3.5*lo*exp(-12*t)
   raw.extend(struct.pack('<h',int(24500*tanh(x)*min(1,t*510,(length-t)*22))))
  w.writeframes(raw)

# Cast and impact Foley layers. Filtered turbulent noise, crack transients,
# dispersive ice pings, resonant drops and short outdoor echoes.
import numpy as np
r=np.random.default_rng(712)
rate=32000
def render(k,length):
    t=np.arange(int(rate*length))/rate
    n=len(t)
    f=np.fft.rfftfreq(n,1/rate)
    def wind(low,high):
        spectrum=np.fft.rfft(r.standard_normal(n))
        band=np.minimum(1,f/low)**2/(1+(f/high)**5)
        w=np.fft.irfft(spectrum*band,n=n)
        return w/max(.01,w.std())
    def burst(at,attack,decay):
        d=np.maximum(0,t-at)
        return (-np.expm1(-d/attack))*np.exp(-d/decay)
    def sweep(at,freq,end,decay,attack=.002):
        d=np.maximum(0,t-at)
        phase=end*d+(freq-end)*decay*(1-np.exp(-d/decay))
        return np.sin(2*np.pi*phase)*burst(at,attack,decay)
    def cracks(count,span,lo,hi,decay,scattered=True):
        y=np.zeros(n)
        for i in range(count):
            at=r.uniform(.001,span) if scattered else .002+i*span/count
            a=int(at*rate)
            d=r.uniform(.36,1.1)*decay
            m=min(n-a,int(6*d*rate))
            if m<=0:continue
            u=np.arange(m)/rate
            pitch=r.uniform(lo,hi)
            amp=r.uniform(.22,1.1)
            y[a:a+m]+=amp*np.exp(-u/d)*(1-np.exp(-u/.00035))*(.56*r.standard_normal(m)+np.sin(6.283185*pitch*u*(1-.41*u/d)))
        return y
    low,mid,air=wind(56,212),wind(280,1380),wind(1900,6700)
    if k==0:
        y=np.zeros(n)
        for i in range(5):
            a=.32*i
            y+=burst(a,.014,.086)*(.29*mid+.16*air+.41*low)+.38*sweep(a,1425+i*46,210,.102)
        y+=.4*cracks(42,1.44,1440,5600,.004)
    elif k in (1,6,16):
        # Oxygen drawn in, turbulent flame front, snapping embers, low impact.
        y=(low+.38*mid+.09*air)*(.7+.21*np.sin(31*t)+.12*np.sin(59*t))
        coal=cracks(105,length*.94,650,4020,.009)
        if k==16:
            y=(y+.57*coal)*(.07+.94*(t/length)**1.8)
        elif k==1:
            y=y*burst(.01,.072,.39)+.26*coal*burst(.05,.12,.88)+.34*sweep(.01,173,46,.27)
        else:
            y=1.4*y*burst(0,.003,.29)+.46*coal*burst(0,.05,.61)+.78*sweep(0,183,54,.18)+.27*air*burst(0,.002,.04)
    elif k in (2,7):
        y=.4*mid*burst(0,.09,.58)+.21*air*burst(0,.018,.45)
        y+=.59*cracks(42 if k==2 else 20,length*.64,910,5400,.012)
        for a in ([0,.087,.206,.368] if k==2 else [0,.031,.117]):
            y+=(low+.6*air)*burst(a,.0005,.04)+.43*sweep(a,2450,164,.058)+.24*sweep(a,930,147,.18)
        for i in range(17):
            a=r.uniform(.034,length*.7)
            freq=r.uniform(1230,5210)
            y+=.12*sweep(a,freq,freq*.971,r.uniform(.09,.3))
    elif k==3:
        y=(.14*mid+.053*air+.07*low)*burst(0,.18,.82)
        for j in range(44):
            a=r.uniform(0,1.63)
            p=r.uniform(360,1580)
            y+=r.uniform(.09,.45)*sweep(a,p,p*r.uniform(1.33,2.06),r.uniform(.023,.067))
        for a,p in [(0,490),(.28,655),(.51,735),(.82,980)]:
            y+=.128*sweep(a,p,p*1.007,.51,.063)
    elif k in (4,9):
        y=(low*.65+mid*.31+air*.087)*burst(.003,.002,.077 if k==9 else .19)
        for i,p in enumerate([328,654,917,1645,2301,3460,5120]):
            a=i*(.001 if k==9 else .021)
            y+=.41/(1+i*.33)*sweep(a,p*1.013,p,.19 if k==9 else .55)
        y+=.22*cracks(9,.13,1770,3670,.014)
    elif k==15:
        y=((.31*low+.15*mid+.033*air)+.17*np.sin(6.283185*(138*t+347*t*t))+.38*cracks(25,.63,1100,5500,.005))*(t/length)**.9
    else:
        y=.86*sweep(.001,280,63,.102)+(.5*mid+.41*low+.26*air)*burst(0,.002,.088)+.4*cracks(12,.075,970,5170,.007)
    y-=y.mean()
    dry=y.copy()
    for delay,mix in [(.032,.115),(.083,.075),(.129,.046)]:
        offset=int(delay*rate)
        y[offset:]+=dry[:-offset]*mix
    y*=np.minimum(1,t/.003)*np.clip((length-t)/.102,0,1)
    y=np.tanh(.45*y/max(.01,np.quantile(abs(y),.98)))
    return np.int16(np.clip(y*29200,-32766,32766))
for k,length in {0:1.69,1:1.17,2:1.74,3:2.04,4:1.48,5:.42,6:1.14,7:.76,9:.67,15:.65,16:.95}.items():
    pcm=render(k,length)
    with wave.open(str(out/('Cue%d.wav'%k)),'wb') as w:
        w.setparams((1,2,rate,0,'NONE','NONE'))
        w.writeframes(pcm.tobytes())
