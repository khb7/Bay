# 측정 실행 시간 내역 — Saved/Logs 의 UE 로그를 읽어 실행마다 단계별 벽시계를 뽑는다.
# 단계: 기동 (로그 열림 → 시뮬 시작) · 시뮬 (시작 → 끝) · 종료 (끝 → 로그 닫힘).
#  커맨드릿 (-run=SpikeSweep): 시작 "T3b 0s /" · 끝 "T3b 측정 끝"
#  게임 (-sandwaves):          시작 "T3 진단 0s" · 끝 "T5 프레임" (없으면 Engine exit requested)
# 로그 열림 이전 (프로세스 시작 → 로그 파일 생성) 은 로그에 없다 — 따로 잰다.
# 사용: python tools_runtime.py [로그 폴더] [--csv 출력.csv]
import re, sys, os, csv, statistics as st
from datetime import datetime

STAMP = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\]")
def ts(s): return datetime.strptime(s, "%Y.%m.%d-%H.%M.%S:%f")

def parse(path):
    first = last = sim0 = sim1 = None
    cmd = ""; simsecs = None; nshader = 0; shader_t = 0.0
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if not cmd and "LogInit: Command Line:" in line: cmd = line.split("Command Line:", 1)[1].strip()
            m = STAMP.match(line)
            if not m: continue
            t = ts(m.group(1))
            if first is None: first = t
            last = t
            if sim0 is None and ("T3b 0s /" in line or "T3 진단 0s" in line):
                sim0 = t
                mm = re.search(r"T3b 0s / (\d+)s", line)
                if mm: simsecs = int(mm.group(1))
            elif sim0 and sim1 is None and ("T3b 측정 끝" in line or "T5 프레임" in line):
                sim1 = t
            elif sim0 and sim1 is None and "Engine exit requested" in line:
                sim1 = t
            if "Missing cached shadermap" in line: nshader += 1
            mm = re.search(r"Shader(?:s)? compil\w* .*?(\d+\.\d+)\s*s", line)
            if mm: shader_t += float(mm.group(1))
    if first is None: return None
    kind = "cmdlet" if "-run=SpikeSweep" in cmd else ("game" if "-sandwaves" in cmd else "other")
    if simsecs is None:
        mm = re.search(r"-wavesecs=(\d+)", cmd)
        if mm: simsecs = int(mm.group(1))
    tag = (re.search(r"-wavetag=(\S+)", cmd) or re.search(r"-log=(\S+?)\.log", cmd) or [None, os.path.basename(path)])[1]
    r = dict(file=os.path.basename(path), kind=kind, tag=tag, start=first.strftime("%m-%d %H:%M"),
             simsecs=simsecs or "", boot="", sim="", exit="", total=round((last - first).total_seconds(), 1),
             missing_shadermap=nshader, done=bool(sim1),
             t0=first.isoformat(), t1=last.isoformat(), s0=sim0.isoformat() if sim0 else "", s1=sim1.isoformat() if sim1 else "",
             cfg=re.sub(r"\s+", " ", re.sub(r"-(wavetag|log|tracefile|sandwavesshot|seed|waveseed)=\S+", "", cmd)).strip())
    if sim0: r["boot"] = round((sim0 - first).total_seconds(), 1)
    if sim0 and sim1:
        r["sim"] = round((sim1 - sim0).total_seconds(), 1)
        r["exit"] = round((last - sim1).total_seconds(), 1)
    return r

def main():
    a = sys.argv[1:]
    out = None
    if "--csv" in a: i = a.index("--csv"); out = a[i + 1]; del a[i:i + 2]
    d = a[0] if a else os.path.join(os.path.dirname(__file__), "..", "..", "BeachSimulator", "Saved", "Logs")
    rows = [r for r in (parse(os.path.join(d, f)) for f in sorted(os.listdir(d)) if f.endswith(".log")) if r]
    if out:
        with open(out, "w", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, fieldnames=list(rows[0].keys())); w.writeheader(); w.writerows(rows)
    for kind in ("cmdlet", "game"):
        rs = [r for r in rows if r["kind"] == kind and r["done"]]
        if not rs: continue
        boot = [r["boot"] for r in rs]; sim = [r["sim"] for r in rs]; ex = [r["exit"] for r in rs]
        tot = sum(r["total"] for r in rs)
        print(f"== {kind}: 끝까지 간 실행 {len(rs)} / 전체 {sum(r['kind'] == kind for r in rows)} · 벽시계 합 {tot/3600:.1f} h")
        print(f"   기동 중앙 {st.median(boot):.1f} s (p90 {sorted(boot)[int(.9*len(boot))]:.1f}) · 합 {sum(boot)/3600:.2f} h ({100*sum(boot)/tot:.0f} %)")
        print(f"   시뮬 중앙 {st.median(sim):.1f} s · 합 {sum(sim)/3600:.2f} h ({100*sum(sim)/tot:.0f} %)")
        print(f"   종료 중앙 {st.median(ex):.1f} s · 합 {sum(ex)/3600:.2f} h ({100*sum(ex)/tot:.0f} %)")
        bys = {}
        for r in rs:
            if r["simsecs"]: bys.setdefault(r["simsecs"], []).append(r)
        for s in sorted(bys):
            g = bys[s]
            print(f"   시뮬 {s:>5} s × {len(g):>3} 건: 시뮬 벽시계 중앙 {st.median([r['sim'] for r in g]):7.1f} s"
                  f" (실시간 배수 {s/st.median([r['sim'] for r in g]):.2f}) · 기동 {st.median([r['boot'] for r in g]):.1f} s")
        ms = [r for r in rs if r["missing_shadermap"]]
        print(f"   셰이더맵 캐시 없음 경고가 있는 실행 {len(ms)} 건")
    nd = [r for r in rows if r["kind"] in ("cmdlet", "game") and r["boot"] != "" and not r["done"]]
    print(f"== 시뮬 시작 뒤 끝을 못 본 실행 (멈춤 · 중단) {len(nd)} 건 · 벽시계 합 {sum(r['total'] for r in nd)/3600:.2f} h")
    old = [r for r in rows if r["kind"] in ("cmdlet", "game") and r["boot"] == ""]
    print(f"== T3 표지가 없는 실행 (입자 단계 등 다른 실험) {len(old)} 건 · 이 표에서 뺌")

if __name__ == "__main__": main()
