import numpy as np
from scipy.linalg import solve_banded
a=14.5; n=2.68; m=1-1/n; tr=0.045; ts=0.43; Ks=8.2e-5; dphi=ts-tr
Se=lambda h:(1+(a*np.maximum(-h,0))**n)**(-m)   # h pressure head (neg suction)
K=lambda h: (lambda S: Ks*np.sqrt(S)*(1-(1-S**(1/m))**m)**2)(Se(h))
th=lambda h: tr+dphi*Se(h)
L=0.3;N=60;dz=L/N;z=(np.arange(N)+0.5)*dz
h=np.full(N,-0.6); t=0; dt=0.01
outs=[30,60,120,300,600,1800,3600,3*3600,6*3600,24*3600]; oi=0
while oi<len(outs):
    hn=h.copy(); th0=th(h); ok=False
    for it in range(50):
        Kc=K(hn); Kf=0.5*(Kc[1:]+Kc[:-1]); Kb=0.5*(Kc[0]+Ks)
        # Newton-like with numerical C
        eps=1e-6; C=(th(hn+eps)-th(hn-eps))/(2*eps)+1e-7
        dg=C/dt; lo=np.zeros(N); up=np.zeros(N); b=C*hn/dt-(th(hn)-th0)/dt
        dg[1:]+=Kf/dz**2; lo[1:]=-Kf/dz**2; b[1:]-=Kf/dz
        dg[:-1]+=Kf/dz**2; up[:-1]=-Kf/dz**2; b[:-1]+=Kf/dz
        dg[0]+=2*Kb/dz**2; b[0]-=Kb/dz
        ab=np.zeros((3,N)); ab[0,1:]=up[:-1]; ab[1]=dg; ab[2,:-1]=lo[1:]
        hnew=solve_banded((1,1),ab,b)
        if np.max(abs(hnew-hn))<1e-7: hn=hnew; ok=True; break
        hn=hnew
    if not ok or not np.all(np.isfinite(hn)): dt*=0.5; continue
    # mass balance check not needed; accept
    h=hn; t+=dt; dt=min(dt*1.15,20.0)
    if t>=outs[oi]:
        S=Se(h); print(f"t={t/60:7.1f} min  z(Se>0.5)={z[S>0.5].max()*100 if (S>0.5).any() else 0:.1f}cm  z(Se>0.2)={z[S>0.2].max()*100 if (S>0.2).any() else 0:.1f}cm  Se@10cm={np.interp(0.1,z,S):.3f} Se@20cm={np.interp(0.2,z,S):.3f} Se@30cm={S[-1]:.3f}",flush=True); oi+=1
print("init Se",Se(np.array([-0.6])))
