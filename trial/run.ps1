# Trial run. Subjects and the key come in at dispatch time; results leave encrypted.
$ErrorActionPreference = 'Continue'
$ev = Get-Content $env:GITHUB_EVENT_PATH -Raw | ConvertFrom-Json
$in = $ev.inputs.subjects | ConvertFrom-Json
$out = New-Object System.Text.StringBuilder
function Say($s) { [void]$out.AppendLine($s) }
function Probe($name, $wait, $keys, $exe, $rest) {
  $log = "$pwd\o.txt"; Remove-Item $log -ErrorAction Ignore
  $a = @($wait, "`"$keys`"", "`"$exe`"") + $rest
  $p = Start-Process -FilePath "$pwd\probe.exe" -ArgumentList $a -RedirectStandardOutput $log -PassThru
  $null = $p.Handle
  if (-not $p.WaitForExit(100000)) { $p.Kill(); Say "## $name TIMEOUT" } else { Say "## $name exit=$($p.ExitCode)" }
  if (Test-Path $log) { Say ((Get-Content $log -Encoding utf8) -join "`n") }
}
Probe 'fixture' 1500 '-' "$pwd\fixture.exe" @()
Probe 'fixture trap' 1500 '-' "$pwd\fixture.exe" @('trap')
# The old Microsoft checker, on the same window.
$acc = Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin' -Recurse -Filter AccCheckConsole.exe -ErrorAction Ignore | Where-Object FullName -match 'x64' | Select-Object -Last 1
Say "## AccChecker: $($acc.FullName)"
if ($acc) { foreach ($m in '', 'trap') { foreach ($r in 'CheckTabbingUia', 'CheckTabbing') {
  $f = if ($m) { Start-Process "$pwd\fixture.exe" $m -PassThru } else { Start-Process "$pwd\fixture.exe" -PassThru }
  Start-Sleep 2
  $p = Start-Process $acc.FullName "-window `"rs fixture`" -enable $r -logfile `"$pwd\acc.xml`"" -RedirectStandardOutput "$pwd\acc.txt" -PassThru
  $null = $p.Handle
  if (-not $p.WaitForExit(40000)) { $p.Kill(); Say "# $m $r TIMEOUT" } else { Say "# $m $r exit=$($p.ExitCode)" }
  Say ((Get-Content "$pwd\acc.txt" -ErrorAction Ignore | Select-Object -First 25) -join "`n")
  Stop-Process $f -ErrorAction Ignore
} } }
New-Item -ItemType Directory s -Force | Out-Null
$jobs = $in.s | Where-Object u | Sort-Object u -Unique | ForEach-Object -ThrottleLimit 6 -Parallel {
  $h = [BitConverter]::ToString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($_.u))).Replace('-', '').Substring(0, 8)
  curl.exe -sSL --max-time 240 -o "s\$h.bin" $_.u 2>$null
  7z x -y "-os\$h" "s\$h.bin" *> $null
  if (-not (Test-Path "s\$h")) { New-Item -ItemType Directory "s\$h" | Out-Null }
  if ($_.u -match '\.exe$') { Copy-Item "s\$h.bin" "s\$h\$(Split-Path $_.u -Leaf)" }
  Remove-Item "s\$h.bin" -ErrorAction Ignore
}
foreach ($s in $in.s) {
  $h = [BitConverter]::ToString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($s.u))).Replace('-', '').Substring(0, 8)
  $x = Get-ChildItem "s\$h" -Recurse -Filter $s.x -ErrorAction Ignore | Select-Object -First 1
  if (-not $x) { Say "## $($s.n) NOT FOUND"; continue }
  Probe $s.n $s.w $s.k $x.FullName @($s.a | Where-Object { $_ })
}
$aes = [Security.Cryptography.Aes]::Create(); $aes.Key = [Convert]::FromHexString($in.key)
$ms = New-Object IO.MemoryStream; $gz = New-Object IO.Compression.GZipStream($ms, [IO.Compression.CompressionLevel]::Optimal)
$b = [Text.Encoding]::UTF8.GetBytes($out.ToString()); $gz.Write($b, 0, $b.Length); $gz.Close()
$z = $ms.ToArray(); $c = $aes.CreateEncryptor().TransformFinalBlock($z, 0, $z.Length)
'RSBEGIN' + [Convert]::ToHexString($aes.IV) + ':' + [Convert]::ToBase64String($c) + 'RSEND' | Add-Content $env:GITHUB_STEP_SUMMARY
Write-Host "done, $($in.s.Count) subjects"
exit 0
