<#
Starts Hunter if it does not run, and shows its status. Closing the window leaves Hunter running. Only one window stays open: it closes when a newer one
opens, and when Hunter was stopped.

    powershell -File hunter.ps1              # start and show
    powershell -File hunter.ps1 -NoStart     # only show
    powershell -File hunter.ps1 -Install     # start with Windows, by a shortcut in the Startup folder. -Uninstall takes it away
    powershell -File hunter.ps1 -Once        # print the status once
    powershell -File hunter.ps1 -Watch       # no window: hunter.sh runs this to learn whether somebody uses the PC

hunter.sh copies this file to its folder of results, and this script reads and writes only there: status.json (hunter.cpp, every two
seconds), phase.txt and alive (hunter.sh), pause, stop, gpu and window.txt (this script). ASCII only, because Windows PowerShell 5.1 reads it.
#>
param([switch]$NoStart, [switch]$Install, [switch]$Uninstall, [switch]$Once, [switch]$Watch, [string]$Out = $PSScriptRoot,
      [string]$Distro = '', [string]$Command = 'exec ~/velosim-random/src/VeloSim/tools/Hunter/hunter.sh')

if (-not $Distro) { $Distro = try { [IO.File]::ReadAllText((Join-Path $Out 'distro.txt')).Trim() } catch { 'Ubuntu-24.04' } }   # hunter.sh and setup.ps1 write it
$link = Join-Path ([Environment]::GetFolderPath('Startup')) 'Hunter.lnk'
if ($Uninstall) { if (Test-Path $link) { Remove-Item $link }; "Hunter no longer starts with Windows."; exit }
if ($Install) {
    $s = (New-Object -ComObject WScript.Shell).CreateShortcut($link)
    $s.TargetPath = "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
    $s.Arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$(Join-Path $Out 'hunter.ps1')`""
    $s.WorkingDirectory = $Out
    $s.Description = 'Hunter: random designs for VeloSim'
    $s.Save()
    "Hunter starts with Windows: $link"; exit
}

function Read-Text($name) { try { [IO.File]::ReadAllText((Join-Path $Out $name)).Trim() } catch { '' } }
function Test-Alive { if ((Read-Text 'phase.txt') -in 'stopped', 'failed') { return $false }; $f = Get-Item (Join-Path $Out 'alive') -ErrorAction SilentlyContinue; $f -and ((Get-Date) - $f.LastWriteTime).TotalSeconds -lt 20 }
if ($Watch) {   # writes the seconds since the last key or mouse movement, and nothing else about them, until Hunter ends
    Add-Type -Namespace Hunter -Name Input -MemberDefinition @'
[StructLayout(LayoutKind.Sequential)] public struct Last { public uint size, time; }
[DllImport("user32.dll")] static extern bool GetLastInputInfo(ref Last l);
public static uint Seconds() { Last l = new Last(); l.size = 8; if (!GetLastInputInfo(ref l)) return 0; unchecked { return ((uint)Environment.TickCount - l.time) / 1000; } }
'@
    while (Test-Alive) {
        try { [IO.File]::WriteAllText((Join-Path $Out 'idle.txt'), [string][Hunter.Input]::Seconds()) } catch { }
        Start-Sleep 2
    }
    exit
}
function Test-File($name) { Test-Path (Join-Path $Out $name) }
function Set-Mark($name, [bool]$on) {
    $f = Join-Path $Out $name
    if ($on) { [IO.File]::WriteAllText($f, '') } elseif (Test-Path $f) { Remove-Item $f }
}
function Start-Hunter {
    $script:started = Get-Date
    # A hidden window of its own, so that Hunter outlives this one. hunter.sh ends by itself if another one runs.
    Start-Process wsl.exe -WindowStyle Hidden -ArgumentList "-d $Distro -e bash -lc `"$Command`""
}

$e = [string][char]27
$color = @{ green = "$e[92m"; yellow = "$e[93m"; red = "$e[91m"; cyan = "$e[96m"; dim = "$e[90m"; bold = "$e[1m"; off = "$e[0m" }
$bar = [string][char]0x2500
$script:started = [datetime]::MinValue
$script:last = $null
$script:message = ''
$script:asked = $null   # when S was pressed, which asks for a Y

function Get-Status {
    $s = $null
    try { $s = Read-Text 'status.json' | ConvertFrom-Json } catch { }
    if ($s) { $script:last = $s }
    $phase, $detail = (Read-Text 'phase.txt') -split ' ', 2
    $r = @{ data = $script:last; alive = [bool](Test-Alive) }
    if (-not $r.alive) {
        $r.word, $r.why, $r.color = if (((Get-Date) - $script:started).TotalSeconds -lt 30) { 'STARTING', '', 'yellow' }
            elseif ($phase -eq 'failed') { 'FAILED', 'It could not be built. See ~/velosim-random/hunter.log in WSL. Press N to try again.', 'red' }
            else { 'NOT RUNNING', 'Press N to start it.', 'red' }
        return $r
    }
    $state = if ($phase -eq 'running' -and $r.data) { $r.data.state } else { $phase }
    $r.word, $r.why, $r.color = if (Test-File 'stop') { 'STOPPING', 'It finishes the designs that are running.', 'yellow' }
        elseif ($state -in 'pausing', 'stopping') { 'PAUSING', 'Some programs still run.', 'yellow' }
        elseif ($phase -eq 'night') { 'PAUSED', 'Until 7:00 AM, for the timed runs of the night.', 'yellow' }
        elseif (Test-File 'pause') { if ($state -eq 'paused') { 'PAUSED', 'Everything stands still until you press R.', 'yellow' } else { 'PAUSING', 'Some programs still run.', 'yellow' } }
        elseif ($phase -eq 'paused') { 'WAITING', 'A timed run or a test has the processor. It goes on by itself.', 'yellow' }
        elseif ($phase -eq 'building') { 'BUILDING', "The newest VeloSim, $detail. This takes about 15 minutes.", 'cyan' }
        elseif ($phase -eq 'fetching') { 'FETCHING', 'The newest VeloSim.', 'cyan' }
        elseif ($state -eq 'waiting') { 'WAITING', "$(if ($r.data.making_room) { 'A pull request is being tested' } else { 'A timed run has the processor' }). It goes on by itself.", 'yellow' }
        elseif ($state -in 'starting', 'ended') { 'STARTING', '', 'yellow' }
        elseif ($r.data.short_of -eq 'disk') { 'WAITING', 'The disk is nearly full (less than 10 GB free).', 'red' }
        else {
            $n = $r.data.processors
            $why = if ($r.data.idle -ge 180) { "UNLEASHED: all $n processors, nobody is at the PC." } else { "On $n processors, because somebody is at the PC." }
            if ($r.data.short_of) { $why += " Short of $($r.data.short_of)." }
            'RUNNING', $why, 'green'
        }
    $r
}

function Format-Status($r) {
    $d = $r.data
    $c = $color
    $line = { param($name, $value, $note = '', $tint = '') '  {0,-22}{1}{2,9:N0}{3}  {4}{5}{3}' -f $name, $c[$tint], $value, $c.off, $c.dim, $note }
    "  $($c.bold)HUNTER$($c.off)   random designs for VeloSim$(if ($d.machine) { ", on $($d.machine)" })"
    '  ' + $c.dim + ($bar * 66) + $c.off
    "  $($c[$r.color])$($c.bold)$($r.word)$($c.off)  $($r.why)"
    ''
    if ($d) {
        $rate = if ($r.word -eq 'RUNNING') { '{0:N1} a minute' -f $d.rate } else { '' }
        & $line 'Designs today' $d.today $rate 'bold'
        & $line 'Designs in total' $d.total
        ''
        & $line 'Agree' $d.agree '' 'green'
        & $line 'Refused' $d.refused "now: Verilator $($d.refused_verilator), four-state $($d.refused_four), both $($d.refused_both)"
        & $line 'Verilator''s faults' $d.verilator 'known, only counted'
        & $line 'Repeats' $d.repeats 'of a failure that is reported'
        & $line 'Compared with Icarus' ($d.icarus_agrees + $d.icarus_differs) "$($d.icarus_differs) differ"
        if ($d.arcilator_agrees -or $d.arcilator_differs) { & $line 'And with Arcilator' ($d.arcilator_agrees + $d.arcilator_differs) "$($d.arcilator_differs) differ" }
        & $line 'Being shrunk' $d.pending
        if ($d.gpu -or $d.gpu_designs) { & $line 'On the GPU' $d.gpu_designs "$($d.gpu_wrong) wrong. $(if ($d.gpu) { "On: $(if ($d.gpu_doing) { $d.gpu_doing } else { 'starting' })" } else { 'Off' })" }
        if ($d.faults_of) {
            $per = { param($n, $of) '{0:N1}' -f (1000 * $n / $of) }
            $before = if ($d.faults_before_of) { ", before $(& $per $d.faults_before $d.faults_before_of)" } else { '' }
            '  {0,-22}{1,9}  {2}{3}{4}' -f 'Wrong per thousand', (& $per $d.faults $d.faults_of), $c.dim, "with this VeloSim$before", $c.off
        }
        ''
        $tint = if ($d.new) { 'red' } else { 'green' }
        & $line 'NEW FAILURES' $d.new $(if ($d.new) { "latest: $($d.latest)" } else { 'none' }) $tint
        ''
        "  VeloSim $($d.velosim)"
    } else { '  No counts yet.' }
    '  ' + $c.dim + ($bar * 66) + $c.off
    if ($script:asked) { "  $($c.yellow)Stop Hunter until the next sign-in, and close this window? Press Y to stop, any other key to go on.$($c.off)" }
    elseif ($r.alive) { "  P pause  R resume  S stop  G GPU $(if (Test-File 'gpu') { 'off' } else { 'on' })  F failures  Q close" }
    else { "  N start   F failures   Q close this window" }
    "  $($c.dim)$(if ($script:message) { $script:message } else { 'Hunter goes on when you close this window.' })$($c.off)"
}

if (-not $NoStart -and -not $Once -and -not (Test-Alive)) { Start-Hunter }
[Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
if ($Once) { Format-Status (Get-Status); exit }

$Host.UI.RawUI.WindowTitle = 'Hunter'
$shown = ''
$next = [datetime]::MinValue
$ran = $false   # whether Hunter ran while this window was open
# The newest window writes its number here, and the others close themselves then. Ending them from outside would leave their tabs open.
try { [IO.File]::WriteAllText((Join-Path $Out 'window.txt'), [string]$PID) } catch { }
[Console]::CursorVisible = $false
Clear-Host
try {
    while ($true) {
        while ([Console]::KeyAvailable) {
            $key = [string][char]::ToUpperInvariant([Console]::ReadKey($true).KeyChar)
            $next = [datetime]::MinValue
            if ($script:asked) {
                $script:asked = $null
                if ($key -eq 'Y') { Set-Mark 'stop' $true; $script:message = 'Told Hunter to stop.' }
                continue
            }
            $alive = Test-Alive
            switch ($key) {
                'P' { if ($alive) { Set-Mark 'pause' $true; $script:message = 'Told Hunter to pause.' } }
                'R' { if ($alive) { Set-Mark 'pause' $false; $script:message = 'Resumed.' } }
                'S' { if ($alive) { $script:asked = Get-Date } }
                'G' { if ($alive) { $on = -not (Test-File 'gpu'); Set-Mark 'gpu' $on; $script:message = if ($on) { 'The GPU is on. Everything else gets slower.' } else { 'The GPU is off.' } } }
                'N' { if (-not $alive) { Start-Hunter; $script:message = 'Starting Hunter.' } }
                'F' { Start-Process notepad.exe (Join-Path $Out 'findings.md') }
                'Q' { exit }
            }
        }
        if ((Get-Date) -ge $next) {
            $next = (Get-Date).AddSeconds(1)
            $r = Get-Status
            if ($r.alive) { $ran = $true }
            if ((Read-Text 'window.txt') -notin '', [string]$PID) { exit }
            if ($ran -and (Read-Text 'phase.txt') -eq 'stopped') { exit }
            $lines = @(Format-Status $r)
            $size = "$([Console]::WindowWidth)x$([Console]::WindowHeight)"
            $text = ($lines | Select-Object -First ([Math]::Max(1, [Console]::WindowHeight - 1)) | ForEach-Object { "$_$e[K" }) -join "`r`n"
            if ("$size$text" -ne $shown) { $shown = "$size$text"; [Console]::Write("$e[H$text$e[0J") }
            $title = "Hunter: $($r.word.ToLower())" + $(if ($r.data.new) { ", $($r.data.new) new failures" })
            if ($Host.UI.RawUI.WindowTitle -ne $title) { $Host.UI.RawUI.WindowTitle = $title }
        }
        Start-Sleep -Milliseconds 100
    }
} finally { [Console]::CursorVisible = $true }
