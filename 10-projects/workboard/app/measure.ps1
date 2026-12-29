# Starts the release build, measures it three times (about a minute), and closes it again.
# For a steadier reading: .\measure.ps1 -Runs 1 -Settle 20 -Idle 30
param([string]$Exe = "$PSScriptRoot\src-tauri\target\release\workboard.exe", [int]$Runs = 3, [int]$Settle = 6, [int]$Idle = 10)
$out = Join-Path ([IO.Path]::GetTempPath()) "workboard-timing.txt"
$env:WORKBOARD_TIMING = '1'

function Get-AppTree([int]$Root) {
    $all = Get-CimInstance Win32_Process | Select-Object ProcessId, ParentProcessId
    $ids = @($Root)
    do {
        $new = @($all | Where-Object { $_.ParentProcessId -in $ids -and $_.ProcessId -notin $ids } | ForEach-Object { [int]$_.ProcessId })
        $ids += $new
    } while ($new.Count)
    $ids
}

foreach ($run in 1..$Runs) {
    $start = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
    $app = Start-Process $Exe -PassThru -RedirectStandardOutput $out
    Start-Sleep $Settle
    $ids = Get-AppTree $app.Id
    $cpu0 = (Get-Process -Id $ids -ErrorAction Ignore | Measure-Object CPU -Sum).Sum
    Start-Sleep $Idle
    $procs = Get-Process -Id $ids -ErrorAction Ignore
    $cpu1 = ($procs | Measure-Object CPU -Sum).Sum
    $perf = Get-CimInstance Win32_PerfRawData_PerfProc_Process | Where-Object { $_.IDProcess -in $ids }
    $line = Get-Content $out | Select-String '^loaded (\d+)' | Select-Object -First 1
    [pscustomobject]@{
        Run              = $run
        LoadedMs         = if ($line) { [long]$line.Matches[0].Groups[1].Value - $start } else { $null }
        Processes        = $procs.Count
        PrivateWorkingMB = [math]::Round(($perf | Measure-Object WorkingSetPrivate -Sum).Sum / 1MB, 1)
        CommittedMB      = [math]::Round(($procs | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB, 1)
        IdleCpuPercent   = [math]::Round(($cpu1 - $cpu0) / $Idle / [Environment]::ProcessorCount * 100, 3)
        LeftRunning      = $(
            [void]$app.CloseMainWindow(); $end = (Get-Date).AddSeconds(5)
            while ((Get-Process -Id $ids -ErrorAction Ignore) -and (Get-Date) -lt $end) { Start-Sleep -Milliseconds 250 }
            @(Get-Process -Id $ids -ErrorAction Ignore).Count)
    }
}
