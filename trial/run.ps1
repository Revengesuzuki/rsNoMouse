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
$accDirs = @(Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin' -Recurse -Filter AccCheckConsole.exe -ErrorAction Ignore | ForEach-Object { $_.DirectoryName })
function Acc($dir, $line) {
  $p = Start-Process "$dir\AccCheckConsole.exe" $line -WorkingDirectory $dir -RedirectStandardOutput "$pwd\acc.txt" -PassThru
  $null = $p.Handle
  $script:accExit = if ($p.WaitForExit(60000)) { "exit=$($p.ExitCode)" } else { $p.Kill(); 'TIMEOUT' }
  $script:accText = @(Get-Content "$pwd\acc.txt" -ErrorAction Ignore)
}
$title = '-window "rs fixture"'
foreach ($dir in $accDirs) {
  $arch = Split-Path (Split-Path $dir) -Leaf
  foreach ($v in 'VerificationRoutines.dll', 'UIAVerifications.dll') {
    Acc $dir "-list $v"; Say "# $arch list $v $accExit"; Say (($accText | Select-Object -First 45) -join "`n")
  }
  foreach ($m in 'plain', 'trap') { foreach ($q in @('CheckTabbing', 'VerificationRoutines.dll'), @('CheckTabbingUia', 'UIAVerifications.dll')) {
    $f = Start-Process "$pwd\fixture.exe" $m -PassThru; Start-Sleep 2
    Acc $dir ($title + ' -enable ' + $q[0] + ' ' + $q[1])
    Say "# $arch $m $($q[0]) $accExit"; Say (($accText | Where-Object { $_.Trim() } | Select-Object -First 70) -join "`n")
    Stop-Process $f -ErrorAction Ignore
  } }
}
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
    foreach ($q in @('CheckTabbing', 'VerificationRoutines.dll'), @('CheckTabbingUia', 'UIAVerifications.dll')) {
      Acc $accDirs[-1] ('-hwnd ' + $f.MainWindowHandle + ' -enable ' + $q[0] + ' ' + $q[1])
      Say "## $id old checker $($q[0]) $accExit"; Say (($accText | Where-Object { $_ -match '^\[|Text:|count' } | Group-Object | ForEach-Object { "$($_.Count)x $($_.Name)" } | Select-Object -First 25) -join "`n")
    }
    Stop-Process $f -ErrorAction Ignore
  }
  Probe $id $s.w $s.k $x.FullName @($s.a | Where-Object { $_ }) ([regex]::Escape($s.m) + '|' + [regex]::Escape($x.BaseName))
}
"~~~text`n$($out.ToString())`n~~~" | Add-Content $env:GITHUB_STEP_SUMMARY
Write-Host "done, $($in.s.Count) subjects"
exit 0
