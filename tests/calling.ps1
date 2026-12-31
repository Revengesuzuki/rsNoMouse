# The Action runs in somebody's project. Its build step has to work next to any files there, and to leave them alone.
# The files here have the names of the programs and libraries of Windows and of a compiler. Each only writes a note when it runs.
param([string]$Impostor, [string]$Library)
$ErrorActionPreference = 'Stop'
$Impostor, $Library = (Resolve-Path $Impostor).Path, (Resolve-Path $Library).Path
$root = (Resolve-Path "$PSScriptRoot/..").Path
$text = (Get-Content -Raw "$root/action.yml") -replace "`r", ''
if ($text -notmatch '(?s)id: build.*?run: \|\n(.*?)\n    - name:') { throw 'no build step in action.yml' }
$step = $Matches[1]
$room = Join-Path $env:RUNNER_TEMP 'a calling project'
Remove-Item -Recurse -Force $room -ErrorAction Ignore
$project = (New-Item -ItemType Directory "$room\project").FullName
$programs = @((Get-ChildItem "$env:SystemRoot\System32\*.exe").Name) + @('cl', 'link', 'lib', 'rc', 'mt', 'cvtres', 'MSBuild', 'Tracker', 'VCTIP', 'mspdbsrv', 'vswhere', 'vcpkg', 'cmake', 'ninja', 'nmake', 'git', 'pwsh', 'python', 'VBCSCompiler', 'csc', 'dumpbin' | ForEach-Object { "$_.exe" }) | Sort-Object -Unique
$libraries = @((Get-ChildItem "$env:SystemRoot\System32\*.dll").Name) | Sort-Object -Unique
foreach ($name in $programs) { [IO.File]::Copy($Impostor, "$project\$name") }
foreach ($name in $libraries) { [IO.File]::Copy($Library, "$project\$name") }
"$($programs.Count) programs and $($libraries.Count) libraries"
if ($programs.Count -lt 200 -or $libraries.Count -lt 500) { throw 'too few names' }
$before = (Get-ChildItem -Recurse -File $project | ForEach-Object { "$($_.FullName) $($_.Length) $($_.LastWriteTimeUtc.Ticks)" }) -join "`n"
# The step as it is, and once more in the folder of the caller, to see what this test would notice.
$line = '(?m)^ *Set-Location [^\n]*\n'
if ($step -notmatch $line) { throw 'the build step stays in the folder of the caller' }
$bad = 0
foreach ($kind in 'as it is', 'without its folder') {
  $temp = (New-Item -ItemType Directory "$room\$kind").FullName
  Set-Content "$temp\step.ps1" $(if ($kind -eq 'as it is') { $step } else { $step -replace $line, '' })
  $old = $env:RUNNER_TEMP, $env:GITHUB_OUTPUT, $env:SOURCE
  $env:RUNNER_TEMP, $env:GITHUB_OUTPUT, $env:SOURCE = $temp, "$temp\output.txt", $root
  Push-Location $project
  & (Get-Process -Id $PID).Path -NoProfile -File "$temp\step.ps1"
  $code = $LASTEXITCODE
  Pop-Location
  $env:RUNNER_TEMP, $env:GITHUB_OUTPUT, $env:SOURCE = $old
  $built = @(Get-ChildItem "$temp\rsnomouse-*\Release\rsnomouse.exe").Count
  $notes = @(Get-ChildItem $project -Filter *.ran)
  "$kind`: exit code $code, built $built, notes $($notes.Count)"
  if ($kind -eq 'as it is') {
    if ($code -or $built -ne 1 -or $notes) { "::error::the build step did not work alone"; $notes.Name; $bad = 1 }
    $after = (Get-ChildItem -Recurse -File $project | ForEach-Object { "$($_.FullName) $($_.Length) $($_.LastWriteTimeUtc.Ticks)" }) -join "`n"
    if ($after -ne $before) { '::error::the build step changed files of the project'; $bad = 1 }
  }
  $notes | Remove-Item
}
Remove-Item -Recurse -Force $room
exit $bad
