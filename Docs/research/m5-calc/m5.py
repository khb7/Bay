import numpy as np
a=14.5; n=2.68; m=1-1/n; tr=0.045; ts=0.43; Ks=8.2e-5; dphi=ts-tr
def Se_of_h(h): # h suction head m (>=0)
    return (1+(a*np.maximum(h,0))**n)**(-m)
def h_of_Se(S):
    S=np.clip(S,1e-9,1); return (S**(-1/m)-1)**(1/n)/a
def K(S):
    S=np.clip(S,0,1); return Ks*np.sqrt(S)*(1-(1-S**(1/m))**m)**2
def C(h): # dtheta/dh
    h=np.maximum(h,1e-9); return dphi*m*n*a*(a*h)**(n-1)*(1+(a*h)**n)**(-m-1)
def D(S):
    h=h_of_Se(S); return K(S)/C(h)
print("m",m)
print("== hydrostatic Se(z) above water table ==")
for z in [0.02,0.05,0.069,0.1,0.15,0.2,0.3,0.4,0.5,1.0]:
    S=Se_of_h(z); print(f"z={z:.3f} m Se={S:.3f} theta={tr+dphi*S:.3f} S_deg={(tr+dphi*S)/ts:.3f}")
print("== K, D vs Se ==")
for S in [0.02,0.05,0.1,0.2,0.3,0.5,0.7,0.9,0.99]:
    print(f"Se={S:.2f} h={h_of_Se(S)*100:.1f} cm K={K(S):.2e} m/s D={D(S):.2e} m2/s")
print("== suction stress sigma_s=Se*psi (kPa), psi=rho g h ==")
for S in [0.005,0.01,0.02,0.05,0.1,0.2,0.3,0.4,0.5,0.6,0.7,0.8,0.9,0.95,0.99]:
    print(f"Se={S:.3f} psi={9.81*h_of_Se(S):.2f} kPa sigma_s={S*9.81*h_of_Se(S):.3f} kPa")
Ss=np.linspace(1e-4,0.9999,200000); ss=Ss*9.81*h_of_Se(Ss); i=ss.argmax(); print("max sigma_s",ss[i],"at Se",Ss[i])
# where sigma_s falls to half max on low side
lo=Ss[:i][np.argmin(abs(ss[:i]-ss[i]/2))]; hi=Ss[i:][np.argmin(abs(ss[i:]-ss[i]/2))]; print("half-max Se low",lo,"high",hi)

# ---- 1D Richards, mixed form, implicit Picard, h as pressure head (negative=suction)
def richards(L,N,h0,bot,top_flux,tend,outs):
    dz=L/N; z=(np.arange(N)+0.5)*dz  # z up from bottom
    h=h0(z).astype(float); t=0; dt=0.1; res={}
    th=lambda h: tr+dphi*Se_of_h(-h)
    Kh=lambda h: K(Se_of_h(-h))
    Ch=lambda h: C(-h)+1e-9
    oi=0
    while t<tend:
        hn=h.copy(); thold=th(h)
        for it in range(30):
            Kc=Kh(hn); Kf=0.5*(Kc[1:]+Kc[:-1])  # interior faces
            A=np.zeros((N,N)); b=np.zeros(N); Cc=Ch(hn)
            for i in range(N):
                A[i,i]=Cc[i]/dt; b[i]=Cc[i]*hn[i]/dt-(th(hn[i])-thold[i])/dt
                if i>0: A[i,i]+=Kf[i-1]/dz**2; A[i,i-1]-=Kf[i-1]/dz**2; b[i]-=Kf[i-1]/dz
                if i<N-1: A[i,i]+=Kf[i]/dz**2; A[i,i+1]-=Kf[i]/dz**2; b[i]+=Kf[i]/dz
            # bottom
            if bot=='wt':  # h=0 at z=0
                A[0,0]+=2*Kc[0]/dz**2; b[0]+=2*Kc[0]*0/dz**2 - Kc[0]/dz
            elif bot=='free': b[0]-=Kc[0]/dz  # unit gradient outflow
            elif bot=='seep': # outflow only if h>=0 -> approximate: h_bot=0 if hn[0]>-? use no flow when suction
                if hn[0]>-0.0: A[0,0]+=2*Kc[0]/dz**2; b[0]-=Kc[0]/dz
            # top flux (evap positive out)
            b[-1]-=top_flux/dz
            hnew=np.linalg.solve(A,b)
            if np.max(abs(hnew-hn))<1e-5: hn=hnew; break
            hn=hnew
        h=hn; t+=dt; dt=min(dt*1.1,60.0)
        while oi<len(outs) and t>=outs[oi]:
            S=Se_of_h(-h); res[outs[oi]]=(S[0],S[len(S)//2],S[-1],np.mean(S)); oi+=1
    return res
import sys
L=0.3; N=30
print("== drainage 30cm, initially saturated, water table at base ==")
r=richards(L,N,lambda z: 0*z,'wt',0,6*3600,[10,60,300,600,1800,3600,3*3600,6*3600])
for k,v in r.items(): print(f"t={k/60:.1f} min Se bot/mid/top/mean = {v[0]:.2f} {v[1]:.2f} {v[2]:.2f} {v[3]:.2f}")
print("== drainage 30cm, sat, seepage-face bottom (on free-draining base) ==")
r=richards(L,N,lambda z: 0*z,'seep',0,6*3600,[10,60,300,600,1800,3600,3*3600,6*3600])
for k,v in r.items(): print(f"t={k/60:.1f} min Se bot/mid/top/mean = {v[0]:.2f} {v[1]:.2f} {v[2]:.2f} {v[3]:.2f}")
print("== drainage 30cm, sat, unit-gradient free drainage bottom ==")
r=richards(L,N,lambda z: 0*z,'free',0,24*3600,[10,60,300,600,1800,3600,3*3600,6*3600,24*3600])
for k,v in r.items(): print(f"t={k/60:.1f} min Se bot/mid/top/mean = {v[0]:.2f} {v[1]:.2f} {v[2]:.2f} {v[3]:.2f}")
print("== capillary rise: 30cm dry column (h=-3 m) on water table ==")
r=richards(L,N,lambda z: -3+0*z,'wt',0,24*3600,[10,60,300,600,1800,3600,3*3600,6*3600,24*3600])
for k,v in r.items(): print(f"t={k/60:.1f} min Se bot/mid/top/mean = {v[0]:.2f} {v[1]:.2f} {v[2]:.2f} {v[3]:.2f}")
