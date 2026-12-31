# How often does the order of Tab jump, and is it right to say so? Only for the draft of 3.0.0.
param([string]$bin)
$here = $PSScriptRoot
$there = "$env:RUNNER_TEMP/order"
New-Item -ItemType Directory -Force "$there/out/live" | Out-Null
Set-Location $there
"=== the dialogs that Windows itself has, read from its files"
python $here/trial_dialogs.py own "$env:SystemRoot\System32"
Set-Content own.txt (& "$bin/jumps.exe" own)
Get-Content own.txt -Tail 1
Copy-Item own.txt out
$names = @(Get-Content own.txt | Where-Object { $_ -match '([0-9a-f]{12})\.json' } | ForEach-Object { $Matches[1] } | Sort-Object -Unique)
New-Item -ItemType Directory out/own | Out-Null
foreach ($n in $names) { Copy-Item "own/$n.json" out/own }
"=== windows of its own, walked"
foreach ($mode in 'good','faults','commands','signs','styled','orderly','late') {
  & "$bin/rsnomouse.exe" --wait 1500 --record "out/live/$mode.json" --picture "out/live/$mode.png" -- "$bin/planted.exe" $mode | Select-Object -Last 1
}
$shell = "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe", '-NoProfile', '-ExecutionPolicy', 'Bypass', '-STA', '-WindowStyle', 'Hidden', '-Command'
$load = 'Add-Type -AssemblyName System.Windows.Forms; [Windows.Forms.Application]::EnableVisualStyles(); '
$all = [ordered]@{
  open = $load + '(New-Object Windows.Forms.OpenFileDialog).ShowDialog()'
  save = $load + '(New-Object Windows.Forms.SaveFileDialog).ShowDialog()'
  font = $load + '$d = New-Object Windows.Forms.FontDialog; $d.ShowColor = $true; $d.ShowApply = $true; $d.ShowDialog()'
  color = $load + '$d = New-Object Windows.Forms.ColorDialog; $d.FullOpen = $true; $d.ShowDialog()'
  page = $load + '$d = New-Object Windows.Forms.PageSetupDialog; $d.Document = New-Object Drawing.Printing.PrintDocument; $d.ShowDialog()'
  print = $load + '(New-Object Windows.Forms.PrintDialog).ShowDialog()'
  folder = $load + '(New-Object Windows.Forms.FolderBrowserDialog).ShowDialog()'
  preview = $load + '$d = New-Object Windows.Forms.PrintPreviewDialog; $d.Document = New-Object Drawing.Printing.PrintDocument; $d.ShowDialog()'
  grid = $load + '$f = New-Object Windows.Forms.Form; $f.Width = 700; $f.Height = 500; $g = New-Object Windows.Forms.PropertyGrid; $g.SelectedObject = $f; $g.Dock = "Left"; $f.Controls.Add($g); [Windows.Forms.Application]::Run($f)'
}
foreach ($name in $all.Keys) {
  & "$bin/rsnomouse.exe" --wait 8000 --record "out/live/$name.json" --picture "out/live/$name.png" -- @($shell + $all[$name]) | Select-Object -First 2 -Last 1
}
Set-Content out/live.txt (& "$bin/jumps.exe" out/live)
Get-Content out/live.txt
exit 0
