"""Narrabeen · Collaroy 근해 부이 (12–15 m) 방향 분산 통계 — fix-list F4, papers D-M7-46.

자료: Kinsela et al. (2024) NSW Nearshore Wave Buoy Data, AODN doi 10.26198/jtsf-sh87 (CC BY 4.0,
"NSW nearshore wave buoy data were collected, processed and provided by the NSW DCCEEW").
WAVE-PARAMETERS netCDF 를 imos-data S3 (Department_of_Planning_and_Environment-New_South_Wales/WAVE-BUOYS/DELAYED/WAVE-PARAMETERS/{NARRABEEN,COLLAROY})
에서 받아 csv/buoy/ 에 둔다 (커밋 안 함). h5py 필요.
WPDS = 첨두 주파수 방향 분산 · WMDS = 평균 방향 분산 (°). QC 1 만.
사용: python tools_buoy.py
"""
import glob
import os
import h5py
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
D = {}
for fn in sorted(glob.glob(os.path.join(HERE, 'csv', 'buoy', '*.nc'))):
    f = h5py.File(fn, 'r')
    site = 'NARRABEEN' if 'NARRABEEN' in fn else 'COLLAROY'
    m = f['WAVE_quality_control'][:] == 1
    for k in ('WSSH', 'WPPE', 'WPDS', 'WMDS', 'WPDI'):
        D.setdefault(site, {}).setdefault(k, []).append(f[k][:].astype(float)[m])
for s, d in D.items():
    d = {k: np.concatenate(v) for k, v in d.items()}
    ok = np.isfinite(d['WPDS']) & (d['WPDS'] > 0) & (d['WPDS'] < 90) & np.isfinite(d['WPPE'])
    print(f'== {s} n={ok.sum()}')
    for name, mm in [('all', ok), ('Tp>=8', ok & (d['WPPE'] >= 8)),
                     ('Tp 8-11 Hs 0.6-1.4 (평상 너울)', ok & (d['WPPE'] >= 8) & (d['WPPE'] <= 11) & (d['WSSH'] >= 0.6) & (d['WSSH'] <= 1.4)),
                     ('Tp<6 (풍파)', ok & (d['WPPE'] < 6)), ('Tp 4-6 Hs>1', ok & (d['WPPE'] >= 4) & (d['WPPE'] < 6) & (d['WSSH'] > 1)),
                     ('Hs>2.5 (폭풍)', ok & (d['WSSH'] > 2.5))]:
        if not mm.sum():
            continue
        p = np.percentile(d['WPDS'][mm], [25, 50, 75])
        q = np.percentile(d['WMDS'][mm], [25, 50, 75])
        print(f'  {name:30s} n={mm.sum():6d}  WPDS {p[0]:.0f}/{p[1]:.0f}/{p[2]:.0f}°  WMDS {q[0]:.0f}/{q[1]:.0f}/{q[2]:.0f}°  WPDI 중앙 {np.median(d["WPDI"][mm]):.0f}°')
