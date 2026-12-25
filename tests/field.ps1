# Walks the programs given at dispatch time and writes the reports to the job summary.
# Programs only show up as P01, P02 and so on: what we find goes to their owners, not into this repo.
param([string]$tool)
$tool = (Resolve-Path $tool).Path
$subjects = (Get-Content $env:GITHUB_EVENT_PATH -Raw | ConvertFrom-Json).inputs.subjects | ConvertFrom-Json
$work = New-Item -ItemType Directory "$env:RUNNER_TEMP\field" -Force
Set-Location $work
$out = [System.Text.StringBuilder]::new()
function Say($s) { [void]$out.AppendLine($s) }
function Folder($u) { [Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($u))).Substring(0, 8) }
$folder = ${function:Folder}.ToString()

$subjects.s.u | Sort-Object -Unique | ForEach-Object -ThrottleLimit 6 -Parallel {
  ${function:Folder} = $using:folder
  $d = Folder $_
  curl.exe -sSL --max-time 240 -o "$d.bin" $_ 2>$null
  7z x -y "-o$d" "$d.bin" *> $null
  Get-ChildItem $d -Recurse -Filter app-64.7z -ErrorAction Ignore | ForEach-Object { 7z x -y "-o$d" $_.FullName *> $null }
  Remove-Item "$d.bin" -ErrorAction Ignore
}

$total = @{}
$i = 0
foreach ($s in $subjects.s) {
  $i++
  $id = 'P{0:d2}' -f $i
  $exe = Get-ChildItem (Folder $s.u) -Recurse -Filter $s.x -ErrorAction Ignore | Sort-Object { $_.FullName -notmatch 'x64' } | Select-Object -First 1
  if (-not $exe) { Say "## $id not found"; continue }
  $line = "--wait $($s.w) --json r.json --record w.json"
  if ($s.k -and $s.k -ne '-') { $line += " --open `"$($s.k)`"" }
  $line += " -- `"$($exe.FullName)`" $($s.a)"
  Remove-Item r.json, w.json, r.txt -ErrorAction Ignore
  $p = Start-Process $tool $line -RedirectStandardOutput r.txt -PassThru
  $null = $p.Handle
  if (-not $p.WaitForExit(150000)) { $p.Kill(); Say "## $id timeout"; continue }
  Say "## $id exit $($p.ExitCode)"
  $mask = [regex]::Escape($s.m) + '|' + [regex]::Escape($exe.BaseName)
  $text = (Get-Content r.txt -Encoding utf8) -replace '^window ".*"', 'window' -replace 'Window "[^"]*"', 'Window' -replace $mask, '(app)'
  Say (($text | Where-Object { $_.Trim() } | Select-Object -First 90) -join "`n")
  $added = (Get-Content w.json -Raw -ErrorAction Ignore | ConvertFrom-Json).elements | Where-Object added | Group-Object type | ForEach-Object { "$($_.Name) $($_.Count)" }
  if ($added) { Say "added: $($added -join ', ')" }
  foreach ($f in (Get-Content r.json -Raw -ErrorAction Ignore | ConvertFrom-Json).findings) { $total[$f.verdict]++ }
}
Say "## all windows"
foreach ($k in $total.Keys | Sort-Object) { Say "$k $($total[$k])" }
"~~~text`n$out`n~~~" | Add-Content $env:GITHUB_STEP_SUMMARY
exit 0
