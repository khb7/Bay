import sys; sys.path.insert(0,'.')
from ex import *
L=0.3;N=30; z=(np.arange(N)+0.5)*L/N
def rep(res,unit=60,u='min'):
    for t,S in res:
        print(f"t={t/unit:7.1f} {u} Se bot {S[0]:.3f} mid {S[N//2]:.3f} top {S[-1]:.3f} mean {S.mean():.3f} z(Se>0.5)={z[S>0.5].max()*100 if (S>0.5).any() else 0:.1f}cm z(Se>0.1)={z[S>0.1].max()*100 if (S>0.1).any() else 0:.1f}cm",flush=True)
print("== rise from Se=0.01, WT base"); rep(run(L,N,0.01,'wt',0,72*3600,[30,60,120,300,600,1800,3600,3*3600,24*3600,72*3600]))
Seq=np.clip((1+(a*z)**n)**(-m),0,SMAX)
for E in [5,15]:
    print(f"== evap {E} mm/day top only, start eq-on-WT profile, no-flow base (castle cut from ground)")
    rep(run(L,N,Seq,'none',E*1e-3/86400,10*86400,[3600,6*3600,86400,2*86400,4*86400,7*86400,10*86400]),3600,'h')
