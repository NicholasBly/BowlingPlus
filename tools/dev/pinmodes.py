# Free-free Euler-Bernoulli beam with a bowling pin's profile (USBC: 15 in tall; diameters by height), maple.
# Kept for its mode shapes (where along the pin a hit moves each mode most). Its frequencies (1.6 / 5.7 / 6.8 /
# 12.4 kHz) are a bare solid maple beam's: a real pin's Surlyn coat and hollow core bring them down and damp the high
# ones away, so PinAudio.h took its tones from the game's recorded pins (tools/dev/audio_report.py; the pin sounds are
# on the branch research-pin-sounds, docs/PIN_SOUNDS.md).
import numpy as np, scipy.linalg as sl
inch=0.0254
# (height in, diameter in) - approximate USBC pin profile
prof=[(0,2.031),(0.75,2.828),(2.25,3.906),(3.375,4.510),(4.5,4.766),(5.875,4.563),(7.25,3.703),(8.625,2.472),(9.375,2.0),(10.0,1.797),(10.875,1.870),(11.75,2.094),(12.625,2.406),(13.5,2.547),(14.375,2.253),(14.625,1.8),(15.0,0.9)]
h=np.array([p[0] for p in prof])*inch; d=np.array([p[1] for p in prof])*inch
N=300; L=15*inch; x=np.linspace(0,L,N); dx=x[1]-x[0]
D=np.interp(x,h,d); A=np.pi*D**2/4; I=np.pi*D**4/64
E=12.6e9; rho=705.0
mass=np.sum(rho*A)*dx
print("solid maple mass %.2f kg (real pin 1.53-1.64 kg)"%mass)
# FEM with Hermite beam elements
ne=N-1; ndof=2*N
K=np.zeros((ndof,ndof)); M=np.zeros((ndof,ndof))
for e in range(ne):
    l=dx; Ie=(I[e]+I[e+1])/2; Ae=(A[e]+A[e+1])/2
    k=E*Ie/l**3*np.array([[12,6*l,-12,6*l],[6*l,4*l*l,-6*l,2*l*l],[-12,-6*l,12,-6*l],[6*l,2*l*l,-6*l,4*l*l]])
    m=rho*Ae*l/420*np.array([[156,22*l,54,-13*l],[22*l,4*l*l,13*l,-3*l*l],[54,13*l,156,-22*l],[-13*l,-3*l*l,-22*l,4*l*l]])
    idx=[2*e,2*e+1,2*e+2,2*e+3]
    K[np.ix_(idx,idx)]+=k; M[np.ix_(idx,idx)]+=m
w2,V=sl.eigh(K,M)
f=np.sqrt(np.abs(w2))/(2*np.pi)
bend=[(fi,V[0::2,i]) for i,fi in enumerate(f) if fi>50][:6]
print("bending modes Hz:", [round(b[0]) for b in bend])
# longitudinal (rod): -d/dx(EA du/dx) = w^2 rho A u, free-free
Kl=np.zeros((N,N)); Ml=np.zeros((N,N))
for e in range(ne):
    Ae=(A[e]+A[e+1])/2
    Kl[np.ix_([e,e+1],[e,e+1])]+=E*Ae/dx*np.array([[1,-1],[-1,1]])
    Ml[np.ix_([e,e+1],[e,e+1])]+=rho*Ae*dx/6*np.array([[2,1],[1,2]])
w2l,Vl=sl.eigh(Kl,Ml); fl=np.sqrt(np.abs(w2l))/(2*np.pi)
print("longitudinal modes Hz:", [round(v) for v in fl[1:4]])
# mode shape amplitudes at a few heights (for where a hit excites each mode)
for (fi,v) in bend[:4]:
    v=v/np.max(np.abs(v)); print(" %5d Hz shape at 0,2,4.5,7,10,13.5 in:"%fi, [round(float(np.interp(z*inch,x,v)),2) for z in (0,2,4.5,7,10,13.5)])
np.save('/tmp/pa/x.npy',x)
