"""Offline art pass for the DOS and Win16 F7 view. See tools/PIPE.md.

The regular Watcom build uses the checked-in color tables and needs
neither Bloodshot nor the Python image packages used for baking.
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image
import dash
from combustion import flare, idle_frames
import smoke

PALETTE = np.array([
    (0,0,0),(0,0,170),(0,170,0),(0,170,170),
    (170,0,0),(170,0,170),(170,85,0),(170,170,170),
    (85,85,85),(85,85,255),(85,255,85),(85,255,255),
    (255,85,85),(255,85,255),(255,255,85),(255,255,255)], dtype=np.uint8)


def palette(pixels, dither=51):
    """Use fixed screen-space thresholds to keep static details steady."""
    rgb = pixels.astype(float)
    y,x = np.indices(rgb.shape[:2])
    pattern = np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])
    d = (pattern[y%4,x%4]-7.5)/16
    luma = rgb.mean(axis=2,keepdims=True)
    # Open up the tread grooves in the four values of black to white.
    # Keep the hot paint and speculars on a separate curve.
    tire = ((x>146)&(x<228)&(y>10)&(y<166))[:,:,None]
    toe = np.interp(luma,[0,17,49,81,128,170,214,255],[0,3,51,92,149,192,237,255])
    stop = np.interp(luma,[0,6,14,23,40,76,190],[0,0,9,42,75,113,210])
    chroma = np.ptp(rgb,axis=2,keepdims=True)
    tint = np.clip((chroma-48)/55,0,1)
    cold = np.clip((rgb[:,:,2:3]-rgb[:,:,0:1]-12)/32,0,1)
    lit = np.where(tire,stop,toe) + (rgb-luma)*(1.0+1.35*cold)
    warm = (luma-125)*1.2 + 117 + (rgb-luma)*1.16
    rgb = (1-tint)*lit + tint*warm + dither*d[:,:,None]
    rgb = np.clip(rgb,0,255)
    cost = [np.sum((rgb-p)**2 * [1,1.23,0.84],axis=2) for p in PALETTE]
    return np.argmin(cost,axis=0).astype(np.uint8)


def read(path):
    with Image.open(path) as frame:
        if frame.size not in ((1280,880),(640,440)):
            raise ValueError(f"Unexpected render size {frame.size} in {path}")
        return np.asarray(frame.convert('RGB').resize((640,440),Image.Resampling.LANCZOS))


def shrink(img):
    return np.asarray(Image.fromarray(img).resize((320,182),Image.Resampling.LANCZOS))


def pack(img):
    """One byte per pair of 4-bit Tandy pixels."""
    return (img[:,::2]<<4) | img[:,1::2]


def spans(mask):
    """Record active runs once for the entire loop, in screen order."""
    spans = []
    for y, row in enumerate(mask):
        xs = np.flatnonzero(row)
        if not len(xs):
            continue
        for run in np.split(xs, np.flatnonzero(np.diff(xs)>5)+1):
            spans.append((int(y),int(run[0]),int(run[-1]-run[0]+1)))
    return spans


def layer(name, frames, mask, f):
    paths = spans(mask)
    unit = 320//mask.shape[1]
    assert paths and all((x+w)*unit<=320 for y,x,w in paths)
    ys, xs = np.where(mask)
    f.write(f'#define {name.upper()}_BOX {unit*xs.min()},{ys.min()},'
            f'{unit*(xs.max()-xs.min()+1)},{ys.max()-ys.min()+1}\n')
    size = sum(w for y,x,w in paths)
    assert size * len(frames) < 32768
    data = b''.join(im[y,x:x+w].tobytes() for im in frames for y,x,w in paths)
    lines = bytes(b for run in paths for b in run)
    print(name, len(paths),'runs',len(frames),'frames',size,'bytes/frame')
    f.write(f'#define {name}_bytes {size}\n')
    far_table(f,name+'_runs', lines)
    if name=='flare':
        # Each stream is independent. A skipped flash needs no catch-up.
        starts = []
        stream = bytearray()
        for pos in range(0,len(data),size):
            starts.append(len(stream))
            stream.extend(dash.encode(data[pos:pos+size]))
        # Stock W16 needs room to page in its file I/O routines.
        f.write('static const Word flare_offset[] = {\n')
        f.write(','.join(map(str,starts[:5]))+',\n#ifndef REV_W16\n')
        f.write(','.join(map(str,starts[5:]))+',\n#endif\n};\n')
        far_table(f,'flare_frames',stream,starts[5])
        f.write('#define flare_count (sizeof(flare_offset)/sizeof(Word))\n')
    else:
        far_table(f,name+'_frames', data)
        f.write(f'#define {name}_count (sizeof({name}_frames)/{name}_bytes)\n')


def far_table(f, name, data, limit=None):
    # Keep the wheel bank separate so stock W16 can fit its file I/O
    # overlay into fragmented conventional memory.
    bank = 'FILM_BANK' if name.startswith(('tread_', 'rim_', 'roller_')) else '__far'
    f.write(f'static const unsigned char {bank} {name}[] = {{\n')
    def emit(block):
        for at in range(0,len(block),24):
            f.write(','.join(map(str,block[at:at+24]))+',\n')
    emit(data[:limit])
    if limit is not None:
        f.write('#ifndef REV_W16\n')
        emit(data[limit:])
        f.write('#endif\n')
    f.write('};\n')

def shutter(images):
    """Integrate linear light over a moving wheel, with a short bright
    highlight at the front of the exposure. Keep the housing stationary."""
    p = np.asarray(images,dtype=np.float32)**2.2
    wide = np.stack([p[(i+np.arange(-6,4))%24].mean(axis=0) for i in range(0,24,6)])
    tight = np.stack([p[(i+np.arange(-1,2))%24].mean(axis=0) for i in range(0,24,6)])
    return np.rint((p.mean(axis=0)*.095 + wide*.41 + tight*.495)**(1/2.2)).astype(np.uint8)


def witness():
    """Project the tire paint line onto the sidewall of the 3D mesh."""
    def unit(a):
        return a/np.linalg.norm(a)
    eye = np.array([1.12,.165,1.61])
    fwd = unit(np.array([-.188,.34,.185])-eye)
    side = unit(np.cross(fwd,[0,1,0]))
    up = unit(np.cross(side,fwd))
    t = (np.arange(256)-32)*(2*np.pi/256)
    arc = np.stack([t*0+.16, .348+.268*np.cos(t), -.268*np.sin(t)],axis=1)-eye
    zoom = .5/np.tan(np.deg2rad(24.2/2))/(arc@fwd)
    x = 80 + 110*zoom*(arc@side)
    y = 91 - 182*zoom*(arc@up)
    return np.floor(np.stack([x,y],axis=1)).astype(np.uint8)


def body_edges():
    """At each scanline, the body occupies the outer ends of the row.
    Leave clearance around the rolling tread and paint line at full load.
    Coordinates are in packed bytes. The final row is a sentinel.
    """
    y = np.arange(133)
    left = np.interp(y,[0,4,9,17,28,44,62,70,76,80,81,131,132],
                       [129,123,119,114,110,106,103,103,92,84,72,72,0])
    right = np.interp(y,[0,6,12,18,26,42,59,117,118],
                        [129,135,141,144,148,152,154,154,160])
    return np.rint(left).astype('uint8'),np.rint(right).astype('uint8')


def roller(source, f):
    """Bake the dyno cradle, including its fixed pillow block and shields.
    The near drum turns 3x as fast as the tire. Project a crossing grip
    bar at each exposure. Rows of grouped colors survive 4-color CGA.
    """
    plate = shrink(read(source/'f35.png'))
    # Hot safety paint, with a continuous yellow and black stripe even
    # when the machine cannot preserve the fine paint reflections.
    ink = palette(plate, 32)
    r,g,b = plate.transpose(2,0,1).astype(int)
    y,x = np.indices(ink.shape)
    stripe = (r>101)&(r>g+16)&(g>b+12)&(y>=140)
    ink[stripe] = np.where(g[stripe]>81,14,6)
    far_table(f,'roller_bed',dash.banks(pack(ink[136:182]).tobytes()))
    # The drum steps 3.75 degrees per rib exposure. An axial rib rotates
    # down towards the viewer. Projection compresses spacing near the top.
    eye = np.array([1.12,.165,1.61])
    fwd = np.array([-.188,.34,.185])-eye
    fwd /= np.linalg.norm(fwd)
    side = np.cross(fwd,[0,1,0])
    side /= np.linalg.norm(side)
    up = np.cross(side,fwd)
    runs=[]
    for i in range(8):
        a = np.pi*np.arange(12)/6+i*np.pi/48
        pts = np.stack([np.full_like(a,.048), .116*np.cos(a), .307+.116*np.sin(a)],axis=1)-eye
        yp = 91 - 91*(pts@up)/np.tan(np.deg2rad(24.2/2))/(pts@fwd)
        rows = sorted(yp[(yp>144)&(yp<169)&(np.sin(a)>0)].astype(int))
        assert len(rows) <= 3
        runs += rows+[0]*(3-len(rows))
    far_table(f,'roller_ribs',bytes(runs))


def bake(source, fumes, target):
    # Full angular period of six spokes and four times the tread period.
    plates = [read(source/f'f{i}.png') for i in range(25)]
    images = [shrink(s) for s in plates[:24]]
    f0 = palette(images[0])
    y,x = np.indices(f0.shape)
    level = np.array([im.mean(axis=2) for im in images])
    delta = np.ptp(level,axis=0)

    left,right = body_edges()
    # Black and dark grey tread. Restrict changes to the blocks to keep
    # the fender, chrome and sidewall clear of tracer noise.
    lugs = ((x>=145)&(x<208+(y-86)**2/144) & (y>=10)&(y<=165)
            & ((x>=168)|(y>=67)) & (delta>7))
    mask = lugs.reshape(182,40,8).any(axis=2)
    clearance = np.interp(np.arange(182)-5,np.arange(len(left)),left)
    mask &= 4*np.arange(40)[None,:] >= clearance[:,None]
    mask &= (images[0].max(axis=2)<135).reshape(182,40,8).all(axis=2)
    # At high speed the crosscuts nearly disappear, while the channels
    # running around the whole tire stay in sharp focus.
    rolling = [palette(images[i])!=0 for i in [0,2,4]]
    mean = level.mean(axis=0)
    for i in [0,2,4]:
        signal = (mean*.62 + .38*level[i])[...,None]
        fast = np.broadcast_to(signal,(182,320,3)).astype(np.uint8)
        rolling.append(palette(fast)!=0)
    tires = [np.packbits(im,axis=1) for im in rolling]
    mask &= np.ptp(tires,axis=0)>0

    # Reuse four silver ramp values for the machined faces. Two bits
    # per pixel also leave room on the floppy for the hot exposures.
    samples = [images[i] for i in [0,6,12,18]] + list(shutter(images))
    colors = []
    for n,im in enumerate(samples):
        d = ((x%2)*2+(y%2)*3)%4
        luma = im.mean(axis=2)
        if n>=4:
            # Retain a traveling silver arc even in the 4-shade bank.
            luma = (luma-123)*1.38+123
        ramp = np.clip((luma + (d-1.5)*12 + 28)//75,0,3)
        colors.append(ramp.astype(np.uint8))
    spokes = [(c[:,0::4]<<6)|(c[:,1::4]<<4)|(c[:,2::4]<<2)|c[:,3::4] for c in colors]
    hub = (((x-263)/26)**2 + ((y-87)/44)**2 < 1) & (delta>18)
    rim_mask = hub.reshape(182,80,4).any(axis=2) & (np.ptp(spokes,axis=0)>0)

    # Each jet includes the cold mouth, blue cone and reflected light.
    gas = [f0]
    variations = [images[0]]
    for i,length in enumerate([48,85,108,74,101,80]):
        jet = flare(plates[0],plates[24],.61*i,length,.20+.75*length/110.)
        variations.append(shrink(jet))
        gas.append(palette(variations[-1]))
    jets = [pack(im) for im in gas]
    # Reject faint changes to static chrome. They cost more in span
    # headers and scattered writes than they add at 16 colors.
    energy = np.ptp(variations,axis=0).max(axis=2)
    plume = (x<110) & (y>=75) & (y<132) & (energy>38)
    jet_mask = plume.reshape(182,160,2).any(axis=2) & (np.ptp(jets,axis=0)>0)

    # The idle plume covers the cold mouth and the shaded underbody.
    vapor = dash.encode(pack(f0[76:116,:96]).tobytes())

    # Always install the three patches on entry. Blank the covered
    # portions of the background before compression.
    for active,unit in ((mask,8),(rim_mask,4),(jet_mask,2)):
        for row,col,width in spans(active):
            f0[row,col*unit:(col+width)*unit] = 0

    dash.rect(0,0,319,199,0)
    dash.line(0,182,319,182,3)
    dash.text(8,189,'GEAR',7)
    dash.text(96,189,'RPM',7)
    dash.key(274,189,'F7')
    dash.text(292,189,'BACK',7)
    canvas = np.asarray(dash.screen,dtype=np.uint8)
    canvas[:182] = f0
    packed = pack(canvas)
    with target.open('w',encoding='ascii') as f:
        f.write('/* Generated by tools/bakepipe.py from tools/revpipe.blood. */\n')
        for name,start,end in [('pipe_top',0,72),('pipe_bottom',72,180),('pipe_bar',180,200)]:
            far_table(f,name,dash.banks(packed[start:end].tobytes()))
        far_table(f,'body_left',left.tobytes())
        far_table(f,'body_right',right.tobytes())
        far_table(f,'mark_arc',witness().tobytes())
        far_table(f,'vapor_bg',vapor)
        far_table(f,'vapor_levels',idle_frames().tobytes())
        smoke.encode(fumes,f,far_table)
        roller(source, f)
        layer('tread',tires,mask,f)
        layer('rim',spokes,rim_mask,f)
        layer('flare',jets,jet_mask,f)


if __name__ == '__main__':
    if len(sys.argv)!=4:
        sys.exit('usage: python3 tools/bakepipe.py PLATE_DIRECTORY VOLUME_DIRECTORY pipeart.h')
    bake(Path(sys.argv[1]),Path(sys.argv[2]),Path(sys.argv[3]))
