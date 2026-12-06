# perf-01 A/B 측정: 게임 한 번 실행 안에서 cvar 를 0/1 로 번갈아 (SandWaves -abcvar) → 트레이스 → 구간별 패스 시간.
# 사용: powershell -ExecutionPolicy Bypass -File Docs\research\ab_trace.ps1 -Tag t -CVar r.SandGrid.X [-Extra '-inwidth=340 -indy=0.5'] [-V0 0 -V1 1] [-Start 25 -Period 2]
# 결과: Saved\Traces\<Tag>_cpu.csv (구간 표시) · <Tag>_gpu.csv (그 구간의 GPU 이벤트) · 로그의 "T5 A/B" 줄. 집계는 tools_passmap.py <gpu.csv> --ab <cpu.csv> ...
param([string]$Tag = "ab1", [string]$CVar = "", [string]$Extra = "", [string]$V0 = "0", [string]$V1 = "1", [float]$Start = 25, [float]$Period = 2, [string]$Dp = "", [switch]$KeepTrace)
$ErrorActionPreference = 'Continue'
$B = 'C:\Users\onebe\Bay\BeachSimulator'
$E = 'D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
$I = 'D:\UE_5.8\Engine\Binaries\Win64\UnrealInsights.exe'
if (Get-Process UnrealEditor* -ErrorAction SilentlyContinue) { "skip: other Unreal running"; exit 1 }
$common = '-game -windowed -resx=1600 -resy=900 -sandwaves -nest -morph -sus -outly=340 -outdy=1 -wavesyn=1 -wavetc=3600 -unattended -nosplash'
$ab = "-abcvar=$CVar -abv0=$V0 -abv1=$V1 -abstart=$Start -abperiod=$Period"
$a = "`"$B\BeachSimulator.uproject`" $common $Extra $ab -dpcvars=r.RDG.Events=3,r.GPUStatsEnabled=1$Dp -trace=cpu,gpu,frame,bookmark -statnamedevents -tracefile=Saved/Traces/$Tag.utrace -sandwavesshot=$B\Saved\Screenshots\$Tag.png -log=$Tag.log"
Start-Process $E -ArgumentList $a -Wait
$tr = Get-ChildItem "$B\Saved" -Recurse -Filter "$Tag.utrace" | Sort-Object LastWriteTime | Select-Object -Last 1
if ($tr.DirectoryName -ne "$B\Saved\Traces") { Move-Item $tr.FullName "$B\Saved\Traces\$Tag.utrace" -Force }
$ut = "$B\Saved\Traces\$Tag.utrace"
# Insights 내보내기 — 바로 앞 Insights 가 아직 닫히는 중이면 명령이 무시될 때가 있어 파일이 생길 때까지 3 번
function Export-Ins([string]$Out, [string]$Opt) {
  Remove-Item $Out -ErrorAction SilentlyContinue
  for ($n = 0; $n -lt 3 -and -not (Test-Path $Out); $n++) {
    Start-Sleep -Seconds 2
    Start-Process $I -ArgumentList "-OpenTraceFile=`"$ut`" -ExecOnAnalysisCompleteCmd=`"TimingInsights.ExportTimingEvents $Out $Opt`" -NoUI -AutoQuit" -Wait
  }
}
# 1) 게임 스레드 이벤트 (구간 표시 SandAB0/1/X 포함) — 전체
$cpu = "$B\Saved\Traces\${Tag}_cpu.csv"
Export-Ins $cpu "-threads=GameThread -columns=* -timers=SandAB*"
$m = Import-Csv $cpu | Where-Object { $_.TimerName -like 'SandAB*' } | ForEach-Object { [double]$_.StartTime } | Measure-Object -Minimum -Maximum
"구간 표시 $($m.Count) 개 · $([math]::Round($m.Minimum,2)) – $([math]::Round($m.Maximum,2)) s"
# 2) 그 구간의 GPU 이벤트
$gpu = "$B\Saved\Traces\${Tag}_gpu.csv"
Export-Ins $gpu "-threads=GPU* -columns=* -startTime=$($m.Minimum) -endTime=$($m.Maximum + 0.5)"
if (-not $KeepTrace) { Remove-Item $ut }   # 원본 .utrace (수백 MB) 는 CSV 를 뽑은 뒤 지운다 — 다시 볼 일 있으면 -KeepTrace
$env:PYTHONIOENCODING = 'utf-8'
python C:\Users\onebe\Bay\Docs\research\tools_passmap.py $gpu --c3 --fuse --c9 --c11 --ab $cpu
$l = Select-String -Path "$B\Saved\Logs\$Tag.log" -Pattern 'T5 ' -Encoding UTF8 | ForEach-Object { $_.Line -replace '.*T5 ', '' }
$l
