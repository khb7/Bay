# perf-01 b1: A/B 구간별 격자 그래프 (SandGridRun RenderGraphExecute) 전체 GPU 시간 — 패스 순서가 서브스텝마다 달라 passmap 이름 매핑이 안 될 때.
# 사용: python tools_abgraph.py <gpu.csv> <cpu.csv>  → 구간 0 · 1 의 프레임당 격자 ms (안쪽 · 바깥 = 그래프 길이로 가름: 자식 수 많은 쪽이 안쪽 아님 → 첫/둘째 그래프 순서) 와 SceneRender
import csv, sys, bisect, statistics, collections
rows = sorted(csv.DictReader(open(sys.argv[1], encoding='utf-8')), key=lambda r: float(r['StartTime']))
cr = sorted((r for r in csv.DictReader(open(sys.argv[2], encoding='utf-8')) if r['TimerName'].startswith('SandAB')), key=lambda r: float(r['StartTime']))
T = [float(r['StartTime']) for r in cr]; A = [r['TimerName'][-1] for r in cr]
def arm(t):
    k = bisect.bisect_right(T, t) - 1
    return A[k] if k >= 0 else 'X'
fr = [r for r in rows if r['Depth'] == '0' and r['TimerName'] == 'Frame' and r['ThreadName'].startswith('GPU0-Graphics')]
g = [r for r in rows if r['Depth'] == '1' and r['TimerName'] == 'RenderGraphExecute' and r['ThreadName'].startswith('GPU0-Graphics')]
sc = [r for r in rows if r['Depth'] == '1' and r['TimerName'] == 'SceneRender' and r['ThreadName'].startswith('GPU0-Graphics')]
gs = [float(r['StartTime']) for r in g]
out = {}
for a in ('0', '1'):
    per = []   # 프레임마다 (그래프 길이 목록)
    for f in fr:
        s, e = float(f['StartTime']), float(f['EndTime'])
        if arm(s) != a: continue
        lst = [float(r['Duration']) for r in g[bisect.bisect_left(gs, s):bisect.bisect_left(gs, e)] if float(r['Duration']) > 0.0005]
        if len(lst) >= 2: per.append(lst)
    tot = [1000 * sum(l) for l in per]
    out[a] = (statistics.mean(tot), statistics.median(tot), len(per), 1000 * statistics.median([float(r['Duration']) for r in sc if arm(float(r['StartTime'])) == a]))
    print(f'구간 {a}: 격자 그래프 합 평균 {out[a][0]:.3f} · 중앙값 {out[a][1]:.3f} ms/프레임 ({out[a][2]} 프레임) · SceneRender {out[a][3]:.3f}')
print(f'차 (1 − 0): 격자 평균 {out["1"][0]-out["0"][0]:+.3f} · 중앙값 {out["1"][1]-out["0"][1]:+.3f} ms')
