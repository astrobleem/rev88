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
    """Integrate an expanding blue jet, hot core and torn outer tongues.
    Work in picture pixels. The elliptical near edge stays inside the lip.
    """
    d = 66.5-x
    u = d/length
    travel = np.maximum(0,d)
    grow = ease(travel/49.)
    a = travel/15.-t
    center = 102.5+.051*travel-.0016*travel**2
    bend = noise(a*.66,t*.49,177)
    v = (y-center-grow*(6*bend+2*np.sin(.23*travel-3*t)))/13.
    curl = noise(a*1.1,v*1.9+t*.52,111)
    eddy = noise(a*2.3+curl,v*3.7-bend,41)
    fine = noise(a*4.9,v*7.8+t,144)
    rag = .55*curl+.29*eddy+.16*fine
    width = .94-.39*ease(travel/17.)+.51*ease((travel-13)/30.)
    r = np.hypot(v/width,np.minimum(0,d)/9.8)
    edge = r+(.07+.54*grow)*rag
    # Expand and split the flame envelope as it gets farther from the pipe.
    end = u+.26*r+grow*(.23*curl+.14*eddy+.095*fine)
    tail = 1-ease((end-.70)/.37)
    veil = np.exp(-1.64*r*r)*tail
    core = ease((1.04-edge)*3.8)*tail
    blue = 1-ease((travel+6*rag+6*r-9)/14.)
    heat = ease((.90-edge+.27*eddy+.3*curl)*2.2)*tail
    white = ease((.58-edge+.22*curl+.16*fine)*2.4)*tail
    amber = np.stack([1.16*core+.30*veil, .25*core+.57*heat+.28*white,
                      .038*core+.10*heat+.65*white],axis=-1)
    cone = np.stack([.16*core+.47*white, .33*core+.60*heat,
                     .70*core+.56*veil],axis=-1)
    alpha = np.clip(.93*core+.39*veil,0,1)
    return amber*(1-blue[...,None])+cone*blue[...,None],alpha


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
            u = (x-65+32*t)/(7+11*t)
            v = (y-103+3*t*t)/(5+5.3*t)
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
