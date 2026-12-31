# Only on the draft branch: do the pictures tell a control that shows the focus from one that does not?
param([string]$bin)
$ErrorActionPreference = 'Continue'
$out = New-Item -ItemType Directory -Force trial-out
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
<Window xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' Title='Wpf' Width='600' Height='600'>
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
Set-Content forms.ps1 $forms; Set-Content wpf.ps1 $wpf; Set-Content -Encoding utf8 page.html $page
$ps = "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
$chrome = @("$env:ProgramFiles\Google\Chrome\Application\chrome.exe", "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe") | Where-Object { Test-Path $_ }
foreach ($round in 1..3) {
  $all = [ordered]@{
    signs  = @("$bin/planted.exe", 'signs')
    styled = @("$bin/planted.exe", 'signs', 'styled')
    blind  = @("$bin/planted.exe", 'blind')
    forms  = @($ps, '-NoProfile', '-ExecutionPolicy', 'Bypass', '-WindowStyle', 'Hidden', '-File', "$PWD/forms.ps1")
    wpf    = @($ps, '-NoProfile', '-ExecutionPolicy', 'Bypass', '-WindowStyle', 'Hidden', '-File', "$PWD/wpf.ps1")
  }
  $n = 0
  foreach ($c in $chrome) { $n++; $all["page$n"] = @($c, "--user-data-dir=$env:RUNNER_TEMP\profile$round$n", '--no-first-run', '--no-default-browser-check', '--disable-sync', '--window-size=900,650', "--app=file:///$($PWD -replace '\\','/')/page.html") }
  foreach ($name in $all.Keys) {
    $file = "trial-out/$name-$round.json"
    $started = Get-Date
    $wait = if ($name -match 'signs|styled|blind') { 1500 } else { 7000 }
    $said = & "$bin/rsnomouse.exe" --wait $wait --record $file --picture "trial-out/$name-$round.png" -- @($all[$name]) 2>&1 | Out-String
    "== $name $round exit $LASTEXITCODE $([int]((Get-Date) - $started).TotalSeconds) s"
    if (-not (Test-Path $file)) { $said; continue }
    $r = Get-Content -Raw $file | ConvertFrom-Json
    if ($r.problem -or $r.cut) { "problem: $($r.problem) $($r.cut)" }
    $r.notes
    $seen = [ordered]@{}
    $here = if ($r.start.uia -gt 0) { $r.start.uia } else { $r.start.win32 }
    foreach ($s in $r.steps) {
      $to = if ($s.uia -gt 0) { $s.uia } else { $s.win32 }
      $d = if ($s.key -eq 'Tab') { '' } else { 'b' }
      if ($to -gt 0) { if (-not $seen[[string]$to]) { $seen[[string]$to] = @() }; $seen[[string]$to] += "in$d=" + $(if ($null -ne $s.came) { $s.came } else { '-' }) }
      if ($here -gt 0) { if (-not $seen[[string]$here]) { $seen[[string]$here] = @() }; $seen[[string]$here] += "out$d=" + $(if ($null -ne $s.went) { $s.went } else { '-' }) }
      $here = $to
    }
    foreach ($k in $seen.Keys) { $e = $r.elements[[int]$k]; "  $($e.type) '$($e.name)' $($e.class) [$($e.rect -join ',')] $($seen[$k] -join ' ')" }
  }
}
exit 0
