# What does a run leave behind? Files, settings, keys and programs before and after, on a real Windows.
# Takes the folder with rsnomouse.exe, planted.exe and witness.exe. Everything it makes is in a folder of its own.
param([string]$Built)
$ErrorActionPreference = 'Stop'
$bad = 0
function Fault($text) { "::error::$text"; $script:bad++ }
$room = Join-Path $env:RUNNER_TEMP 'some project'
Remove-Item -Recurse -Force $room -ErrorAction Ignore
New-Item -ItemType Directory "$room\tool", "$room\src", "$room\elsewhere" | Out-Null
Copy-Item "$Built\rsnomouse.exe" "$room\tool"
Copy-Item "$Built\planted.exe" $room
$logs = (New-Item -ItemType Directory -Force "$env:RUNNER_TEMP\witness logs").FullName
$witness = (Resolve-Path "$Built\witness.exe").Path
$tool = "$room\tool\rsnomouse.exe"
Set-Content "$room\src\main.cpp" 'int main() {}'
Set-Content "$room\notes.txt" 'mine'
Set-Content "$room\locked.txt" 'mine'
Set-ItemProperty "$room\locked.txt" IsReadOnly $true
Set-Content "$room\elsewhere\outside.txt" 'mine'
Set-Location $room

# For every file its length, time and, up to 1 MB, its content. For every setting in the registry its value.
Add-Type -TypeDefinition @'
using System; using System.Collections.Concurrent; using System.Collections.Generic; using System.IO; using System.Security.Cryptography; using System.Threading.Tasks; using Microsoft.Win32;
public static class Snapshot {
    public static ConcurrentDictionary<string, string> Files(string folder) {
        var all = new ConcurrentDictionary<string, string>();
        var how = new EnumerationOptions { RecurseSubdirectories = true, IgnoreInaccessible = true, AttributesToSkip = FileAttributes.ReparsePoint };
        Parallel.ForEach(new DirectoryInfo(folder).EnumerateFiles("*", how), f => {
            try {
                string hash = "";
                if (f.Length <= 1 << 20) try { hash = Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(f.FullName))); } catch (IOException) { hash = "in use"; } catch (UnauthorizedAccessException) { hash = "closed"; }
                all[f.FullName] = f.Length + " " + f.LastWriteTimeUtc.Ticks + " " + hash;
            } catch (FileNotFoundException) { }
        });
        return all;
    }
    static void Walk(RegistryKey key, ConcurrentDictionary<string, string> all) {
        all[key.Name] = "";
        foreach (string name in key.GetValueNames()) {
            object v = null;
            try { v = key.GetValue(name, null, RegistryValueOptions.DoNotExpandEnvironmentNames); } catch (Exception) { }
            all[key.Name + " : " + name] = v is byte[] b ? Convert.ToHexString(b) : v is string[] s ? string.Join("|", s) : Convert.ToString(v);
        }
        foreach (string name in key.GetSubKeyNames()) try { using (var k = key.OpenSubKey(name)) if (k != null) Walk(k, all); } catch (Exception) { }
    }
    public static ConcurrentDictionary<string, string> Settings() {
        var all = new ConcurrentDictionary<string, string>();
        Walk(Registry.CurrentUser, all);
        foreach (string name in new[] { "SOFTWARE", @"SYSTEM\CurrentControlSet\Control" }) using (var k = Registry.LocalMachine.OpenSubKey(name)) Walk(k, all);
        return all;
    }
    public static List<string> Differences(ConcurrentDictionary<string, string> a, ConcurrentDictionary<string, string> b) {
        var o = new List<string>();
        foreach (var p in b) if (!a.TryGetValue(p.Key, out var v)) o.Add("new      " + p.Key); else if (v != p.Value) o.Add("changed  " + p.Key);
        foreach (var p in a) if (!b.ContainsKey(p.Key)) o.Add("gone     " + p.Key);
        o.Sort(StringComparer.Ordinal);
        return o;
    }
}
'@
function Look {
  $clock = [Diagnostics.Stopwatch]::StartNew()
  @{ project = [Snapshot]::Files($room); home = [Snapshot]::Files($env:USERPROFILE); temp = [Snapshot]::Files([IO.Path]::GetTempPath()); settings = [Snapshot]::Settings() }
  Write-Host "looked for $([int]$clock.Elapsed.TotalSeconds) seconds"
}
function Watched([string]$how, [string]$with) {
  $log = "$logs\$how.txt"
  & $witness $how $log "`"$tool`" $with"
  if ($LASTEXITCODE) { Fault "the witness did not work: $LASTEXITCODE" }
  @(Get-Content $log)
}
function Left { Start-Sleep 1; @(Get-Process planted, rsnomouse -ErrorAction Ignore).Count }

# Windows is never quite still, and a window alone changes something as well. What happens without rsNoMouse does not count.
$first = Look
$alone = Start-Process .\planted.exe good -PassThru
Start-Sleep 25
$alone | Stop-Process
Start-Sleep 1
$before = Look
$log = Watched watch '--picture window.png --path way.png --json found.json --record walk.json --accept-new list.json -- planted.exe faults'
$after = Look
if ($log[-1] -ne 'exit 0') { Fault "the run ended with $($log[-1])" }
foreach ($place in 'project', 'home', 'temp', 'settings') {
  $noise = @([Snapshot]::Differences($first[$place], $before[$place]) | ForEach-Object { $_.Substring(9) })
  $new = @([Snapshot]::Differences($before[$place], $after[$place]) | Where-Object { -not $_.Substring(9).StartsWith($logs) })
  $rest = @($new | Where-Object { $_.Substring(9) -notin $noise })
  "$place`: $($before[$place].Count) entries, $($new.Count) differ after the run, $($rest.Count) of them did not change without it"
  if ($place -eq 'project') {
    $wanted = 'found.json', 'list.json', 'walk.json', 'way.png', 'window.png' | ForEach-Object { "new      $room\$_" }
    if (Compare-Object $wanted $rest) { Fault 'other files of the project than the five named ones changed'; $rest }
  } else {
    $rest | Select-Object -First 40
    # The temporary folder may lie in the home folder, and the project in neither.
    if ($rest -match 'rsnomouse|planted') { Fault "the run left something in: $place" }
    if ($place -eq 'temp' -and $rest) { Fault 'the run left temporary files' }
  }
}

"--- keys"
$downs = @($log | Where-Object { $_ -match '^key \d+ down' })
"$($downs.Count) keys went down"
if ($downs.Count -lt 10) { Fault 'the witness saw too few keys' }
if ($downs -notmatch 'down planted\.exe$') { Fault 'a key went down while another program had the front' }
if (@($log -match '^key ') -notmatch '^key (9|16|17|160|161|162|163) ') { Fault 'a key other than Tab, Shift and Ctrl' }
if (@($log -match '^key \d+ up').Count -ne $downs.Count -or $log -match '^held') { Fault 'a key stayed down' }
"--- loaded, started, connected"
$modules = @($log -match '^module ' -replace '^module ')
$others = @($modules | Where-Object { $_ -ne $tool -and -not $_.StartsWith("$env:SystemRoot\", 'OrdinalIgnoreCase') })
"$($modules.Count) modules, not from Windows: $($others.Count)"
if ($modules.Count -lt 10 -or $others) { Fault "loaded: $others" }
$children = @($log -match '^child ' | Where-Object { $_ -ne 'child conhost.exe' })
"$children"
if ("$children" -ne 'child planted.exe') { Fault 'another program was started' }
if ($log -match '^net') { Fault 'it used the network' }
if (Left) { Fault 'a program was left running' }

"--- several windows in one run"
Copy-Item "$PSScriptRoot\windows.json" windows.json
$log = Watched watch '--strict --windows windows.json --path plan.png --json several.json -- planted.exe'
$downs = @($log | Where-Object { $_ -match '^key \d+ down' })
"$($downs.Count) keys went down, $($log[-1])"
if ($log[-1] -ne 'exit 1' -or $downs.Count -lt 30) { Fault 'the run with several windows went wrong' }
if ($downs -notmatch 'down planted\.exe$') { Fault 'a key went down while another program had the front' }
# The plan names Ctrl+E and F8.
if (@($log -match '^key ') -notmatch '^key (9|16|17|160|161|162|163|69|119) ') { Fault 'a key that the plan does not name' }
if ($log -match '^held|^net') { Fault 'a key stayed down, or it used the network' }
if (Left) { Fault 'a program was left running' }
# Three of the four windows have a way of Tab. The keys for the fourth do nothing.
if (@(Get-ChildItem -File).Count -ne 13 -or @(Get-ChildItem plan-*.png).Count -ne 3) { Fault "other files than the named ones: $((Get-ChildItem -File).Name)" }

"--- somebody else takes the front"
$log = Watched stand '-- planted.exe good'
"took it $(@($log -match '^front').Count) times, keys that arrived there: $(@($log -match '^got').Count), $($log[-1])"
if ($log -notcontains 'front') { Fault 'the witness never got the front' }
if ($log -match '^got|^held') { Fault 'a key arrived in another window or stayed down' }
if (Left) { Fault 'a program was left running' }

foreach ($how in 'ctrl-c', 'break', 'kill') {
  "--- $how while Tab is down"
  $log = Watched $how '-- planted.exe good'
  "$(@($log -match '^key ').Count) key events, held at the end: $(@($log -match '^held') -join ', '), $($log[-1])"
  if (-not ($log -match '^key 9 down')) { Fault 'there was no key to interrupt' }
  if ($log[-1] -eq 'exit 0') { Fault 'the run was not interrupted' }
  # Nobody can clean up after TerminateProcess, so there the keys are only counted.
  if ($how -ne 'kill' -and $log -match '^held') { Fault 'a key stayed down' }
  if (Left) { Fault 'a program was left running' }
}

"--- names for the output"
$replay = '--replay', 'walk.json'
function Try-It([int]$wanted, [string[]]$with) {
  $said = (& $tool @replay @with 2>&1 | Out-String)
  if ($LASTEXITCODE -ne $wanted) { Fault "$with gave $LASTEXITCODE, expected $wanted`n$said" } else { "$with`: $wanted" }
}
$mine = (Get-FileHash locked.txt).Hash
Try-It 3 '--json', 'locked.txt'
Try-It 3 '--picture', 'locked.txt'
Try-It 3 '--path', 'locked.txt'
Try-It 3 '--path', 'src'
Try-It 3 '--json', 'src'
Try-It 3 '--json', 'no such folder\found.json'
if ((Get-FileHash locked.txt).Hash -ne $mine -or -not (Get-ItemProperty locked.txt).IsReadOnly) { Fault 'a file that is read-only was changed' }
if (@(Get-ChildItem src).Count -ne 1) { Fault 'something was put into a folder' }
Try-It 1 '--json', 'notes.txt'
if (-not (Get-Content -Raw notes.txt).StartsWith('{')) { Fault 'a file that was there was not replaced' }
New-Item -ItemType SymbolicLink link.json -Target "$room\elsewhere\outside.txt" | Out-Null
Try-It 1 '--json', 'link.json'
"behind a link: $(if ((Get-Content -Raw elsewhere\outside.txt).StartsWith('{')) { 'written' } else { 'untouched' }), the link is still one: $((Get-Item link.json).LinkType -eq 'SymbolicLink')"
"$bad faults"
Set-Location $env:RUNNER_TEMP
Remove-Item -Recurse -Force $room
exit [int]($bad -gt 0)
