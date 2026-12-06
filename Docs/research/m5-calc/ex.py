import numpy as np,sys
a=14.5; n=2.68; m=1-1/n; tr=0.045; ts=0.43; Ks=8.2e-5; dphi=ts-tr
SMAX=0.98
def h_of_Se(S): S=np.clip(S,1e-6,SMAX); return (S**(-1/m)-1)**(1/n)/a
def K(S): S=np.clip(S,0,1); return Ks*np.sqrt(S)*(1-(1-S**(1/m))**m)**2
def D(S):
    S=np.clip(S,1e-6,SMAX); h=h_of_Se(S); C=dphi*m*n*a*(a*h)**(n-1)*(1+(a*h)**n)**(-m-1); return K(S)/C
def run(L,N,S0,bot,E,tend,outs,Emax_flux_limited=True):
    dz=L/N; S=np.full(N,S0) if np.isscalar(S0) else S0.copy(); t=0; oi=0; res=[]
    while t<tend:
        Dm=D(S).max(); dt=min(0.4*dz*dz/Dm, 0.4*dz*dphi/K(S).max(), 60.0)
        h=h_of_Se(S); Kc=K(S); Kf=np.sqrt(Kc[1:]*Kc[:-1]) # geometric mean (drainage tail)
        Kf=0.5*(Kc[1:]+Kc[:-1])
        q=np.zeros(N+1)  # upward flux at faces, index 0 bottom
        q[1:-1]=-Kf*((-h[1:]+h[:-1])/dz+1)  # pressure head p=-h
        if bot=='wt': q[0]=-0.5*(Kc[0]+K(SMAX))*((-h[0]-0)/(dz/2)+1)
        elif bot=='free': q[0]=-Kc[0]
        else: q[0]=0
        # evaporation: potential E, limited by what top cell can deliver (flux-limited by Se>~0)
        qt=E if S[-1]>0.005 else 0.0
        q[-1]=qt
        S=S+dt*(q[:-1]-q[1:])/dz/dphi; S=np.clip(S,0,SMAX); t+=dt
        while oi<len(outs) and t>=outs[oi]:
            res.append((outs[oi],S.copy())); oi+=1
    return res
