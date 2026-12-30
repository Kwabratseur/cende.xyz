"""The logo: J is warm, the outside of the house is cold, and the bands between are
isotherms of the steady heat equation. Writes logo.svg and, for small sizes, icon.svg.
Needs numpy, scipy and contourpy; run it in static/. Not part of the build."""
import numpy as np
from scipy.sparse import csr_matrix
from scipy.sparse.linalg import spsolve
from contourpy import contour_generator
Q=4; n=64*Q; y,x=np.mgrid[0:n,0:n]/Q
house=[(32,5.5),(59,27.5),(59,59),(5,59),(5,27.5)]
def inside(P):
    r=np.ones_like(x,bool)
    for (a,b),(c,d) in zip(P,P[1:]+P[:1]): r&=((c-a)*(y-b)-(d-b)*(x-a))>=0
    return r
def run(w,top,right,bottom,rad,levels):
    # J: a stem down from (right, top), half a circle of radius rad to the left
    cy=bottom-rad; cx=right-rad
    d=np.hypot(x-right,y-np.clip(y,top,cy)); ring=np.abs(np.hypot(x-cx,y-cy)-rad); ring[y<cy]=99
    end=np.hypot(x-(right-2*rad),y-np.clip(y,cy-2.5,cy)); J=np.minimum(np.minimum(d,ring),end)<=w/2
    ins=inside(house); free=ins&~J; idx=-np.ones((n,n),int); idx[free]=np.arange(free.sum())
    ys,xs=np.nonzero(free); rows=[];cols=[];val=[];b=np.zeros(len(ys)); me=idx[ys,xs]
    for dy,dx in((0,1),(0,-1),(1,0),(-1,0)):
        Y,X=ys+dy,xs+dx; k=idx[Y,X]; m=k>=0; rows+=[me[m]];cols+=[k[m]];val+=[-np.ones(m.sum())]; b[me[~m]]+=J[Y,X][~m]
    rows+=[me];cols+=[me];val+=[4*np.ones(len(me))]
    T=np.where(J,1.,0.); T[free]=spsolve(csr_matrix((np.concatenate(val),(np.concatenate(rows),np.concatenate(cols)))),b)
    out=[]
    for l in levels:
        c=max(contour_generator(x,y,T).lines(l),key=len)[:-1]
        s=np.r_[0,np.cumsum(np.hypot(*np.diff(np.r_[c,c[:1]],axis=0).T))]; N=30
        t=np.linspace(0,s[-1],N,endpoint=False); p=np.c_[np.interp(t,s,np.r_[c[:,0],c[0,0]]),np.interp(t,s,np.r_[c[:,1],c[0,1]])]
        q=(np.roll(p,-1,0)-np.roll(p,1,0))/6; f=lambda v:f'{v[0]:.1f} {v[1]:.1f}'
        out.append('M'+f(p[0])+''.join(f'C{f(p[i]+q[i])} {f(p[(i+1)%N]-q[(i+1)%N])} {f(p[(i+1)%N])}' for i in range(N))+'Z')
    j=f'M{right} {top}V{cy}a{rad} {rad} 0 0 1-{2*rad} 0v-2.5'
    return out,j
HP='M32 8L56 27.500V56H8V27.500Z'
def svg(w,top,right,bottom,rad,levels,col,base):
    iso,j=run(w,top,right,bottom,rad,levels)
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><path d="{HP}" fill="{base}" stroke="{base}" stroke-width="7" stroke-linejoin="round"/>'+''.join(f'<path d="{p}" fill="{c}"/>' for p,c in zip(iso,col))+f'<path d="{j}" fill="none" stroke="#0b2326" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"/></svg>\n'
open('logo.svg','w').write(svg(8,22,40,49,9,(.17,.36,.56,.78),('#8e5a52','#b8654f','#ec7c54','#ffc874'),'#5f474b'))
open('icon.svg','w').write(svg(9.5,21,41.5,50.5,9.5,(.42,),('#ffc874',),'#ec7c54'))
