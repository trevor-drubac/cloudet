# Checks every third-party package in the apps against the public list of known security problems (osv.dev).
#   pwsh check-packages.ps1
# Only the package names and versions are sent. Run it before every release. Exit code 1 means something was found.
$ErrorActionPreference = 'Stop'
$env:JAVA_HOME = "$env:LOCALAPPDATA\Android\jdk-17"
$env:ANDROID_HOME = "$env:LOCALAPPDATA\Android\Sdk"
$packages = [Collections.Generic.HashSet[string]]::new()
foreach ($m in [regex]::Matches((Get-Content "$PSScriptRoot\src-tauri\Cargo.lock" -Raw), '(?m)^name = "(.+)"\r?\nversion = "(.+)"')) {
    [void]$packages.Add("crates.io|$($m.Groups[1].Value)|$($m.Groups[2].Value)")
}
$rust = $packages.Count
Push-Location "$PSScriptRoot\src-tauri\gen\android"
try {
    $tree = .\gradlew.bat --offline -q --console=plain :app:dependencies --configuration arm64ReleaseRuntimeClasspath
    if ($LASTEXITCODE) { throw 'Could not list the Android packages. Build the Android app once first.' }
} finally { .\gradlew.bat --stop -q | Out-Null; Pop-Location }
foreach ($line in $tree) {
    if ($line -match '--- ([\w.-]+:[\w.-]+)(?::([\w.+-]+))?(?: -> ([\w.+-]+))?') {
        $version = $Matches[3] ?? $Matches[2]; if ($version) { [void]$packages.Add("Maven|$($Matches[1])|$version") }
    }
}
if (-not $rust -or $packages.Count -eq $rust) { throw 'A package list is empty, so the check would say nothing.' }
$list = @($packages)
$queries = @($list | ForEach-Object { $e, $n, $v = $_ -split '\|'; @{ package = @{ ecosystem = $e; name = $n }; version = $v } })
$answer = Invoke-RestMethod https://api.osv.dev/v1/querybatch -Method Post -ContentType application/json -Body (@{ queries = $queries } | ConvertTo-Json -Depth 5 -Compress)
if ($answer.results.Count -ne $list.Count) { throw 'The answer is incomplete.' }
$found = 0
for ($i = 0; $i -lt $list.Count; $i++) {
    if ($answer.results[$i].vulns) { $found++; "$($list[$i] -replace '\|', ' '): $($answer.results[$i].vulns.id -join ', ')" }
}
"Checked $rust Rust and $($list.Count - $rust) Android packages: $found with known problems."
if ($found) { exit 1 }
