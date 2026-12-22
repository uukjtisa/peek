"""Makes res/data/speeds.json: how fast home internet is in each country and worldwide.

  python scripts/speed-standards.py <fixed tiles .parquet> <ne_10m_admin_0_countries.geojson> 2026-Q3

Ookla's open data (https://github.com/teamookla/ookla-open-data, CC BY-NC-SA 4.0) gives the average of the tests made in
each area of about 600 m, not the tests themselves. Two readings of it bracket the truth:
  areas    every area, by how often it was tested. Too high and too even: a few fast lines lift an average.
  devices  areas where one device tested, which are single results, weighted by how many devices are around. Too low.
Their mix (MIX, on a logarithmic scale) is fitted to the medians Ookla publishes for 114 countries, and each country is then
moved onto its own published median (speed-medians.csv). Countries: Natural Earth (public domain).
Needs pyarrow, numpy and Pillow.
"""
import json, sys
import numpy as np, pyarrow.parquet as pq
from PIL import Image, ImageDraw

tiles, borders, when = sys.argv[1:4]
STEP, POINTS = 20, [5, 10, 25, 50, 75, 90, 95]          # cells per degree; the percentiles kept
img = Image.new('I', (360 * STEP, 180 * STEP), 0); draw = ImageDraw.Draw(img); codes = ['']
for f in sorted(json.load(open(borders, encoding='utf-8'))['features'], key=lambda f: -(f['properties'].get('POP_EST') or 0)):
    p = f['properties']; code = p.get('ISO_A2_EH') or p.get('ISO_A2')
    if not code or code == '-99': continue
    codes.append(code); g = f['geometry']
    for poly in g['coordinates'] if g['type'] == 'MultiPolygon' else [g['coordinates']]:
        draw.polygon([((x + 180) * STEP, (90 - y) * STEP) for x, y in poly[0]], fill=len(codes) - 1, outline=len(codes) - 1)
grid = np.array(img)
for _ in range(4):                                       # coasts and small islands: the nearest land within about 20 km
    for axis in (0, 1):
        for way in (1, -1): near = np.roll(grid, way, axis); grid = np.where(grid == 0, near, grid)
t = pq.read_table(tiles, columns=['quadkey', 'avg_d_kbps', 'avg_u_kbps', 'avg_lat_ms', 'tests', 'devices'])
q = np.array(t['quadkey'].to_pylist(), dtype='S16').view('S1').reshape(-1, 16).astype(np.int64)
x = np.zeros(len(q), np.int64); y = x.copy()
for k in range(16): x = x * 2 + (q[:, k] & 1); y = y * 2 + (q[:, k] >> 1)
lon = (x + .5) / 65536 * 360 - 180; lat = np.degrees(np.arctan(np.sinh(np.pi * (1 - 2 * (y + .5) / 65536))))
land = grid[np.clip(((90 - lat) * STEP).astype(int), 0, grid.shape[0] - 1), np.clip(((lon + 180) * STEP).astype(int), 0, grid.shape[1] - 1)]
n = t['tests'].to_numpy(); devices = t['devices'].to_numpy(); values = [t['avg_d_kbps'].to_numpy() / 1000, t['avg_u_kbps'].to_numpy() / 1000, t['avg_lat_ms'].to_numpy().astype(float)]
near = (x >> 4) * (1 << 20) + (y >> 4)                   # about 10 km around

def at(a, w): o = np.argsort(a); a, c = a[o], np.cumsum(w[o]); return np.array([max(a[min(len(a) - 1, np.searchsorted(c, c[-1] * p / 100))], .1) for p in POINTS])
def readings(mask):
    one = devices[mask] == 1; _, inv = np.unique(near[mask], return_inverse=True); around = np.bincount(inv, devices[mask]); singles = np.bincount(inv, one); w = (around / np.maximum(singles, 1))[inv] * one; ok = w > 0
    return [(at(v[mask], n[mask]), at(v[mask][ok], w[ok])) for v in values]
published = {}; newest = {}
for l in open('scripts/speed-medians.csv', encoding='utf-8'):
    if l[0] != '#': c, m = l.strip().split(','); (newest if c[0:1] == '@' else published)[c.lstrip('@')] = float(m)
places = {}
for i in range(len(codes)):
    m = land == i if i else np.ones(len(n), bool); tests = int(n[m].sum())
    if tests >= 3000 and (m & (devices == 1)).sum() >= 100: places[codes[i]] = (tests, readings(m))
mid = POINTS.index(50); grown = newest['PH'] / published['PH']; known = [c for c in places if c in published]
def mix(k, a, b): return a ** k * b ** (1 - k)
def off(k): return np.array([np.log(mix(k, *places[c][1][0])[mid] / (published[c] * grown)) for c in known])
MIX = min(np.arange(0, 1.001, .01), key=lambda k: np.median(np.abs(off(k)))); e = np.exp(np.abs(off(MIX))) - 1
print(f'{len(places) - 1} countries, {len(known)} with a published median. Mix {MIX:.2f}: before correction the middle error is {np.median(e):.0%}, 9 in 10 within {np.quantile(e, .9):.0%}')
out = {}
for c, (tests, r) in places.items():
    v = [mix(MIX, *k) for k in r]; real = newest.get(c) or (published[c] * grown if c in published else 0); fix = real / v[0][mid] if real else 1
    v[0] = v[0] * fix; v[1] = v[1] * fix; out[c] = {'tests': tests, 'checked': bool(real), 'v': [[round(float(z), 1 if z < 100 else 0) for z in k] for k in v]}
json.dump({'from': when, 'points': POINTS, 'places': out}, open('res/data/speeds.json', 'w', encoding='utf-8', newline='\n'), separators=(',', ':'))
for c in ('', 'PH', 'US', 'SG', 'IN', 'DE', 'ID'): print(c or 'world', out[c])
