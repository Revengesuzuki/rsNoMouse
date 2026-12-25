# Trial run. Subjects come in at dispatch time and show up here only as P01, P02...
$ErrorActionPreference = 'Continue'
$ev = Get-Content $env:GITHUB_EVENT_PATH -Raw | ConvertFrom-Json
$in = $ev.inputs.subjects | ConvertFrom-Json
$out = New-Object System.Text.StringBuilder
function Say($s) { [void]$out.AppendLine($s) }
function Probe($name, $wait, $keys, $exe, $rest, $mask) {
  $log = "$pwd\o.txt"; Remove-Item $log -ErrorAction Ignore
  $a = @($wait, "`"$keys`"", "`"$exe`"") + $rest
  $p = Start-Process -FilePath "$pwd\probe.exe" -ArgumentList $a -RedirectStandardOutput $log -PassThru
  $null = $p.Handle
  if (-not $p.WaitForExit(100000)) { $p.Kill(); Say "## $name TIMEOUT" } else { Say "## $name exit=$($p.ExitCode)" }
  if (-not (Test-Path $log)) { return }
  $t = Get-Content $log -Encoding utf8
  if ($mask) {
    $t = $t -replace '^WINDOW ".*" class', 'WINDOW class' -replace $mask, '(app)'
    $stops = @($t | Where-Object { $_ -match '^  +\d+ ' })
    $t = @($t | Where-Object { $_ -notmatch '^  +\d+ ' -and $_ -ne 'TAB' } | Select-Object -First 60)
    Say "stops: $($stops.Count): $((($stops | Select-Object -First 40) -replace '^ +\d+ ', '' -replace ' \[.*$', '' -replace ' +', ' ') -join ' | ')"
    if ($t.Count -eq 60) { $t += '(cut)' }
  }
  Say ($t -join "`n")
}
Probe 'fixture' 1500 '-' "$pwd\fixture.exe" @()
Probe 'fixture trap' 1500 '-' "$pwd\fixture.exe" @('trap')
# The old Microsoft checker, on the same window.
$acc = Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin' -Recurse -Filter AccCheckConsole.exe -ErrorAction Ignore | Where-Object FullName -match 'x64' | Select-Object -Last 1
$dir = Split-Path $acc.FullName
$dlls = @(Get-ChildItem $dir -Filter *Verif*.dll | ForEach-Object { "`"$($_.FullName)`"" }) -join ' '
function Acc($args1) {
  $p = Start-Process $acc.FullName $args1 -WorkingDirectory $dir -RedirectStandardOutput "$pwd\acc.txt" -PassThru
  $null = $p.Handle
  $r = if ($p.WaitForExit(60000)) { "exit=$($p.ExitCode)" } else { $p.Kill(); 'TIMEOUT' }
  $script:accText = @(Get-Content "$pwd\acc.txt" -ErrorAction Ignore)
  $r
}
Say "## AccChecker files: $((Get-ChildItem $dir).Name -join ', ')"
Say "# list $(Acc "-list $dlls")"; Say (($accText | Select-Object -First 60) -join "`n")
foreach ($m in 'plain', 'trap') { foreach ($q in 'CheckTabbing', 'CheckTabbingUia') {
  $f = Start-Process "$pwd\fixture.exe" $m -PassThru; Start-Sleep 2
  Say "# $m $q $(Acc "-window `"rs fixture`" -enable $q $dlls")"; Say (($accText | Select-Object -First 90) -join "`n")
  Stop-Process $f -ErrorAction Ignore
} }
New-Item -ItemType Directory s -Force | Out-Null
$jobs = $in.s | Where-Object u | Sort-Object u -Unique | ForEach-Object -ThrottleLimit 6 -Parallel {
  $h = [BitConverter]::ToString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($_.u))).Replace('-', '').Substring(0, 8)
  curl.exe -sSL --max-time 240 -o "s\$h.bin" $_.u 2>$null
  7z x -y "-os\$h" "s\$h.bin" *> $null
  if (-not (Test-Path "s\$h")) { New-Item -ItemType Directory "s\$h" | Out-Null }
  if ($_.u -match '\.exe$') { Copy-Item "s\$h.bin" "s\$h\$(Split-Path $_.u -Leaf)" }
  Remove-Item "s\$h.bin" -ErrorAction Ignore
}
$i = 0
foreach ($s in $in.s) {
  $i++; $id = 'P{0:d2}' -f $i
  $h = [BitConverter]::ToString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($s.u))).Replace('-', '').Substring(0, 8)
  $x = Get-ChildItem "s\$h" -Recurse -Filter $s.x -ErrorAction Ignore | Sort-Object { $_.FullName -notmatch 'x64' } | Select-Object -First 1
  if (-not $x) { Say "## $id NOT FOUND"; continue }
  if ($s.c) {
    $f = Start-Process $x.FullName -WorkingDirectory $x.DirectoryName -PassThru; Start-Sleep ($s.w / 1000); $f.Refresh()
    $r = Acc "-hwnd $($f.MainWindowHandle) -enable CheckTabbing $dlls"
    Say "## $id old checker $r, missing: $(@($accText | Where-Object { $_ -match 'not in the tab order|MissingItem' }).Count), errors: $(@($accText | Where-Object { $_ -match '^\[Error' }).Count)"
    Stop-Process $f -ErrorAction Ignore
  }
  Probe $id $s.w $s.k $x.FullName @($s.a | Where-Object { $_ }) ([regex]::Escape($s.m) + '|' + [regex]::Escape($x.BaseName))
}
"~~~text`n$($out.ToString())`n~~~" | Add-Content $env:GITHUB_STEP_SUMMARY
Write-Host "done, $($in.s.Count) subjects"
exit 0
