import sys; sys.path.insert(0,'.')
from ex import *
L=0.3;N=30
T=[60,300,600,1800,3600,3*3600,6*3600,24*3600,72*3600]
for name,S0,bot in [("drain WT base",SMAX,'wt'),("drain free-bottom",SMAX,'free'),("rise from Se=0.01, WT base",0.01,'wt')]:
    print("==",name,flush=True)
    for t,S in run(L,N,S0,bot,0,T[-1],T):
        z=(np.arange(N)+0.5)*L/N
        print(f"t={t/60:7.0f} min Se bot {S[0]:.3f} mid {S[N//2]:.3f} top {S[-1]:.3f} mean {S.mean():.3f}  z(Se>0.5)={z[S>0.5].max()*100 if (S>0.5).any() else 0:.1f}cm z(Se>0.1)={z[S>0.1].max()*100 if (S>0.1).any() else 0:.1f}cm",flush=True)
