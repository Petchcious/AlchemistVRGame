"""Bake three linear masks (opacity, heat, highlight) per frame. Requires numpy and Pillow."""
import numpy as np
from PIL import Image
from pathlib import Path

N = 256
y,x = np.mgrid[1:-1:256j,-1:1:256j]
atlas = np.zeros((N*8,N*8,3), np.uint8)
def sat(z):
    return np.clip(z,0,1)
def noise(x,y,t):
    return (.46*np.sin(8*x+t)*np.sin(9*y-2*t)+.28*np.cos(15*y+12*x+t)
            +.16*np.sin(27*x-20*y+3*t)+.1*np.sin(47*y+42*x-t))
def bake(i,alpha,heat,white):
    frame = np.stack([alpha*sat((.99-np.maximum(abs(x),abs(y)))*24),heat,white],2)
    a,b = divmod(i,8)
    atlas[a*N:a*N+N,b*N:b*N+N] = np.uint8(255*sat(frame))
for i in range(32):
    t=i/31
    grow=1-(1-min(1,t*3.9))**3
    v=y+.24-.46*t
    r=np.hypot(x,v)
    a=np.arctan2(v,x)
    n=noise(x,v,4*t)
    theta=a+1.65*r-4*t
    lobe=np.sin(7*theta+.85*np.sin(3*a))*.075+np.cos(12*theta-1.3)*.036
    spike=sat(np.cos(10*theta+np.sin(6*a)))**12
    radius=(.54+lobe+.20*spike)*(.13+.87*grow)
    f=radius-r+.12*n-.52*t**2
    # Break into upward curling shreds after the flash.
    f=np.minimum(f,.74-1.34*t+.46*r+.38*n+.25*v)
    arc=.034-abs(r-(.73+.075*np.sin(4*theta))*grow)
    f=np.maximum(f,np.minimum(arc,.09*np.sin(theta*3+1)-t*.27+.05))
    bake(i,sat(f*70+.5)*sat((1-t)*6),sat((f+.065*n-.012)*28),sat((f+.09*n-.06-.16*t)*22))
    v=y+.43-.81*t
    f=-np.ones_like(x)
    for j in range(10):
        a=j*2.4
        u=x-(.15+.29*t)*np.cos(a)-.09*np.sin(4*t+3*v)
        w=v-(.12+.19*t)*np.sin(a)-.06*np.sin(j+4*t)
        f=np.maximum(f,(.16+.21*t+.07*np.cos(j)) - np.hypot(u,w))
    f+=noise(x,v,2*t)*.117+noise(x*1.8,v*1.7,t)*.046
    bake(i+32,sat((f+.06)*8)*sat((1-t)*2.4)*sat(t*6),
         sat(.64-f*1.6+v*.43+.31*noise(x,v,3*t)),sat((.09-f)*10))
Image.fromarray(atlas).save(Path(__file__).with_name('T_BlastFrames.png'))
