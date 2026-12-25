# Walks the programs given at dispatch time and writes the reports to the job summary.
# With "k": "?" it looks up the keys for the settings and up to two more dialogs first.
# "i" holds the switches of an installer that has to run first. Only for machines that are thrown away afterwards.
# "d" holds dialog templates in base64. They are shown without their program, one after the other.
# Programs only show up as P01, P02 and so on: what we find goes to their owners, not into this repo.
param([string]$tool, [string]$menukeys, [string]$dialogs)
$tool = (Resolve-Path $tool).Path
$menukeys = (Resolve-Path $menukeys).Path
$dialogs = (Resolve-Path $dialogs).Path
$subjects = (Get-Content $env:GITHUB_EVENT_PATH -Raw | ConvertFrom-Json).inputs.subjects | ConvertFrom-Json
$work = New-Item -ItemType Directory "$env:RUNNER_TEMP\field" -Force
$walks = New-Item -ItemType Directory "$env:RUNNER_TEMP\walks" -Force
Set-Location $work
$out = [System.Text.StringBuilder]::new()
function Say($s) { [void]$out.AppendLine($s) }
function Folder($u) { [Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($u))).Substring(0, 8) }
$folder = ${function:Folder}.ToString()

$clock = [Diagnostics.Stopwatch]::StartNew()
$subjects.s.u | Sort-Object -Unique | ForEach-Object -ThrottleLimit 8 -Parallel {
  ${function:Folder} = $using:folder
  $d = Folder $_
  curl.exe -sSL --max-time 90 --max-filesize 200000000 -o "$d.bin" $_ 2>$null
  7z x -y "-o$d" "$d.bin" *> $null
  Get-ChildItem $d -Recurse -Filter app-64.7z -ErrorAction Ignore | ForEach-Object { 7z x -y "-o$d" $_.FullName *> $null }
  # A program that is one file, or an installer 7-Zip cannot read.
  if ($_ -like '*.exe') { $null = New-Item -ItemType Directory $d -Force; Move-Item "$d.bin" "$d\$([IO.Path]::GetFileName($_))" }
  Remove-Item "$d.bin" -ErrorAction Ignore
}
Say "downloads: $([int]$clock.Elapsed.TotalSeconds) s"

$total = @{}
$i = 0
foreach ($s in $subjects.s) {
  $i++
  $id = 'P{0:d2}' -f $i
  if ($clock.Elapsed.TotalMinutes -gt $subjects.minutes) { Say "## $id and later: out of time"; break }
  if ($s.i) {
    $setup = "$work\$(Folder $s.u)\$([IO.Path]::GetFileName($s.u))"
    $p = Start-Process $setup "$($s.i) /DIR=`"$work\$(Folder $s.u)\installed`"" -PassThru
    $null = $p.Handle
    if (-not $p.WaitForExit(60000)) { $p.Kill(); Say "## $id installer: timeout"; continue }
  }
  $exe = Get-ChildItem (Folder $s.u) -Recurse -Filter $s.x -ErrorAction Ignore | Sort-Object { $_.FullName -notmatch 'x64' } | Select-Object -First 1
  if (-not $exe) { Say "## $id not found"; continue }
  $keys = @($s.k)
  if ($s.k -eq '?') {
    Remove-Item m.txt -ErrorAction Ignore
    $p = Start-Process $menukeys "$($s.w) `"$($exe.FullName)`"" -RedirectStandardOutput m.txt -PassThru
    $null = $p.Handle
    if (-not $p.WaitForExit(40000)) { $p.Kill(); Say "## $id menus: timeout"; continue }
    $lines = @(Get-Content m.txt)
    $keys = @($lines | Where-Object { $_ -notlike '#*' } | ForEach-Object { ($_ -split "`t")[0] })
    if (-not $keys) { Say "## $id $($lines -join ' ')"; continue }
  }
  $n = 0
  foreach ($k in $keys) {
    $n++
    $line = "--wait $($s.w) --json r.json --record `"$walks\$id-$n.json`" --picture `"$walks\$id-$n.png`""
    if ($k -and $k -ne '-') { $line += " --open `"$k`"" }
    foreach ($b in $s.b) { $line += " --dismiss `"$b`"" }
    if ($s.l) { $line += " --leave `"$($s.l)`"" }
    $line += " -- `"$($exe.FullName)`" $($s.a)"
    Remove-Item r.json, r.txt -ErrorAction Ignore
    $p = Start-Process $tool $line -RedirectStandardOutput r.txt -PassThru
    $null = $p.Handle
    if (-not $p.WaitForExit(150000)) { $p.Kill(); Say "## $id-$n timeout"; continue }
    $r = Get-Content r.json -Raw -ErrorAction Ignore | ConvertFrom-Json
    $count = @($r.findings | Group-Object verdict | ForEach-Object { "$($_.Name) $($_.Count)" }) -join ', '
    Say "$id-$n [$k] exit $($p.ExitCode), $($r.focused) of $($r.controls), unexplained $($r.unexplained), added $($r.added): $count"
    foreach ($f in $r.findings) { $total[$f.verdict]++ }
  }
}
$n = 0
if ($subjects.d) { $subjects.d | Set-Content pool.txt }
foreach ($d in $subjects.d) {
  $n++
  $id = 'D{0:d2}' -f $n
  if ($clock.Elapsed.TotalMinutes -gt $subjects.minutes) { Say "$id and later: out of time"; break }
  $p = Start-Process $dialogs "pool.txt $n `"$walks\$id.txt`"" -PassThru
  $null = $p.Handle
  if (-not $p.WaitForExit(15000)) { $p.Kill(); Say "$id arrows: timeout" } elseif ($p.ExitCode) { Say "$id not shown, $($p.ExitCode)"; continue }
  Remove-Item r.json -ErrorAction Ignore
  $p = Start-Process $tool "--wait 500 --json r.json --record `"$walks\$id.json`" -- `"$dialogs`" pool.txt $n" -RedirectStandardOutput r.txt -PassThru
  $null = $p.Handle
  if (-not $p.WaitForExit(120000)) { $p.Kill(); Say "$id timeout"; continue }
  $r = Get-Content r.json -Raw -ErrorAction Ignore | ConvertFrom-Json
  $count = @($r.findings | Group-Object verdict | ForEach-Object { "$($_.Name) $($_.Count)" }) -join ', '
  Say "$id exit $($p.ExitCode), $($r.focused) of $($r.controls): $count"
  foreach ($f in $r.findings) { $total[$f.verdict]++ }
}
Say "all windows: $(@($total.Keys | Sort-Object | ForEach-Object { "$_ $($total[$_])" }) -join ', '); $([int]$clock.Elapsed.TotalSeconds) s"
"~~~text`n$out`n~~~" | Add-Content $env:GITHUB_STEP_SUMMARY
exit 0
