"""Unreal Insights 로 내보낸 타이밍 이벤트 CSV 집계 (perf-01).

내보내기 (PowerShell, Start-Process -Wait 로 끝날 때까지 기다려야 파일이 생긴다):
  UnrealInsights.exe -OpenTraceFile="<trace>.utrace" \
    -ExecOnAnalysisCompleteCmd="TimingInsights.ExportTimingEvents <out>.csv -threads=RenderThread* -columns=ThreadId,TimerId,TimerName,StartTime,EndTime,Duration,Depth" \
    -NoUI -AutoQuit

사용:
  python tools_insights.py depth <csv> <t0> <t1> <maxdepth> <frames>
      깊이별 타이머 합 (ms/프레임)
  python tools_insights.py sub <csv> <parent> <t0> <t1> <frames> <levels>
      이름이 <parent> 인 이벤트 아래 <levels> 단계까지의 합 (ms/프레임)
<t0> <t1> 은 트레이스 시각 (s), <frames> 는 그 구간의 프레임 수 (GameThread 의 FEngineLoop::Tick 개수).
"""
import bisect
import collections
import csv
import sys


def load(f, t0, t1):
    return [r for r in csv.DictReader(open(f, encoding='utf-8')) if t0 <= float(r['StartTime']) <= t1]


def show(S, N, nf, levels, top=18):
    for L in levels:
        print(f'--- {L}')
        for v, k in sorted([(v, k) for k, v in S.items() if k[0] == L], reverse=True)[:top]:
            print(f'{1000 * v / nf:8.3f} ms/f  n/f {N[k] / nf:7.2f}  {k[1]}')


def by_depth(f, t0, t1, maxd, nf):
    S = collections.defaultdict(float); N = collections.Counter()
    for r in load(f, t0, t1):
        d = int(r['Depth'])
        if d <= maxd:
            k = (d, r['TimerName']); S[k] += float(r['Duration']); N[k] += 1
    show(S, N, nf, range(maxd + 1))


def sub(f, parent, t0, t1, nf, levels):
    rows = load(f, t0, t1)
    P = sorted((float(r['StartTime']), float(r['EndTime']), int(r['Depth'])) for r in rows if r['TimerName'] == parent)
    starts = [p[0] for p in P]
    S = collections.defaultdict(float); N = collections.Counter()
    for r in rows:
        s = float(r['StartTime']); d = int(r['Depth'])
        i = bisect.bisect_right(starts, s) - 1
        if i < 0:
            continue
        ps, pe, pd = P[i]
        if s < pe and pd < d <= pd + levels:
            k = (d - pd, r['TimerName']); S[k] += float(r['Duration']); N[k] += 1
    show(S, N, nf, range(1, levels + 1), top=15)


if __name__ == '__main__':
    a = sys.argv
    if a[1] == 'depth':
        by_depth(a[2], float(a[3]), float(a[4]), int(a[5]), float(a[6]))
    else:
        sub(a[2], a[3], float(a[4]), float(a[5]), float(a[6]), int(a[7]))
