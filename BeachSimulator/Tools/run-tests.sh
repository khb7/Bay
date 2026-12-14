#!/usr/bin/env bash
# 전체 시험 — 창 없이 (화면 시험은 -RenderOffscreen: OS 창 · 마우스 가둠 · 포커스 뺏기 없음. 입력은 Slate 로 주입)
#   t.MaxFPS 60: 창 실행의 vsync 대신 — 시나리오 시간 제한이 프레임 수라 (state 600 프레임), 제한 없이 돌면 ~4 ms 프레임이라 GPU readback 을 다 못 기다림
#   bash BeachSimulator/Tools/run-tests.sh            # 논리 (-uitest · -nettest) + 화면 시나리오 전부
#   bash BeachSimulator/Tools/run-tests.sh hud undo   # 화면 시나리오 몇 개만 (논리 시험 포함)
# 결과: 한 줄씩 "이름 통과/전체", 끝에 실패 수 · 새 크래시 리포트 수. 로그는 Saved/Logs/rt_*.log, 스크린샷은 Saved/RunTests/<이름>/
# 빌드는 하지 않는다 (먼저 Build.bat).
set -u
ENGINE="${UE_ENGINE:-/d/UE_5.8/Engine}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PROJ="$(cygpath -m "$ROOT/BeachSimulator.uproject" 2>/dev/null || echo "$ROOT/BeachSimulator.uproject")"
LOGS="$ROOT/Saved/Logs"
SHOTS="$(cygpath -m "$ROOT/Saved/RunTests" 2>/dev/null || echo "$ROOT/Saved/RunTests")"
EDITOR="$ENGINE/Binaries/Win64/UnrealEditor.exe"
CMD="$ENGINE/Binaries/Win64/UnrealEditor-Cmd.exe"
BEACH="-sandwaves -nest"

# 시나리오 · 인자. pause 는 주 동작을 G 로 바꿔 둔 채 끝나고 persist 가 되돌린다 — 둘은 늘 붙여서 (solid-01-review.md)
ALL=(title hud wheel device tools state undo save savewait autosave hostsave pause persist)
args_for() {
	case "$1" in
		title) echo "" ;;
		hostsave) echo "$BEACH -mphost" ;;
		*) echo "$BEACH" ;;
	esac
}

SEL=("$@")
if [ ${#SEL[@]} -eq 0 ]; then SEL=("${ALL[@]}"); fi
# pause 를 골랐으면 persist 도 바로 뒤에
for s in "${SEL[@]}"; do if [ "$s" = pause ] && [[ ! " ${SEL[*]} " =~ " persist " ]]; then SEL+=(persist); fi; done

crash0=$(ls "$ROOT/Saved/Crashes" 2>/dev/null | wc -l)
fail=0

logic() {   # $1 이름 · $2 플래그
	"$CMD" "$PROJ" -run=SpikeSweep $2 -AllowCommandletRendering -log=rt_$1.log -unattended -nopause -nosplash >/dev/null 2>&1
	local p f
	p=$(grep -c "PASS" "$LOGS/rt_$1.log"); f=$(grep -c "FAIL" "$LOGS/rt_$1.log")
	echo "$1  $p 통과 · $f 실패"
	[ "$f" -eq 0 ] && [ "$p" -gt 0 ] || fail=$((fail+1))
}
logic uitest -uitest
logic nettest -nettest

for s in "${SEL[@]}"; do
	"$EDITOR" "$PROJ" -game $(args_for "$s") -RenderOffscreen -unattended -nosplash -resx=1280 -resy=800 -ExecCmds="t.MaxFPS 60" \
		-uiscript=$s -uishot="$SHOTS/$s" -log=rt_$s.log >/dev/null 2>&1
	done_line=$(grep -h -o "UITEST DONE [0-9]*/[0-9]*" "$LOGS/rt_$s.log" | tail -1)
	echo "$s  ${done_line#UITEST DONE }"
	grep -h -o "UITEST [A-Za-z0-9]* FAIL.*" "$LOGS/rt_$s.log" | cut -c1-160 | sed 's/^/    /'
	n=${done_line#UITEST DONE }
	[ -n "$n" ] && [ "${n%/*}" = "${n#*/}" ] || fail=$((fail+1))
done

crash=$(( $(ls "$ROOT/Saved/Crashes" 2>/dev/null | wc -l) - crash0 ))
echo "---"
echo "실패 $fail · 새 크래시 리포트 $crash"
[ $fail -eq 0 ] && [ $crash -eq 0 ]
