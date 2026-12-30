"""Offline gas and tire smoke for the wheel camera. No runtime floating point."""
import numpy as np


def ease(t):
    t = np.clip(t,0,1)
    return t*t*(3-2*t)


def noise(x,y,seed):
    """Smooth, repeatable value noise. One seed per octave."""
    table = np.random.RandomState(seed).uniform(-1,1,(128,128))
    ix,iy = np.floor(x).astype(int),np.floor(y).astype(int)
    fx,fy = ease(x-ix),ease(y-iy)
    top = (1-fx)*table[iy%128,ix%128] + fx*table[iy%128,(ix+1)%128]
    bot = (1-fx)*table[(iy+1)%128,ix%128] + fx*table[(iy+1)%128,(ix+1)%128]
    return top*(1-fy) + bot*fy


def stream(x,y,t,length):
    """Projected flame down the outlet axis. A cold blue inner cone
    precedes the hotter, expanding combustion gases. Advect turbulence
    out of the bore, increasing the breakup with distance.
    Coordinates here are in the 320 x 182 picture, before the HUD.
    """
    dist = 91.5-x
    u = dist/length
    v = (y-101.5-0.035*dist)/17.
    growth = ease((dist+5)/60)
    a = dist/25.-t
    bend = noise(a*0.7,v*0.69+t*.15,177)
    rag = (noise(a*1.25,v*2.3+.21*t,111)*.61 +
           noise(a*2.47,v*4.1+bend,41)*.39 +
           noise(a*4.93,v*8.13,144)*.26)
    v = v + (.06+.18*growth)*bend + .19*growth*rag
    u = u + .074*rag + .15*bend*growth
    width = .82-.31*ease(u*3.4)+.52*ease((u-.28)*2.85)
    # Turbulent mantle with an increasingly ragged tip.
    r = np.sqrt((v/width)**2 + (np.minimum(0,dist)/10.8)**2)
    edge = r + (.06+.33*growth)*rag
    core = ease((1.02-edge)*2.6)
    base = np.exp(-r*r*1.39)
    tail = 1-ease((u+.25*r-.74+.18*rag)/.44)
    blue = 1-ease((u+.16*r-.22+.06*bend)*4.)
    yellow = ease((u-.18+.19*(1-r))*3.7)
    # Hot rolling pockets and cooler filaments between them.
    hot = ease((.78-edge+.5*rag)*1.95) * (.8+.39*rag)
    energy = (core*.68+.28*base)*tail*(1-.29*blue+.22*rag)
    glow = .3*base*(1-ease((u-.53)*1.3))
    color = np.stack([.095*blue+yellow*(1.31+hot), .22*blue+.35*yellow+hot*.59,
                      blue*.97+yellow*.06+hot*.33],axis=-1)
    a = np.clip(1.13*energy,0,1)
    light = color*(a+glow)[...,None]
    return light,a


def flare(cold,lit,t,length,flash):
    """A matched light pass gives the chrome real blue and amber reflections."""
    h,w = cold.shape[:2]
    x = (np.arange(w)*320./w)[None,:]
    y = (np.arange(h)*182./h)[:,None]
    xlim,y0,y1 = int(w*.40),int(h*.315),int(h*.813)
    light,opacity = stream(x[:,:xlim],y[y0:y1],t,length)
    out = (cold*(1.-flash) + lit*flash).astype(float)
    bore = out[y0:y1,:xlim]
    bore[:] = bore*(1-opacity[...,None]) + 255*light
    return np.clip(out,0,255).astype('uint8')


def idle_frames():
    """Two overlapping, rising exhaust puffs. Each packed nibble is
    the opacity of one 4x4 Tandy cell. One loop per visible pulse."""
    y,x = np.mgrid[78:116:4,2:96:4]
    film=[]
    for tick in range(8):
        den = np.zeros_like(x,dtype=float)
        for t in (tick/8.,1+tick/8.,2+tick/8.):
            u = (x-89+38*t)/(7+11*t)
            v = (y-102+3*t*t)/(5+5.3*t)
            angle = 2.35*t+np.hypot(u,v)
            u1=u+.29*np.cos(angle+.94*v)
            v1=v+.32*np.sin(angle+2*u)
            w = noise(2.1*u1+t,1.75*v1,11)
            r = (np.hypot(u1,v1)+.24*w)
            fade = ease((2.55-t)*.98)*ease((t+.12)*3.6)
            den += (1-ease((r-.08)*.86))*fade*(10-t*1.9)
        opacity=np.rint(np.clip(den,0,10)).astype('uint8')
        film.append((opacity[:,::2]<<4)|opacity[:,1::2])
    return np.array(film)
