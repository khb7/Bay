"""perf-01: Nsight Graphics GPU Trace 내보내기 (GPUTRACE_REGIMES.xls) 에서 격자 패스별 지표 집계.
SandGridRun 그래프 안의 이벤트 이름 (SandGridSolve · SandGridEddy 는 X 다음 Y) 을 바깥 (SandGridBreak 가 있는 그래프) / 안쪽으로 나눈다.
한 지표가 열 여러 개 (multi-pass 재실행) 로 나오므로 중앙값을 쓴다. 패스 값 = 호출들의 사이클 가중 평균.
사용: python tools_ngfx.py <GPUTRACE_REGIMES.xls>
"""
import collections, csv, statistics, sys

rows = list(csv.reader(open(sys.argv[1], encoding='utf-8', errors='replace'), delimiter='\t'))
h = rows[0]
col = collections.defaultdict(list)
for i, c in enumerate(h[1:], 1):
    col[c].append(i)

def val(row, m):
    xs = []
    for i in col.get(m, []):
        try: xs.append(float(row[i]))
        except (ValueError, IndexError): pass
    return statistics.median(xs) if xs else float('nan')

CYC = 'gr__cycles_elapsed.sum'
HZ = 'sys__cycles_elapsed.avg.per_second'   # MHz — gr__cycles 는 sys 클럭 (2136 MHz, GPC 는 2767)
M = [  # (짧은 이름, 지표)
    ('SM%', 'GPUTrace.sm__throughput.avg.pct_of_peak_sustained_elapsed'),
    ('L1%', 'SM_A.TriageSCG.l1tex__throughput.avg.pct_of_peak_sustained_elapsed'),
    ('L2%', 'LTS.TriageSCG.lts__throughput.avg.pct_of_peak_sustained_elapsed'),
    ('DRAM%', 'FBSP.TriageSCG.dramc__throughput.avg.pct_of_peak_sustained_elapsed'),
    ('L1hit', 'SM_B.TriageSCG.l1tex__t_sector_hit_rate.pct'),
    ('L2hit', 'LTS.TriageSCG.lts__average_t_sector_hit_rate_realtime.pct'),
    ('Warps%', 'TPC.TriageSCG.tpc__warps_active_shader_cs_realtime.avg.pct_of_peak_sustained_elapsed'),
    ('FMA%', 'SM_C.TriageSCG.smsp__inst_executed_pipe_fma.avg.pct_of_peak_sustained_elapsed'),
    ('LSUsh%', 'SM_A.TriageSCG.l1tex__data_pipe_lsu_wavefronts_mem_shared_realtime.avg.pct_of_peak_sustained_elapsed'),
    # 연산 유닛 (perf-01 c17 뒤): ALU (정수 · 비교 · 논리) · XU (sqrt · rcp · 초월 함수) · FMA heavy · lane 효율 (분기로 꺼진 lane) · 레지스터 · 스필
    ('ALU%', 'SM_A.TriageSCG.sm__inst_executed_pipe_alu_realtime.avg.pct_of_peak_sustained_elapsed'),
    ('XU%', 'SM_A.TriageSCG.sm__inst_executed_pipe_xu_realtime.avg.pct_of_peak_sustained_elapsed'),
    ('FMAh%', 'SM_C.TriageSCG.smsp__inst_executed_pipe_fmaheavy.avg.pct_of_peak_sustained_elapsed'),
    ('Lane%', 'smsp__thread_inst_executed_per_inst_executed.pct'),
    ('Reg%', 'TriageSCG.tpc__average_registers_per_thread.pct'),
    ('LclLd', 'l1tex__average_t_sector_pipe_lsu_mem_local_op_ld.pct'),
]
STALL = ['long_scoreboard_pipe_l1tex', 'barrier', 'short_scoreboard', 'mio_throttle_pipe_mio', 'lg_throttle', 'wait',
         'not_selected', 'math_pipe_throttle', 'dispatch_stall', 'membar', 'drain', 'no_instruction', 'imc_miss', 'misc', 'sleeping', 'tex_throttle']
STALL_M = {s: f'smsp__warps_issue_stalled_{s}.avg.pct_of_peak_sustained_elapsed' for s in STALL}
LAUNCH = {s: f'tpc__warp_launch_cycles_stalled_shader_cs_reason_{s}.avg.pct_of_peak_sustained_elapsed'
          for s in ('shmem_allocation', 'register_allocation', 'cta_allocation', 'warp_allocation', 'barrier_allocation')}

# 그래프 나누기
graphs = []
for r in rows[1:]:
    p = r[0].split('/')
    if len(p) < 2 or not p[1].startswith('RenderGraphExecute - SandGridRun'):
        continue
    if len(p) == 2:
        graphs.append([]); continue
    if graphs:
        graphs[-1].append((p[2], r))
agg = collections.defaultdict(lambda: collections.defaultdict(float)); calls = collections.Counter(); us = collections.defaultdict(float)
for g in graphs:
    outer = any(n == 'SandGridBreak' for n, _ in g)
    pre = 'O.' if outer else 'I.'
    seen = collections.Counter()
    for n, r in g:
        b = n.replace('SandGrid', '')
        if b in ('Solve', 'Eddy'):
            b += 'XY'[seen[b] % 2]; seen[n.replace('SandGrid', '')] += 1
        k = pre + b.rstrip('12')
        c = val(r, CYC); hz = val(r, HZ)
        if not c == c or not hz == hz or hz <= 0:
            continue
        calls[k] += 1; us[k] += c / hz
        a = agg[k]; a['_c'] += c
        for nm, m in M + [(s, STALL_M[s]) for s in STALL] + [(s, LAUNCH[s]) for s in LAUNCH]:
            v = val(r, m)
            if v == v:
                a[nm] += c * v; a['_n' + nm] += c

def g(k, nm):
    a = agg[k]; return a[nm] / a['_n' + nm] if a['_n' + nm] else float('nan')

keys = sorted(agg, key=lambda k: -us[k])
print(f'SandGridRun 그래프 {len(graphs)} 개')
print(f"{'pass':12s} {'calls':>5s} {'µs/call':>7s} {'sum ms':>6s} " + ' '.join(f'{nm:>6s}' for nm, _ in M))
for k in keys:
    if us[k] < 20: continue
    print(f'{k:12s} {calls[k]:5d} {us[k]/calls[k]:7.1f} {us[k]/1000:6.2f} ' + ' '.join(f'{g(k, nm):6.1f}' for nm, _ in M))
print('\n--- warp 이슈 정지 (% of peak, 큰 것 5 개) · 워프 띄우기 정지')
for k in keys:
    if us[k] < 100: continue
    st = sorted(((g(k, s), s) for s in STALL), reverse=True)[:5]
    la = ' '.join(f'{s.split("_")[0]}={g(k, s):.0f}' for s in LAUNCH if g(k, s) >= 1)
    print(f'{k:12s} ' + '  '.join(f'{s}={v:.0f}' for v, s in st) + ('  | launch: ' + la if la else ''))
