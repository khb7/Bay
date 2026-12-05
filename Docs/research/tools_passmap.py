"""perf-01 p4: Insights GPU CSV (r.RDG.Events=3, 이름이 'RDGEvent' 로만 나옴) 의 격자 패스를 코드 순서로 대응해 집계.
게임 화면 기본 조건 (-sandwaves -nest -morph -sus, 바깥 분산 · BreakMode 3 · 형태변화/지하수 없음, 안쪽 NSWE · morph · sus · borekb · 지하수).
SandGridGpu.cpp Run() 의 AddPass 순서 (Ts0/Ts1 람다는 GPU 이벤트 없음). 조건이 바뀌면 이 목록도 바꿔야 한다.
사용: python tools_passmap.py <gpu.csv> [--c3] [--fuse] [--c9] [--c11] [--probe] [--ab <cpu.csv>]   (--c11: 안쪽 ColArgs · --c9: Drain · CopyU 없음 · --c3: SedCell 순위 정렬 뒤 안쪽 서브스텝 24 패스 · --fuse: FaceXY 한 패스)
"""
import bisect, collections, csv, statistics, sys
OUT_PRE = ['O.TimeCopy', 'O.TimeCopy']
OUT_SUB = ['O.Break', 'O.ToU', 'O.Disp1', 'O.Level1', 'O.ClearAMax', 'O.Inc1', 'O.FaceX1', 'O.FaceY1', 'O.Dt', 'O.Drain1', 'O.Update1',
           'O.SolveX_a', 'O.SolveY_a', 'O.Disp2', 'O.Level2', 'O.Inc2', 'O.FaceX2', 'O.FaceY2', 'O.Drain2', 'O.Update2', 'O.CopyU',
           'O.SolveX_b', 'O.SolveY_b', 'O.Fix', 'O.EddyX', 'O.EddyY']
OUT_POST = ['O.Export', 'O.RbCopy']
IN_PRE = ['I.TimeCopy', 'I.TimeCopy', 'I.NestCopy', 'I.Nest']
IN_SUB = ['I.Level1', 'I.ClearAMax', 'I.FaceX1', 'I.FaceY1', 'I.Dt', 'I.Drain1', 'I.Update1',
          'I.Level2', 'I.FaceX2', 'I.FaceY2', 'I.Drain2', 'I.Update2', 'I.CopyU',
          'I.BoreTke', 'I.SedQ', 'I.Sus', 'I.SedBed', 'I.SedApply', 'I.SedCell', 'I.GwFlux', 'I.GwApply']
IN_POST = ['I.Export', 'I.RbCopy']
# perf-01 c3 뒤: SedCell 앞 개수 지우기 · 뒤 간접 인자 · SortRank
IN_SUB_C3 = IN_SUB[:IN_SUB.index('I.SedCell')] + ['I.SortNumClear', 'I.SedCell', 'I.SortArgs', 'I.SortRank'] + IN_SUB[IN_SUB.index('I.SedCell') + 1:]
# perf-01 c4/c5 뒤 (r.SandGrid.FaceFuse 1·2): FaceX + FaceY 가 한 패스 FaceXY — 바깥 25 · 안쪽 (c3) 23
def fuse(sub):
    return [n.replace('FaceX', 'FaceXY') for n in sub if 'FaceY' not in n]
if '--fuse' in sys.argv:
    OUT_SUB = fuse(OUT_SUB); IN_SUB = fuse(IN_SUB); IN_SUB_C3 = fuse(IN_SUB_C3)
# perf-01 c9 뒤 (r.SandGrid.UpdateFuse 1): Drain 은 Update 안 · 2 단계 복사 (CopyU) 없음 — 바깥 22 · 안쪽 (c3 · fuse) 21
if '--c9' in sys.argv:
    c9 = lambda sub: [n for n in sub if 'Drain' not in n and 'CopyU' not in n]
    OUT_SUB = c9(OUT_SUB); IN_SUB = c9(IN_SUB); IN_SUB_C3 = c9(IN_SUB_C3)
# perf-01 c11 뒤 (r.SandGrid.ColSkip 1): 안쪽 1 단계 Level 뒤 ColArgs (시작 열 · 간접 인자) — 바깥은 그대로
if '--c11' in sys.argv:
    c11 = lambda sub: [m for n in sub for m in ([n, 'I.ColArgs'] if n == 'I.Level1' else [n])]
    IN_SUB = c11(IN_SUB); IN_SUB_C3 = c11(IN_SUB_C3)
# perf-01 n20 측정 (r.SandGrid.UpdProbe 1): 1 단계 Update 뒤 탐침 5 개 (뺀 비트 0 · 1 원천 · 2 배수 · 4 마찰 · 7 셋 다)
if '--probe' in sys.argv:
    PR = lambda p: [p + 'Probe' + m + 'x' for m in ('0', '1', '2', '4', '7', '8', '16')]   # 8 배수의 BCell 뺌 · 16 이웃 배수 뺌   # 끝 x — rstrip('12') 가 비트 번호를 지우지 않게
    pr = lambda sub: [m for n in sub for m in ([n] + PR(n[:2]) if n == 'I.Update1' else [n])]   # 바깥 1 단계 Update 는 다른 분기라 탐침 없음
    OUT_SUB = pr(OUT_SUB); IN_SUB = pr(IN_SUB); IN_SUB_C3 = pr(IN_SUB_C3)

def mapseq(n):
    for pre, sub, post in ((OUT_PRE, OUT_SUB, OUT_POST), (IN_PRE, IN_SUB_C3 if C3 else IN_SUB, IN_POST)):
        k, r = divmod(n - len(pre) - len(post), len(sub))
        if r == 0 and k > 0:
            return pre + sub * k + post, k, pre is OUT_PRE
    return None, 0, None

C3 = '--c3' in sys.argv
rows = sorted(csv.DictReader(open(sys.argv[1], encoding='utf-8')), key=lambda r: (float(r['StartTime']), int(r['Depth'])))
rge = [r for r in rows if r['Depth'] == '1' and r['TimerName'] == 'RenderGraphExecute']
d2 = [r for r in rows if r['Depth'] == '2']; st = [float(r['StartTime']) for r in d2]
# perf-01 A/B (--ab <cpu.csv>, ab_trace.ps1): 게임 스레드 구간 표시 SandAB0/1/X 로 그래프를 가른다.
# 그래프 시작 직전의 표시가 그 그래프의 구간 (GPU 는 CPU 보다 1–2 프레임 늦지만, 바꾼 직후 표시는 X 라 그 사이 그래프는 버려진다)
AB = None
if '--ab' in sys.argv:
    cr = [r for r in csv.DictReader(open(sys.argv[sys.argv.index('--ab') + 1], encoding='utf-8')) if r['TimerName'].startswith('SandAB')]
    cr.sort(key=lambda r: float(r['StartTime']))
    AB = ([float(r['StartTime']) for r in cr], [r['TimerName'][-1] for r in cr])

def arm_of(t):
    if AB is None: return 'all'
    k = bisect.bisect_right(AB[0], t) - 1
    return AB[1][k] if k >= 0 else 'X'

def collect(want):
    S = collections.defaultdict(float); N = collections.Counter(); L = collections.defaultdict(list); sub = {True: [], False: []}; tot = {True: 0.0, False: 0.0}; skipped = 0
    for g in rge:
        gs, ge = float(g['StartTime']), float(g['EndTime'])
        if arm_of(gs) != want: continue
        ch = [r for r in d2[bisect.bisect_left(st, gs):bisect.bisect_left(st, ge)] if r['TimerName'] == 'RDGEvent']
        if len(ch) < 10:
            continue
        names, k, outer = mapseq(len(ch))
        if names is None:
            skipped += 1; continue
        sub[outer].append(k); tot[outer] += ge - gs
        for nm, r in zip(names, ch):
            S[nm] += float(r['Duration']); N[nm] += 1; L[nm.rstrip('12').replace('_a', '').replace('_b', '')].append(float(r['Duration']))
    nf = max(1, len(sub[False]))
    agg = collections.defaultdict(float); cnt = collections.Counter()
    for k, v in S.items():
        base = k.rstrip('12').replace('_a', '').replace('_b', '')
        agg[base] += v; cnt[base] += N[k]
    res = {k: (1000 * v / nf, 1e6 * v / cnt[k], 1e6 * statistics.median(L[k])) for k, v in agg.items()}
    return res, sub, tot, nf, skipped

def head(sub, tot, nf, skipped):
    print(f'그래프 {sum(len(v) for v in sub.values())} 개 (안 맞아 건너뜀 {skipped}) · 프레임 {nf}')
    for o in (True, False):
        print(f"{'바깥' if o else '안쪽'}: 서브스텝 평균 {sum(sub[o])/max(1,len(sub[o])):.2f} · 그래프 {1000*tot[o]/nf:.2f} ms/프레임")

if AB is None:
    res, sub, tot, nf, skipped = collect('all')
    head(sub, tot, nf, skipped)
    print('--- 패스 (단계 합침) ms/프레임 · 호출당 µs (평균 · 중앙값 — 다른 GPU 작업이 끼면 둘이 벌어진다)')
    for k, (ms, mean, med) in sorted(res.items(), key=lambda x: -x[1][0]):
        print(f'{ms:7.3f}  {mean:7.1f} µs  {med:7.1f}  {k}')
else:
    R = {}
    for a in ('0', '1'):
        R[a] = collect(a)
        print(f'== 구간 {a}'); head(*R[a][1:])
    print('--- 패스: 호출당 중앙값 µs (0 → 1, 차) · 호출당 평균 µs (0 → 1, 차) · ms/프레임 (0 → 1, 차 — 구간마다 서브스텝 수가 달라 호출당 값을 본다)')
    r0, r1 = R['0'][0], R['1'][0]
    for k in sorted(set(r0) | set(r1), key=lambda k: -max(r0.get(k, (0,))[0], r1.get(k, (0,))[0])):
        a, b = r0.get(k, (0, 0, 0)), r1.get(k, (0, 0, 0))
        print(f'{a[2]:7.1f} → {b[2]:7.1f} ({b[2]-a[2]:+6.1f})   {a[1]:7.1f} → {b[1]:7.1f} ({b[1]-a[1]:+6.1f})   {a[0]:6.3f} → {b[0]:6.3f} ({b[0]-a[0]:+6.3f})  {k}')
    for o in (True, False):
        t0 = 1000 * R['0'][2][o] / R['0'][3]; t1 = 1000 * R['1'][2][o] / R['1'][3]
        print(f"{'바깥' if o else '안쪽'} 그래프 ms/프레임: {t0:.3f} → {t1:.3f} ({t1-t0:+.3f})")
    # 장면 (perf-01 s1): GPU 의 Frame · SceneRender 길이를 구간별 중앙값으로 — 장면 설정 cvar A/B 용
    for nm, d in (('Frame', '0'), ('SceneRender', '1')):
        V = {a: [float(r['Duration']) for r in rows if r['Depth'] == d and r['TimerName'] == nm and r['ThreadName'].startswith('GPU0-Graphics') and arm_of(float(r['StartTime'])) == a] for a in ('0', '1')}
        if V['0'] and V['1']:
            m0, m1 = 1000 * statistics.median(V['0']), 1000 * statistics.median(V['1'])
            print(f'GPU {nm} 중앙값 ms: {m0:.3f} → {m1:.3f} ({m1-m0:+.3f})  · 개수 {len(V["0"])} / {len(V["1"])}')
