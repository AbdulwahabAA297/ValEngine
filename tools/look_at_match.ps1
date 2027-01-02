# trainer: opens a made-up match in the training room, without anything of VALORANT, and leaves the pictures in a folder.
#   look_at_match.ps1 <folder>
#   look_at_match.ps1 <folder> <folder of the package>     instead, tries the package
param([Parameter(Mandatory)][string]$Folder, [string]$Package)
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
    if ($map) { $env:VAL_BARE = '1' }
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

# What the package does in a folder with a space and Arabic letters, asked from outside.
function Ask([string]$exe, [string]$words, [int]$wanted, [string]$what) {
    $p = Start-Process -FilePath $exe -ArgumentList $words -PassThru -WindowStyle Hidden
    if (!$p.WaitForExit(60000)) { $p.Kill(); "FAIL ${what}: did not end" | Add-Content "$Folder\look.txt"; return }
    $(if ($p.ExitCode -eq $wanted) { 'ok  ' } else { "FAIL ($($p.ExitCode)) " }) + $what | Add-Content "$Folder\look.txt"
}
if ($Package) {
    $arabic = -join [char[]](0x0645, 0x062F, 0x0631, 0x0628)
    $home2 = (New-Item -ItemType Directory -Force "$($work.FullName)\$arabic Trainer").FullName
    Expand-Archive -LiteralPath (Get-ChildItem $Package -Filter *.zip | Select-Object -First 1).FullName -DestinationPath $home2 -Force
    $there = "$home2\ValEngine"
    [void](New-Item -ItemType Directory -Force "$there\matches", "$there\data")
    Copy-Item -LiteralPath "$($work.FullName)\demo.match" "$there\matches"
    Ask "$there\ValEngine.exe" '--open match none.match' 2 'a match that is not there'
    Ask "$there\ValEngine.exe" '--open match demo.match' 4 'a map that was never read'
    Ask "$there\ValEngine.exe" '--check demo.match' 4 'checking it without its map'
    Ask "$there\ValEngine.exe" '--open nonsense' 2 'something that is not a kind'
    "drills in the package: $(@(Get-ChildItem -LiteralPath "$there\play\packs\drills" -Filter *.drill).Count)" | Add-Content "$Folder\look.txt"
    return
}

$match = "$($work.FullName)\demo.match"
Show 'eyes' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 3 1 0'; VAL_TIME = '2' }
Show 'shots' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 4.5 7 0'; VAL_TIME = '2' }
Show 'spike' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 24 4 0'; VAL_TIME = '3' }
Show 'moment' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 0 1 1'; VAL_TIME = '4' }
Show 'outside' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 0 1 3'; VAL_TIME = '4' }
Show 'free' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 3 1 0'; VAL_TIME = '3'; VAL_KEYS = '70 1 1.2' }
foreach ($page in 0, 1, 2) { Show "menu$page" 1 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 3 1 0'; VAL_TIME = '3'; VAL_TAB = '0'; VAL_SUBTAB = "$page" } }
Show 'matches' 1 @{ VAL_TIME = '4'; VAL_TAB = '0'; VAL_SUBTAB = '2' } "$($work.FullName)\data\Menu.map"
Show 'maps' 1 @{ VAL_TIME = '4'; VAL_TAB = '0'; VAL_SUBTAB = '0' } "$($work.FullName)\data\Menu.map"
Show 'files' 1 @{ VAL_TIME = '5'; VAL_TAB = '0'; VAL_SUBTAB = '3' } "$($work.FullName)\data\Menu.map"

# In a made-up world: bodies, a rifle and a drill, with nothing of the game.
python "$PSScriptRoot\make_world.py" "$($work.FullName)\world\data"
if ($LASTEXITCODE) { throw 'The made-up world was not written' }
$world = "$($work.FullName)\world\data\Ascent.map"
Show 'bodies' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 4.5 7 0'; VAL_TIME = '4' } $world
Show 'bodies_plant' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 0 1 3'; VAL_TIME = '5' } $world
Show 'abilities' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 5 3 0'; VAL_TIME = '3' } $world
Show 'abilities_mine' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 3.4 1 0'; VAL_TIME = '3' } $world
Show 'in_smoke' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 19 1 0'; VAL_TIME = '3' } $world
Show 'abilities_air' 0 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 4 4 0'; VAL_TIME = '5'; VAL_KEYS = '70 1 1.2 69 1.4 2.4' } $world
Show 'fights' 1 @{ VAL_WATCH = $match; VAL_WATCH_AT = '1 5 1 0'; VAL_TAB = '0'; VAL_SUBTAB = '3'; VAL_TIME = '4' } $world
New-Item -ItemType Directory -Force "$($work.FullName)\world\matches" | Out-Null
Copy-Item $match "$($work.FullName)\world\matches"
# the same one, on the made-up map
[IO.File]::WriteAllText("$($work.FullName)\world\matches\full.match", ((([IO.File]::ReadAllText($match)) -replace '(?m)^map \S+', 'map Ascent') -replace '(?m)^id \S+', 'id full'))
Show 'situation' 0 @{ VAL_OPEN = 'situation demo.match#S1'; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '5' } $world
Show 'drill' 0 @{ VAL_DRILL = 'test'; VAL_BOTS = '6'; VAL_BOTS_MODE = 'a'; VAL_ACTION = 'hunt'; VAL_WEAPON = 'Vandal'; VAL_TIME = '25' } $world
# the one of the situation ends by itself, and says so in the results
$lines = Get-ChildItem "$($work.FullName)\situation\results" -Filter *.jsonl -ErrorAction SilentlyContinue
if ($lines) { Copy-Item $lines.FullName "$Folder\situation.jsonl" } else { 'FAIL the situation wrote no results' | Add-Content "$Folder\look.txt" }
Show 'full_buy' 0 @{ VAL_OPEN = 'training Ascent full-match'; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '4' } $world
Show 'full_shop' 0 @{ VAL_OPEN = 'training Ascent full-match'; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_SHOP = '1'; VAL_TIME = '4' } $world
Show 'full' 0 @{ VAL_OPEN = 'training Ascent full-match'; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '12' } $world

# the trainings of this version
foreach ($t in '3', '9', '22') { Show "route$t" 0 @{ VAL_OPEN = 'route test.route'; VAL_BOTS = '6'; VAL_ACTION = 'walk'; VAL_WEAPON = 'Vandal'; VAL_TIME = $t } $world }
Show 'card' 0 @{ VAL_OPEN = 'route test.route'; VAL_BOTS = '6'; VAL_WEAPON = 'Vandal'; VAL_TIME = '.9' } $world
Show 'train' 1 @{ VAL_TAB = '0'; VAL_SUBTAB = '4'; VAL_TIME = '4' } $world
Show 'report' 1 @{ VAL_OPEN = 'route test.route'; VAL_BOTS = '6'; VAL_TAB = '0'; VAL_SUBTAB = '0'; VAL_TIME = '4' } $world
# training on a map: enemies where people play, a place to hold, and the page with all of it
foreach ($m in 'duels', 'blitz', 'post-plant', 'angle-trainer') { Show "mode_$m" 0 @{ VAL_OPEN = "training Ascent $m"; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '6' } $world }
Show 'hold' 0 @{ VAL_OPEN = 'hold Ascent.holds#h1'; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '6' } $world
$room = "$($work.FullName)\world\data\Room.map"
foreach ($a in 'micro', 'tight-or-wide', 'op-peek', 'bouncers', 'crowd') { Show "aim_$a" 0 @{ VAL_OPEN = "aim $a"; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '7' } $room }
Show 'aim_end' 0 @{ VAL_OPEN = 'aim micro-sprint'; VAL_BOTS = '9'; VAL_ACTION = 'hunt'; VAL_WEAPON = 'Vandal'; VAL_TIME = '27' } $room
Get-ChildItem "$($work.FullName)\aim_end\results" -Filter *.jsonl -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName "$Folder\aim.jsonl" }
Show 'aim_page' 1 @{ VAL_TAB = '0'; VAL_SUBTAB = '5'; VAL_TIME = '4' } "$($work.FullName)\data\Menu.map"
# the pages of today, what my matches say, the levels of preaiming, and a session that is being played
$drills = "$($work.FullName)\world\drills"
$one = Get-ChildItem $drills -Filter *.drill | Where-Object { (Get-Content $_.FullName -Raw) -notmatch '(?m)^(defense|spike) ' } | Select-Object -First 1
foreach ($n in 'common-places-from-a-main', 'pre-aim-from-a-main', 'rare-corners-from-a-main', 'common-places-from-b-main') { Copy-Item $one.FullName "$drills\Ascent-$n.drill" }
[void](New-Item -ItemType Directory -Force "$($work.FullName)\world\sessions")
[IO.File]::WriteAllText("$($work.FullName)\world\sessions\test.session", "session 1`ntitle Tuesday`nsource sightline`nitem training 2m auto Ascent#duels`nbecause You shot while moving in 5 of 8 fights`nitem break 5m - -`nitem aim 5m - set`nend 3`n")
[IO.File]::WriteAllText("$($work.FullName)\world\sessions\sightline-today.session", "session 1`ntitle From your last 3 matches`nsource sightline`ngoal Stop dying at the near gap`nitem training 10m auto Ascent#preaim a-main`nbecause You died here 6 times on attack`nitem hold 10m auto Ascent.holds#h1`nend 2`n")
$menu = "$($work.FullName)\world\data\Menu.map"
foreach ($p in @{ today = '6'; need = '7'; preaim = '8'; progress = '9'; jett = '10' }.GetEnumerator()) { Show "page_$($p.Name)" 1 @{ VAL_TAB = '0'; VAL_SUBTAB = $p.Value; VAL_TIME = '6' } $menu }
Show 'session' 0 @{ VAL_OPEN = 'session test.session'; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '6' } $world
foreach ($m in 'sound', 'quick-look', 'think') { Show "mode_$m" 0 @{ VAL_OPEN = "training Ascent $m"; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = $(if ($m -eq 'think') { '11' } else { '6' }) } $world }
Show 'preaim' 0 @{ VAL_OPEN = 'training Ascent preaim a-main'; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '5' } $world
Show 'ready' 0 @{ VAL_OPEN = 'aim ready'; VAL_BOTS = '9'; VAL_WEAPON = 'Vandal'; VAL_TIME = '5' } $room
foreach ($l in 'slice', 'wide', 'repeek', 'jett-smoke-peek') { Show "lesson_$l" 0 @{ VAL_OPEN = "lesson $l demo"; VAL_BOTS = '3'; VAL_WEAPON = 'Vandal'; VAL_TIME = $(if ($l -like 'jett*') { '3.9' } else { '5' }) } $room }
Show 'lesson_dash' 0 @{ VAL_OPEN = 'lesson jett-dash-in practice'; VAL_BOTS = '3'; VAL_WEAPON = 'Vandal'; VAL_TIME = '4' } $room
Show 'lessons' 1 @{ VAL_TAB = '0'; VAL_SUBTAB = '4'; VAL_TIME = '2' } "$($work.FullName)\data\Menu.map"
Get-ChildItem "$($work.FullName)\route22\results" -Filter *.jsonl -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName "$Folder\route.jsonl" }
