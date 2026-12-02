# perf-01: Nsight Graphics GPU Trace — 게임 화면 조건, 시작 40 s 뒤 3 프레임, Ada Throughput Metrics
# --platform 은 주지 않는다 — Qt 가 자기 -platform 옵션으로 가로채 "windows (x86_64)" 플러그인을 찾다 죽는다 (기본값이 로컬 Windows)
# --set-gpu-clocks 기본값 base 는 "GPU BeginSession failed NVPA_STATUS_RESOURCE_UNAVAILABLE" 로 실패 → unaltered (시간은 부스트 클럭, 순위 · 비율만 본다)
# 먼저: NVIDIA 제어판 → 개발자 → GPU 성능 카운터 관리 → "모든 사용자에게 허용" (없으면 "GPU Performance Counters Unavailable" 로 끝남)
# 결과: BeachSimulator\Saved\Nsight (자동 내보내기). 사용: powershell -ExecutionPolicy Bypass -File Docs\research\nsight_trace.ps1 [태그] [추가 인자]
param([string]$Tag = "ng1", [string]$Extra = "")   # Extra: 덧붙일 게임 인자 (예 "-inwidth=340 -indy=0.5")
$ng  = "D:\NVIDIA2025\host\windows-desktop-nomad-x64"   # Nsight Graphics 2025.3 — 드라이버 576.28 에 맞음 (2026.x 는 591.86+ 요구)
$up  = "C:\Users\onebe\Bay\BeachSimulator\BeachSimulator.uproject"
$out = "C:\Users\onebe\Bay\BeachSimulator\Saved\Nsight\$Tag"
New-Item -ItemType Directory -Force $out | Out-Null
$game = "\`"$up\`" -game -windowed -resx=1600 -resy=900 -sandwaves -nest -morph -sus -wavesyn=1 -wavetc=3600 -unattended -nosplash -outly=340 -outdy=1 $Extra -emitdrawevents -dpcvars=r.RDG.Events=3 -sandwavesshot=C:/Users/onebe/Bay/BeachSimulator/Saved/Screenshots/$Tag.png -log=$Tag.log"
& "$ng\ngfx.exe" --verbose --activity "GPU Trace Profiler" `
  --exe "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" --dir "D:\UE_5.8\Engine\Binaries\Win64" --args "$game" `
  --start-after-ms 40000 --limit-to-frames 3 --architecture Ada --metric-set-name "Throughput Metrics" `
  --multi-pass-metrics --set-gpu-clocks unaltered --auto-export --output-dir "$out" *>&1 | Tee-Object -FilePath "$out\ngfx_log.txt"
"exit $LASTEXITCODE"
