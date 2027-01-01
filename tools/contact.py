"""Bake F7 brake lamps, the silhouette and a narrow under-tire light pass.

The base car stays in pipeart.h. Only the newly uncovered parts of the
Bloodshot floor and the difference between the two stop lamp exposures
are needed to move it. See PIPE.md for the render command.
"""
from pathlib import Path
import sys
import re
import numpy as np
import bakepipe as pipe


def table(f, name, data):
    f.write('static const Byte ' + name + '[] = {\n')
    for i in range(0, len(data), 24):
        f.write(','.join(map(str, data[i:i+24])) + ',\n')
    f.write('};\n')


def lamps(f, base, braking):
    # Use the same 18-sample reference exposure and camera as the base.
    # Suppress path noise outside the narrow tail light.
    y, x = np.indices(base.shape[:2])
    glow = braking[:,:,1].astype(int) - base[:,:,1]
    hot = (glow > 27) & (x < 180) & (y < 54) & (braking[:,:,0] > 216)
    a, b = pipe.palette(base), pipe.palette(braking)
    b[hot & (glow>83)] = 15
    b[hot & (glow>44) & (glow<=83)] = 12
    patch = pipe.pack(np.where(hot, a ^ b, 0).astype(np.uint8))
    spans = pipe.spans(patch != 0)
    data = []
    for row, start, n in spans:
        assert row >= 6 and start+n <= 90
        data.extend([row, start, n])
        data.extend(patch[row,start:start+n])
    table(f,'brake_lens',data)

    # The CGA palette is nonlinear. Bake the difference after mapping
    # both exposures to their native pens, four pixels per byte.
    pen = np.array([0,0,1,1,2,2,2,3,1,1,3,1,2,2,2,3],dtype=np.uint8)
    ink = np.where(hot, pen[a] ^ pen[b], 0).astype(np.uint8)
    packed = (ink[:,::4]<<6) | (ink[:,1::4]<<4) | (ink[:,2::4]<<2) | ink[:,3::4]
    data = []
    for row, start, n in pipe.spans(packed != 0):
        data.extend([row,start,n])
        data.extend(packed[row,start:start+n])
    f.write('#ifdef CGA_CAR\n')
    table(f,'brake4',data)
    f.write('#endif\n')


def underside(f, airborne, graze):
    # Bottom of each occupied byte column traced on f0. Include the
    # outermost tread run, the far tire and the dark underside of the sill.
    columns = np.arange(160)
    feet = np.rint(np.interp(columns,
        [0,6,14,19,23,28,32,36,37,44,45,72,78,83,89,96,103,114,122,128,132,135,139,143,146,149,159],
        [153,154,154,153,151,148,144,137,136,136,141,141,144,150,157,161,164,166,167,167,166,164,159,152,144,136,136])).astype(int)
    # The packed animation includes a few dark guard pixels outside the
    # nominal outline. They must move with their tread block too.
    text = Path(__file__).resolve().parents[1].joinpath('pipeart.h').read_text()
    data = re.search(r'tread_runs\[\] = \{([^}]+)',text)[1]
    for y,x,w in np.fromstring(data.rstrip(',\n'), dtype=int, sep=',').reshape(-1,3):
        feet[4*x:4*(x+w)] = np.maximum(feet[4*x:4*(x+w)],y)
    row, col = np.indices(airborne.shape[:2])
    # Grade the two Bloodshot exposures only in the revealed gap.
    # The blue strip just beyond the axle catches the asphalt behind
    # the tread. Feather the ends and keep the contact shadow dark.
    weight = np.interp(col,[0,23,43,66,103,135,172,211,248,273,303],
                           [.114,.156,.12,.036,0,.005,.08,.39,.73,.58,0])
    peak = np.interp(col,[0,90,162,230,256,285],[151,151,157,160.5,161,158])
    blend = weight * np.clip(1-((row-peak)/4.8)**2,0,1) * 0.78
    light = np.maximum(graze.astype(float)-airborne,0)
    floor = airborne + blend[:,:,None]*light * [0.96,1.0,1.07]
    # The pale backdrop seen through the far sill is not lit road.
    # Keep the aperture in shade like the original compressed plate.
    floor *= np.interp(col,[52,65,98,122],[1,.27,.27,1])[:,:,None]
    asphalt = pipe.pack(pipe.palette(np.clip(floor,0,255),57))
    start = int(feet.min())+1
    f.write('#define FULL_ROWS %d\n' % start)
    runs, low = [], []
    # Transfer the upper rows in full. At the bottom the car occupies
    # one or two shorter spans per row. They are visited in either direction.
    for y in range(start,feet.max()+1):
        transitions = np.diff(np.r_[False,feet>=y,False].astype(int))
        for a,b in zip(np.where(transitions==1)[0],np.where(transitions==-1)[0]):
            runs.extend([y,a,b-a])
    table(f,'car_runs',runs)
    for a in np.flatnonzero(np.r_[True,np.diff(feet)!=0]):
        b = a+1
        while b<160 and feet[b]==feet[a]:
            b += 1
        low.extend([feet[a],a,b-a])
    table(f,'foot_runs',low)
    # A lifted wheel only ever uncovers these eight additional rows.
    pavement = asphalt[feet[None,:]-np.arange(8)[:,None],columns]
    assert pavement.shape == (8,160) and np.any(pavement[:,114:132])
    table(f,'under_tire',pavement.ravel())


def bake(source,target):
    def shot(i):
        return pipe.shrink(pipe.read(source/f'f{i}.png'))
    with target.open('w', encoding='ascii') as f:
        f.write('/* Baked by tools/contact.py from Bloodshot frames 0, 60, 63 and 65. */\n')
        lamps(f,shot(0),shot(60))
        underside(f,shot(63),shot(65))


if __name__ == '__main__':
    bake(Path(sys.argv[1]),Path(sys.argv[2]))
