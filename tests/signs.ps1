# SPDX-License-Identifier: GPL-3.0-or-later
# Windows Forms and WPF: every control of theirs shows the focus, and only the buttons that were made without a sign may be reported.
param([string]$bin, [switch]$pages)
$there = New-Item -ItemType Directory -Force "$env:RUNNER_TEMP/signs"
Set-Location $there
$forms = @'
Add-Type -AssemblyName System.Windows.Forms
[Windows.Forms.Application]::EnableVisualStyles()
$f = New-Object Windows.Forms.Form
$f.Text = 'Forms'; $f.Width = 700; $f.Height = 600
$y = 10
foreach ($k in 'Button','CheckBox','RadioButton','LinkLabel','TextBox','ComboBox','NumericUpDown','TrackBar','ListBox','TreeView','ListView','DateTimePicker','CheckedListBox') {
  $c = New-Object "Windows.Forms.$k"
  $c.Left = 20; $c.Top = $y; $c.Width = 200; if ($k -match 'List|Tree' -and $k -ne 'LinkLabel') { $c.Height = 40 }
  try { $c.Text = $k } catch {}
  if ($c.Items -and $k -ne 'ListView') { [void]$c.Items.Add('one') }
  if ($k -eq 'TreeView') { [void]$c.Nodes.Add('one') }
  $c.TabStop = $true
  $f.Controls.Add($c); $y += $c.Height + 10
}
$x = 20
foreach ($s in 'Flat','Popup','Standard') { $b = New-Object Windows.Forms.Button; $b.FlatStyle = $s; $b.Text = "Style $s"; $b.Left = 300; $b.Top = $x; $b.Width = 150; $x += 40; $f.Controls.Add($b) }
$b = New-Object Windows.Forms.Button; $b.Image = [Drawing.SystemIcons]::Information.ToBitmap(); $b.AccessibleName = 'Picture'; $b.Left = 300; $b.Top = $x; $b.Width = 60; $b.Height = 50; $f.Controls.Add($b)
[Windows.Forms.Application]::Run($f)
'@
$wpf = @'
Add-Type -AssemblyName PresentationFramework
[xml]$x = @"
<Window xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml' Title='Wpf' Width='600' Height='600'>
<StackPanel Margin='20'>
<Button Margin='6'>Button</Button><CheckBox Margin='6'>CheckBox</CheckBox><RadioButton Margin='6'>RadioButton</RadioButton>
<TextBlock Margin='6'><Hyperlink>Link</Hyperlink></TextBlock><TextBox Margin='6'>text</TextBox>
<ComboBox Margin='6' SelectedIndex='0'><ComboBoxItem>one</ComboBoxItem></ComboBox><Slider Margin='6'/><ListBox Margin='6'><ListBoxItem>one</ListBoxItem></ListBox>
<TabControl Margin='6' Height='60'><TabItem Header='tab one'/><TabItem Header='tab two'/></TabControl>
<Button Margin='6' FocusVisualStyle='{x:Null}'><Button.Template><ControlTemplate TargetType='Button'><Border Background='LightGray'><TextBlock Text='Nothing'/></Border></ControlTemplate></Button.Template>Nothing</Button>
<Button Margin='6'><Button.Template><ControlTemplate TargetType='Button'><Border Background='LightGray'><TextBlock Text='Own look'/></Border></ControlTemplate></Button.Template>Own look</Button>
<Button Margin='6' FocusVisualStyle='{x:Null}'>No frame</Button>
</StackPanel></Window>
"@
[void][Windows.Markup.XamlReader]::Load((New-Object Xml.XmlNodeReader $x)).ShowDialog()
'@
$page = @'
<!doctype html><title>Page</title><style>body{font:16px sans-serif}p{margin:14px}.n:focus,.n:focus-visible{outline:none}.c:focus{outline:none;background:#036;color:#fff}.g:focus{outline:none;box-shadow:0 0 0 3px #06c}.t{transition:box-shadow .5s}</style>
<p><button>Button</button> <button class=n>Nothing</button> <button class=c>Color</button> <button class="g t">Glow</button>
<p><a href="#a">Link</a> <a href="#b" class=n>Nothing link</a> <a href="#c">Last link</a>
<p><input type=checkbox aria-label=Tick> <input type=checkbox class=n aria-label="Nothing tick"> <input type=radio aria-label=Radio> <input type=range aria-label=Range>
<p><input aria-label=Text value=text> <input class=n aria-label="Text without a frame" value=text> <select aria-label=Choice><option>one</select> <textarea aria-label=Area></textarea>
<p><button class=n>Nothing at the end</button> <button>End</button>
'@
Set-Content forms.ps1 $forms
Set-Content wpf.ps1 $wpf
$shell = "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe", '-NoProfile', '-ExecutionPolicy', 'Bypass', '-WindowStyle', 'Hidden', '-File'
$all = [ordered]@{ forms = $shell + "$there\forms.ps1"; wpf = $shell + "$there\wpf.ps1" }
$wanted = @{ forms = @(); wpf = @('Button "Nothing"') }
if ($pages) {
  Set-Content -Encoding utf8 page.html $page
  $all.page = @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe", "--user-data-dir=$there\profile", '--no-first-run', '--no-default-browser-check', '--disable-sync', '--window-size=900,650', "--app=file:///$("$there" -replace '\\','/')/page.html")
}
$bad = 0
foreach ($name in $all.Keys) {
  & "$bin/rsnomouse.exe" --wait 8000 --record "$name.json" --picture "$name.png" --json "$name-report.json" -- @($all[$name])
  $r = Get-Content -Raw "$name-report.json" | ConvertFrom-Json
  $walk = Get-Content -Raw "$name.json" | ConvertFrom-Json
  # What was seen, so that a red run says why.
  foreach ($s in $walk.steps) {
    $to = if ($s.uia -gt 0) { $s.uia } elseif ($s.win32 -gt 0) { $s.win32 } else { -1 }
    if ($to -gt 0) { "$($s.key): $($walk.elements[$to].type) '$($walk.elements[$to].name)' came $($s.came), the one before went $($s.went)" }
  }
  $found = @($r.findings | Where-Object verdict -EQ 'no focus sign' | ForEach-Object what)
  "$name gave: $($found -join ', ')"
  if ($wanted.Contains($name) -and ($found -join '|') -ne ($wanted[$name] -join '|')) { "::error::$name gave '$($found -join ', ')', expected '$($wanted[$name] -join ', ')'"; $bad++ }
  if ($walk.steps.Count -lt 10) { "::error::$name was not walked: $($walk.problem)"; $bad++ }
}
exit [int]($bad -gt 0)
