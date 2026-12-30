"""Reduce a short volume rendering to tile maps for the four video banks."""
import numpy as np
from PIL import Image

FRAMES = 24
WORDS = 128


def film(path):
    # These are premultiplied RGB and opacity, matching the 16:11 shot.
    def load(t):
        image = np.fromfile(path/f'{t:04d}.rgba',dtype=np.uint8).reshape(165,240,4)
        plate = Image.fromarray(image,'RGBa').resize((80,46),Image.Resampling.BOX)
        return np.array(plate, dtype=np.float32)[18:45]/255

    result = []
    y,x = np.mgrid[0:27,0:80]
    for i in range(FRAMES):
        # Two moving exposures overlap at the splice so the trailing
        # billow carries on across the loop boundary.
        p = load(120+4*i)
        if i>=16:
            a = (i-15)/9.
            p = p*(1-a) + load(24+4*i)*a
        # Screen-locked fade at the picture edges and in front of the bore.
        d = p[:,:,:3].mean(axis=2)*16.45 + 1.2*p[:,:,3]
        # Preserve the rolls in the low-contrast middle of the plume.
        # Compensate for the loss of local shading at four-pixel scale.
        surround = np.pad(d,4,mode='edge')
        local = sum(surround[4+j:31+j,4+k:84+k]
                    for j in (-3,0,3) for k in (-4,0,4))/9
        d += 1.85*(d-local)
        d *= np.clip(y/5,0,1)*np.clip((27-y)/2,0,1)
        d *= np.clip(.015+((x-16)/27)**2+((y-8)/10)**2, 0, 1.)
        d *= 1 - .44*np.exp(-((x-66)/11)**2-((y-8)/9)**2)
        d *= np.clip(.35+y/18,.4,1.)
        result.append(np.clip(d,0,15))
    return np.array(result)


def dictionary(frames):
    # 4x3 samples in a tile. Each sample represents four adjacent pixels
    # in all four Tandy memory banks. Share a dictionary across the film.
    patches = frames.reshape(FRAMES,9,3,20,4).transpose(0,1,3,2,4).reshape(-1,12)
    centers = [np.zeros(12)]
    distances = np.full(len(patches),1e6)
    for _ in range(1,WORDS):
        distances = np.minimum(distances,((patches-centers[-1])**2).sum(axis=1))
        centers.append(patches[distances.argmax()].copy())
    centers = np.array(centers)
    for step in range(12):
        # Assign in small batches to bound offline memory use.
        labels = np.concatenate([((part[:,None,:]-centers)**2).sum(axis=2).argmin(axis=1)
                                 for part in np.array_split(patches,32)])
        for n in range(1,WORDS):
            p = patches[labels==n]
            if len(p):
                centers[n] = p.mean(axis=0)
        if step==10:
            centers = centers.round()
    return centers.round().astype('uint8'),labels.astype('uint8').reshape(FRAMES,9,20)


def fog_palette(f):
    # A transparent mask preserves the moving wheel behind the cloud.
    order = [[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
    f.write('static const Word fog_tint[16][8] = {\n')
    for level in range(16):
        tint = []
        cover = round(level*16/15)
        for row in order:
            ink = mask = 0
            for bit,threshold in zip([4,0,12,8],row):
                if threshold >= cover:
                    mask |= 15 << bit
                else:
                    code = 7 if threshold < level*.82 else 8
                    if level>12:
                        code = 15 if threshold < (level-12)*1.6 else 7
                    ink |= code << bit
            tint.extend([mask,ink])
        f.write('{'+','.join(map(str,tint))+'},\n')
    f.write('};\n')


def encode(path,f,table):
    frames = film(path)
    tiles,maps = dictionary(frames)
    # All four mask and color pairs share one 16-byte lookup per level.
    fog_palette(f)
    table(f,'smoke_tiles',(tiles*16).tobytes())
    table(f,'smoke_movie',maps[::2].tobytes()+maps[1::2].tobytes(),maps.size//2)
    print('smoke',len(maps),'frames,',maps.size+tiles.size,'bytes')


if __name__ == '__main__':
    # A sustained slide fills the whole shot, then repeats. Real-time
    # duration, spread and fade depend on slip from the live drivetrain.
    for tick in range(216):
        print(tick/60,min(1,tick/20.),min(1,tick/72.),float(tick>=24),1)
