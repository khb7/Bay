"""쇄파대 통계 — trend-check C14 (고조파 전이) · C21 (파속) · C24 (파고 분포) 를 한 번에.

입력: Saved/MeshRuns/waves_<tag>_row.bin (안쪽 5 cm 격자 4 칸마다) · _rowo.bin (바깥 25 cm, 칸마다). 0.1 s, 120 s 이후.
기준 (papers D-M7-15 · 24 · 25):
  C14  0.05–0.5 Hz 안 대역 몫 — 저주파 0.05–0.07 · 첨두 fp ± 30 % · 고주파 > 1.3 fp. 얕아지며 고주파 몫 ↑, 내측은 거의 균일,
       저주파 (subharmonic) 절대량 성장 (Sénéchal 2001).
  C21  2 m 떨어진 두 점 수위 상호상관 지연 → c/√(g h). 쇄파대 평균 1.14 (Tissier 2011 △) · 1.05–1.2, solitary √(1+H/h) 상한 (Catalán & Haller 2008).
  C24  영하향교차 개별 파고 H1/3 · H1/10 / Hrms. Battjes & Groenendijk 2000: 얕아지면 꼬리 잘림 (H1/3/Hrms 1.41 → 1.30).
h = 평균 수위 − 처음 바닥 (tools_surfgamma 의 bed, SG_A · SG_SL 환경변수).
사용: python tools_surfstats.py <tag> [fp]   (fp 기본: 스펙트럼 첨두)
"""
import importlib.util
import os
import sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('sg', os.path.join(HERE, 'tools_surfgamma.py'))
sg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sg)
DT, G = 0.1, 9.81
DEPTHS = [3.0, 2.0, 1.5, 1.0, 0.7, 0.45]


def load(tag):
    ri = np.fromfile(sg.D + f'waves_{tag}_row.bin', dtype=np.float32).reshape(-1, 168)
    ro = np.fromfile(sg.D + f'waves_{tag}_rowo.bin', dtype=np.float32)
    ro = ro.reshape(ri.shape[0], -1)
    xi = np.arange(168) * 4 * 0.05
    xo = np.arange(ro.shape[1]) * 0.25 + 0.125
    return ri, xi, ro, xo


def series_at(ri, xi, ro, xo, h_target):
    """h 목표에 가장 가까운 점 (안쪽 격자 x < 33 m 우선) 과 2 m 바다 쪽 점."""
    best = None
    for grid, R, X, dx in (('in', ri, xi, 0.2), ('out', ro, xo, 0.25)):
        hb = R.mean(0) - sg.bed(X)
        for k in range(len(X)):
            if grid == 'out' and X[k] < 33.0:
                continue
            if grid == 'in' and X[k] > 31.0:
                continue
            d = abs(hb[k] - h_target)
            if best is None or d < best[0]:
                best = (d, grid, R, X, k, dx)
    _, grid, R, X, k, dx = best
    k2 = min(k + int(round(2.0 / dx)), len(X) - 1)
    return grid, X[k], R[:, k].astype(float), R[:, k2].astype(float), X[k2] - X[k]


def bandpass(e, lo, hi):
    n = len(e)
    F = np.fft.rfft(e - e.mean())
    f = np.fft.rfftfreq(n, DT)
    return np.fft.irfft(np.where((f >= lo) & (f <= hi), F, 0), n), f, np.abs(F) ** 2


def waves_zd(e):
    s = np.sign(e)
    zd = np.where((s[:-1] > 0) & (s[1:] <= 0))[0]
    return np.array([e[a:b].max() - e[a:b].min() for a, b in zip(zd[:-1], zd[1:]) if b - a > 2])


def main():
    tag = sys.argv[1]
    ri, xi, ro, xo = load(tag)
    fp = float(sys.argv[2]) if len(sys.argv) > 2 else None
    if fp is None:
        e = ro[:, -40].astype(float)
        _, f, S = bandpass(e, 0.05, 0.5)
        m = (f > 0.05) & (f < 0.5)
        fp = f[m][np.argmax(np.convolve(S[m], np.ones(9) / 9, 'same'))]
    print(f'# {tag}  fp {fp:.3f} Hz (Tp {1 / fp:.1f} s)  — C14 몫 · C21 c/√gh · C24 H1/3 H1/10 /Hrms')
    print('grid    x     h    Hs   H/h | 저주파  첨두  고주파 Hs_sub | c/√gh solit | H1/3  H1/10  n')
    for ht in DEPTHS:
        grid, x, e, e2, sep = series_at(ri, xi, ro, xo, ht)
        h = e.mean() - float(sg.bed(np.array(x)))
        eb, f, S = bandpass(e, 0.05, 0.5)
        Hs = 4 * eb.std()
        m = (f >= 0.05) & (f <= 0.5)
        tot = S[m].sum()
        lo = S[(f >= 0.05) & (f < 0.07)].sum() / tot
        pk = S[(f >= 0.7 * fp) & (f <= 1.3 * fp)].sum() / tot
        hi = S[(f > 1.3 * fp) & (f <= 0.5)].sum() / tot
        hsub = 4 * np.sqrt(S[(f >= 0.05) & (f < 0.07)].sum() / tot) * eb.std()
        eb2, _, _ = bandpass(e2, 0.05, 0.5)
        lag = np.arange(-30, 31)
        cc = [np.corrcoef(eb[30:-30], np.roll(eb2, -L)[30:-30])[0, 1] for L in lag]
        L = lag[int(np.argmax(cc))]
        c = sep / (-L * DT) if L < 0 else np.nan   # 바다 쪽 (e2) 이 먼저 → e2 를 앞당겨야 맞음
        H = waves_zd(eb)
        Hrms = np.sqrt((H ** 2).mean()) if len(H) else np.nan
        Hs_ = np.sort(H)[::-1]
        h13 = Hs_[:max(1, len(H) // 3)].mean() / Hrms
        h110 = Hs_[:max(1, len(H) // 10)].mean() / Hrms
        print('%-4s %6.1f %5.2f %5.2f %5.2f | %5.2f %5.2f %5.2f  %5.2f | %5.2f %5.2f | %5.2f %5.2f %4d' % (
            grid, x, h, Hs, Hs / h, lo, pk, hi, hsub, c / np.sqrt(G * h), np.sqrt(1 + Hs / h), h13, h110, len(H)))


if __name__ == '__main__':
    main()
