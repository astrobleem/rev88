"""Check the generated artwork against the 16-bit display layout."""
import io
import re
import sys
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import dash


def unpack(stream, length):
    result = bytearray()
    while len(result) < length:
        tag = next(stream)
        if tag & 128:
            distance = ((tag & 15) << 8) + next(stream) + 1
            assert len(result) >= distance
            count = 3 + ((tag >> 4) & 7)
            if count == 10:
                count += next(stream)
            for _ in range(count):
                result.append(result[-distance])
        else:
            result.extend(next(stream) for _ in range(tag + 1))
    assert len(result) == length
    return bytes(result)


def decode(data, lines=200):
    """Expand four consecutive streams into the 8 KiB banks, then scan out."""
    video = bytearray(32768)
    stream = iter(data)
    for bank in range(4):
        start = 8192*bank
        size = 160*len(range(bank, lines, 4))
        assert size <= 8192
        video[start:start+size] = unpack(stream, size)
    assert next(stream, None) is None
    rows = (8192*(y%4)+160*(y//4) for y in range(lines))
    return b''.join(video[at:at+160] for at in rows)


def check_needles():
    # Scanline ownership, both color nibbles and the needle's rectangle
    # must agree in every record read by REVGA's 8086 painter.
    for i in range(181):
        tip = dash.polar(-135 + 270*i/180, 39)
        data = dash.needle_path(tip)
        left, top, w, h = data[:4]
        wide, w = not w & 128, w & 127
        points = []
        for lo, hi in zip(data[4::2], data[5::2]):
            offset = lo + ((hi & 127) << 8)
            bank, at = divmod(offset, 8192)
            y, x = divmod(at, 160)
            points.append((2*x + (hi>>7), 4*y + bank))
        assert len(points) == (w if wide else h)
        assert tip in points
        for x,y in points:
            assert 0 <= left <= x <= x + (not wide) < left+w <= 320
            assert 0 <= top <= y <= y + wide < top+h <= 200
        assert len({x if wide else y for x,y in points}) == len(points)


def check_panels():
    dash.tuning()
    dash.dash()
    cockpit = dash.packed(0, 0, 320, 200)
    for image in (cockpit, bytes(range(256))*125, bytes(32000)):
        assert len(image) == 32000
        assert decode(dash.banks(image)) == image
    # Both halves must be independently decodable for CAR -> ENGINE.
    header, body = cockpit[:58*160], cockpit[58*160:]
    assert decode(dash.banks(header),58) + decode(dash.banks(body),142) == cockpit
    # Check the same compressed bytes that go into the CAR panel table.
    with patch.object(dash, 'table') as table:
        dash.vehicle(io.StringIO())
    (_, name, data), _ = table.call_args
    assert name == 'vehicle_panel'
    assert decode(data,58) == dash.packed(0, 0, 320, 58)


def read_art(path, w16):
    """Read the baked C data directly, without the offline renderer."""
    text = path.read_text()
    extra = r'#ifndef REV_W16\n([^#]+)#endif\n'
    text = re.sub(extra, '' if w16 else r'\1', text)
    sizes = {name: int(value) for name, value in
             re.findall(r'#define\s+(\w+)\s+(\d+)\b', text)}
    tables = {}
    for name, body in re.findall(r'(\w+)\[\]\s*=\s*\{([^}]*)\};', text):
        values = [int(i) for i in body.split(',') if i.strip()]
        tables[name] = values if name == 'flare_offset' else bytes(values)
    sizes.update(tread_count=6, rim_count=8, flare_count=5 if w16 else 7)
    return tables, sizes


def expand_tread(data):
    # Each pair of bits represents two packed 4-bit pixels, left first.
    inks = (0x00, 0x08, 0x80, 0x88)
    return bytes(inks[(v >> shift) & 3] for v in data for shift in (6, 4, 2, 0))


def layer(name, tables, sizes, used):
    runs = tables[name+'_runs']
    data = tables[name+'_frames']
    count, size = sizes[name+'_count'], sizes[name+'_bytes']
    assert runs and len(runs) % 3 == 0, name
    assert count > 1 and size > 0 and len(data) < 32768, name
    unit = dict(tread=4, rim=2, flare=1)[name]
    spans = []
    for y, x, w in zip(runs[::3], runs[1::3], runs[2::3]):
        assert y < 182 and w and (x+w)*unit <= 160, (name, y, x, w)
        start = y*160 + x*unit
        end = start + w*unit
        assert used.isdisjoint(range(start, end)), (name, y, x, w)
        used.update(range(start, end))
        spans.append((start, end))
    assert sum(end-start for start, end in spans) == size*unit, name
    if name == 'flare':
        offsets = tables['flare_offset'] + [len(data)]
        assert offsets[0] == 0 and len(offsets) == count+1
        frames = []
        for a, b in zip(offsets, offsets[1:]):
            assert a < b <= len(data)
            stream = iter(data[a:b])
            frames.append(unpack(stream, size))
            assert next(stream, None) is None
    else:
        assert len(data) == count*size
        frames = [data[i:i+size] for i in range(0, len(data), size)]
        if name == 'tread':
            frames = [expand_tread(frame) for frame in frames]
        else:
            inks = (0, 8, 7, 15)
            pairs = bytes(16*a+b for a in inks for b in inks)
            frames = [bytes(pairs[(v >> shift) & 15] for v in frame for shift in (4, 0))
                      for frame in frames]
    assert len(set(frames)) == count, name
    return spans, frames


def draw(screen, spans, frame):
    src = 0
    for start, end in spans:
        screen[start:end] = frame[src:src+end-start]
        src += end-start
    assert src == len(frame)


def check_contact(left, layers, arc, base):
    """Moving silhouette and all newly exposed pixels must agree."""
    data, sizes = read_art(ROOT / 'contact.h', False)
    cold = base[:72*160]
    hot = bytearray(cold)
    lamp = iter(data['brake_lens'])
    mask = set()
    for y in lamp:
        x, width = next(lamp), next(lamp)
        assert 6 <= y < 52 and 0 < width and x+width <= min(left[y],90)
        for col in range(x,x+width):
            delta = next(lamp)
            hot[160*y+col] ^= delta
            if delta:
                assert (col,y) not in mask
                mask.add((col,y))
    assert len(mask) > 100
    pen = [0,0,1,1,2,2,2,3,1,1,3,1,2,2,2,3]
    def cga(src):
        return bytearray(64*pen[a>>4] + 16*pen[a&15] + 4*pen[b>>4] + pen[b&15]
                         for a,b in zip(src[::2],src[1::2]))
    lit = cga(cold)
    lamp = iter(data['brake4'])
    for y in lamp:
        x, width = next(lamp), next(lamp)
        assert 6 <= y < 52 and 0 < width and x+width <= 45
        for col in range(x,x+width):
            lit[80*y+col] ^= next(lamp)
    assert lit == cga(hot)
    feet = []
    runs = data['foot_runs']
    assert len(runs) % 3 == 0
    for y,x,width in zip(runs[::3],runs[1::3],runs[2::3]):
        assert len(feet) == x and width > 0
        feet.extend([y]*width)
    first = sizes['FULL_ROWS']
    assert len(feet) == 160 and min(feet)+1 == first == 137 and max(feet) == 167
    # Check the illumination across columns as well as depth. A single
    # repeated asphalt sample loses the gap under the near wheel.
    gap = data['under_tire']
    assert len(gap) == 8*160
    near = {gap[y*160+x] for y in range(8) for x in range(106,132)}
    assert 0 in near and 0x88 in near and any(v & 0x11 for v in near)
    spans = data['car_runs']
    assert len(spans) % 3 == 0
    body = set()
    for y,x,width in zip(spans[::3],spans[1::3],spans[2::3]):
        assert first <= y < 168 and 0 < width and x+width <= 160
        for col in range(x,x+width):
            assert (col,y) not in body
            body.add((col,y))
    assert body == {(x,y) for x,foot in enumerate(feet) for y in range(first,foot+1)}
    for spans, _ in layers:
        for start,end in spans:
            assert all(k//160 <= feet[k%160] for k in range(start,end))
    assert all(y+1 <= feet[x] for x,y in zip(arc[::2],arc[1::2]))
    # Keep the two bottom rows the CGA compositor refreshes clear of
    # the strip of floor that is only repainted as the wheel rises.
    assert max(feet[:54]+feet[134:]) < 166


def check_pipe(w16):
    tables, sizes = read_art(ROOT / 'pipeart.h', w16)
    base = (decode(tables['pipe_top'], 72) + decode(tables['pipe_bottom'], 108)
            + decode(tables['pipe_bar'], 20))
    maps, tiles = tables['smoke_movie'], tables['smoke_tiles']
    frames = 12 if w16 else 24
    assert len(tiles) == 128*12 and not any(x%16 for x in tiles)
    assert len(maps) == frames*180 and max(maps) < 128
    assert len(set(maps[i:i+180] for i in range(0, len(maps), 180))) == frames
    assert sizes['flare_bytes'] <= 152*150-108*160-1536
    assert len(base) == 160*200
    bed = decode(tables['roller_bed'], 46)
    assert len(bed) == 46*160 and bed != base[136*160:182*160]
    ribs = tables['roller_ribs']
    assert len(ribs) == 3*8 and len({ribs[i:i+3] for i in range(0,24,3)}) == 8
    assert all(y == 0 or 144 <= y <= 169 for y in ribs)
    for i in range(0,len(ribs),3):
        live = [y for y in ribs[i:i+3] if y]
        assert all(b-a >= 4 for a,b in zip(live,live[1:]))
    left, right = tables['body_left'], tables['body_right']
    assert len(left) == len(right) == 133 and left[0] == right[0]
    assert left[-1] == 0 and right[-1] == 160
    assert all(a <= b for a,b in zip(left,right))
    assert list(left) == sorted(left,reverse=True)
    assert list(right) == sorted(right)

    def fixed(x, y):
        row = min(132, max(0, y-5))
        return left[row] <= x < right[row]

    screen = bytearray(base)
    used = set()
    layers = []
    for name in ('tread', 'rim', 'flare'):
        spans, frames = layer(name, tables, sizes, used)
        # All moving runs are blanked before compressing the still.
        assert not any(any(base[a:b]) for a,b in spans), name
        for start, end in spans:
            y, x = divmod(start,160)
            last = x + end-start-1
            if name == 'flare':
                assert y < 132 and last < left[y]
            else:
                assert fixed(x,y) and fixed(last,y)
        layers.append((spans, frames))
        draw(screen, spans, frames[0])
    cold = bytes(screen)
    # Eight columns of tread extend to the bumper. Each has five
    # rows that the regular compressed-suspension runs cannot cover.
    lip = tables['lip_top']
    strips = tables['lip_tread']
    assert len(lip) == 8 and len(strips) == 40*sizes['tread_count']
    for i,top in enumerate(lip):
        col = 72+4*i
        assert left[top] <= col and left[top-1] >= col+4
        for y in range(top,top+5):
            assert used.isdisjoint(range(y*160+col,y*160+col+4))
    assert len(set(strips[i:i+40] for i in range(0,len(strips),40))) == 6
    # Leave shadow between the metal collar and the tread at rest.
    assert all(not any(cold[y*160+63:y*160+71]) for y in range(94,111))
    # Every lit jet must reach the pipe mouth at (66, 102).
    spans, frames = layers[2]
    for frame in frames[1:]:
        lit = bytearray(cold)
        draw(lit, spans, frame)
        assert lit[102*160+33] != cold[102*160+33]
    assert len(tables['vapor_levels']) == 8*10*12
    vap = iter(tables['vapor_bg'])
    assert unpack(vap,1920) == b''.join(cold[y*160:y*160+48] for y in range(76,116))
    assert next(vap, None) is None
    arc = tables['mark_arc']
    assert len(arc) == 512
    # The fast CGA streak updates a conservative box about its midpoint.
    # Check every wrapping 4- and 20-sample window against that box.
    for n,rx,ry in ((4,1,4),(20,5,17)):
        for tip in range(256):
            c = 2*((tip-n//2+1) & 255)
            assert 0 <= arc[c]-rx and arc[c]+rx < 160
            assert 0 <= arc[c+1]-ry and arc[c+1]+ry+1 < 182
            for i in range(n):
                k = 2*((tip-i) & 255)
                assert abs(arc[k]-arc[c]) <= rx
                assert abs(arc[k+1]-arc[c+1]) <= ry
    for x, y in zip(arc[::2],arc[1::2]):
        assert x < 153 and y+1 < 180 and fixed(x,y)
        assert y+1 < 143 or x >= 108
        assert x+160*y not in used and x+160*(y+1) not in used
    check_contact(left,layers,arc,base)
    for spans, frames in layers:
        for frame in frames[1:]:
            before = bytes(screen)
            draw(screen, spans, frame)
            assert screen != before, name
    # Reset each loop from its last frame with the other layers still live.
    for spans, frames in reversed(layers):
        draw(screen, spans, frames[0])
    assert screen == cold


if __name__ == '__main__':
    check_panels()
    check_needles()
    check_pipe(False)
    check_pipe(True)
    print('Banked dashboard, CAR panel and F7 animation checks passed.')
