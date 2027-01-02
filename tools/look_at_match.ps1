# trainer: opens a made-up match in the training room, without anything of VALORANT, and leaves the pictures in a folder.
#   look_at_match.ps1 <folder>
param([Parameter(Mandatory)][string]$Folder)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$exe = "$root\build\Release\ValEngine.exe"
$work = New-Item -ItemType Directory -Force "$root\build\look"
$Folder = (New-Item -ItemType Directory -Force $Folder).FullName
$tests = Get-ChildItem "$root\build" -Recurse -Filter trainer_match_tests.exe | Select-Object -First 1
& $tests.FullName --write "$($work.FullName)\demo.match"
if ($LASTEXITCODE) { throw 'The made-up match was not written' }
[void](New-Item -ItemType Directory -Force "$($work.FullName)\matches")
[void](New-Item -ItemType Directory -Force "$($work.FullName)\data")
Copy-Item "$($work.FullName)\demo.match" "$($work.FullName)\matches"
Add-Type -AssemblyName System.Drawing

function Show([string]$name, [string]$menu, [hashtable]$with, [string]$map) {
    $out = (New-Item -ItemType Directory -Force "$($work.FullName)\$name").FullName
    foreach ($v in @(Get-ChildItem env:VAL_*)) { Remove-Item "env:$($v.Name)" }
    foreach ($v in $with.Keys) { Set-Item "env:$v" $with[$v] }
    $words = "--test `"$out`" 60 $menu" + $(if ($map) { " `"$map`"" })
    $p = Start-Process -FilePath $exe -ArgumentList $words -WorkingDirectory $out -PassThru -WindowStyle Hidden
    if (!$p.WaitForExit(150000)) { $p.Kill(); "${name}: did not end" | Add-Content "$Folder\look.txt"; return }
    "${name}: ended with $($p.ExitCode)" | Add-Content "$Folder\look.txt"
    Get-ChildItem $out -File | ForEach-Object { "  $($_.Name) $($_.Length)" } | Add-Content "$Folder\look.txt"
    if (Test-Path "$out\measurement.txt") { Get-Content "$out\measurement.txt" -TotalCount 12 | Add-Content "$Folder\look.txt" }
    if (Test-Path "$out\demo.check.txt") { Copy-Item "$out\demo.check.txt" "$Folder\$name.check.txt" }
    if (Test-Path "$out\capture.bmp") {
        $b = [System.Drawing.Image]::FromFile("$out\capture.bmp")
        $b.Save("$Folder\$name.png", [System.Drawing.Imaging.ImageFormat]::Png)
        $b.Dispose()
    }
}
$match = "$($work.FullName)\demo.match"
Show 'eyes' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 3 1 0'; VAL_TIME = '2' }
Show 'shots' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 4.5 7 0'; VAL_TIME = '2' }
Show 'spike' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 24 4 0'; VAL_TIME = '3' }
Show 'moment' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 0 1 1'; VAL_TIME = '4' }
Show 'outside' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 0 1 2'; VAL_TIME = '4' }
Show 'free' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 3 1 0'; VAL_TIME = '3'; VAL_KEYS = '70 1 1.2' }
foreach ($page in 0, 1, 2) { Show "menu$page" 1 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 3 1 0'; VAL_TIME = '3'; VAL_TAB = '0'; VAL_SUBTAB = "$page" } }
Show 'matches' 1 @{ VAL_TIME = '4'; VAL_TAB = '0'; VAL_SUBTAB = '2' } "$($work.FullName)\data\Menu.map"
Show 'maps' 1 @{ VAL_TIME = '4'; VAL_TAB = '0'; VAL_SUBTAB = '0' } "$($work.FullName)\data\Menu.map"
