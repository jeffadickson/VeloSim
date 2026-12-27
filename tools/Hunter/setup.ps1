<#
Sets up Hunter on a Windows PC: checks what is there, shows what is missing, asks once, installs it and starts Hunter. It can be run again at
any time and goes on where it stopped. setup.cmd starts it with a double click. It needs setup.sh next to it.

    powershell -ExecutionPolicy Bypass -File setup.ps1             # check, ask, install, start
    powershell -ExecutionPolicy Bypass -File setup.ps1 -Check      # only check
    ... -Name lab-pc                                               # the name on every find. Without it, the PC's name
    ... -ResultsInFile                                             # nothing is sent to GitHub; the results are one file
    ... -NoStart                                                   # neither start Hunter nor add it to the programs that start with Windows

Hunter gets an Ubuntu 24.04 of its own in WSL, called Hunter, so nothing in another Ubuntu changes, and
"wsl --unregister Hunter" takes all of it away again. The GitHub sign-in is the one of Git for Windows, which Windows keeps in its Credential
Manager. No password or token is written to a file. ASCII only, because Windows PowerShell 5.1 reads it.
#>
param([switch]$Check, [switch]$ResultsInFile, [switch]$NoStart, [string]$Name = $env:COMPUTERNAME, [string]$Distro = 'Hunter',
      [string]$Out = (Join-Path $env:USERPROFILE 'Hunter'))
$env:WSL_UTF8 = '1'
$Name = $Name -replace "[^A-Za-z0-9-]", "-"
$repository = 'https://github.com/jeffadickson/VeloSim.git'
$script = Join-Path $PSScriptRoot 'setup.sh'
if (-not (Test-Path $script)) { "setup.sh must be in the same folder as this file."; exit 1 }

function Test-Wsl { if (-not (Get-Command wsl.exe -ErrorAction SilentlyContinue)) { return $false }; $null = wsl.exe --status 2>&1; $LASTEXITCODE -eq 0 }
function Get-WslVersion { $t = (wsl.exe --version 2>$null | Select-Object -First 1) -replace '[^\d.]', ''; try { [version]$t } catch { [version]'0.0' } }
function Test-Distro { (Test-Wsl) -and ((wsl.exe -l -q 2>$null) -contains $Distro) }
function Get-Helper {   # Git's credential manager, as a path for WSL
    $git = Get-Command git.exe -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source
    $roots = @("$env:ProgramFiles\Git", "$env:LOCALAPPDATA\Programs\Git") + $(if ($git) { ($git -replace '\\(cmd|bin|mingw64\\bin|ucrt64\\bin)\\git\.exe$', '') })
    foreach ($r in $roots) { foreach ($d in 'mingw64', 'ucrt64', 'clangarm64') { $f = "$r\$d\bin\git-credential-manager.exe"; if (Test-Path $f) { return $f } } }
}
function ConvertTo-Wsl([string]$path) { '/mnt/' + $path.Substring(0, 1).ToLower() + ($path.Substring(2) -replace '\\', '/') }
function Invoke-Setup([string]$user, [string]$what, [string]$with = '') {   # runs setup.sh. Windows may have changed its line ends
    # -e, because without it the shell of the user would read $ and \ first
    $to = if ($user) { '-u', $user } else { @() }
    wsl.exe -d $Distro @to --cd '~' -e bash -c "tr -d '\r' < '$(ConvertTo-Wsl $script)' > /tmp/hunter-setup.sh && $with bash /tmp/hunter-setup.sh $what; r=`$?; rm -f /tmp/hunter-setup.sh; exit `$r"
}
function Stop-Here($text) { ''; $text; exit 1 }

# ---- What is there
$todo = @()
function Show($ok, $what, $why, $admin) {
    '  {0,-8} {1,-18} {2}{3}' -f $(if ($ok) { 'ok' } else { 'MISSING' }), $what, $why, $(if (-not $ok -and $admin) { ' (needs administrator rights)' })
    if (-not $ok) { $script:todo += $what }
}
'What Hunter needs on Windows:'
$drive = Get-PSDrive ($env:SystemDrive[0])
Show ($drive.Free -gt 30GB) '30 GB of disk' "on $env:SystemDrive, $([int]($drive.Free / 1GB)) GB are free"
if ($drive.Free -le 30GB -and -not $Check) { Stop-Here 'Make room first. I install nothing.' }
$wsl = Test-Wsl
Show $wsl 'WSL' 'runs Linux inside Windows. After it is installed, Windows must restart' $true
if ($wsl) { Show ((Get-WslVersion) -ge [version]'2.4.4') 'WSL 2.4.4' "or newer. Installed is $(Get-WslVersion)" $true }
Show ([bool](Get-Helper)) 'Git for Windows' 'keeps the GitHub sign-in in the Credential Manager of Windows' $true
$there = Test-Distro
Show $there "Ubuntu 24.04" "in WSL, only for Hunter, with the name $Distro"
if ($there) {
    wsl.exe -d $Distro -e env GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never WSLENV=GCM_INTERACTIVE timeout 60 git ls-remote -q $repository HEAD 2>$null | Out-Null
    Show ($LASTEXITCODE -eq 0) 'GitHub sign-in' 'to read VeloSim, and to send results'
    ''; 'Inside that Ubuntu:'; Invoke-Setup '' 'check'; if ($LASTEXITCODE) { $todo += 'programs in Ubuntu' } }
else { '  MISSING  In that Ubuntu:    compilers, CMake, Icarus, z3, .NET 11, Verilator 5.050, slang and VeloSim' ; $todo += 'programs in Ubuntu' }
if (-not $todo) { ''; "Nothing is missing. The results are in $Out."; if (-not $Check -and -not $NoStart) { Start-Process powershell.exe -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$Out\hunter.ps1`"" }; exit 0 }
if ($Check) { exit 1 }

# ---- One question
''
'If you say yes, I will:'
"  - install what is marked MISSING, about 3 GB of downloads from Microsoft, Ubuntu and GitHub. It takes about 45 minutes"
'  - ask Windows for administrator rights only where it says so above. Windows shows its own question each time'
'  - open the GitHub sign-in in your browser, if Windows does not have it yet. Git then can use that account for its repositories'
if ($ResultsInFile) { "  - keep the results on this PC, with one file to hand over: $Out\results-$Name.tar.gz" }
else { "  - let Hunter send its finds and counts, as `"$Name`", to the branch hunter-results of jeffadickson/VeloSim" }
if (-not $NoStart) { '  - start Hunter, and start it with Windows from then on' }
if ((Read-Host 'Go on? [y/N]') -notmatch '^[yY]') { 'Nothing was changed.'; exit 1 }

# ---- Install
if (-not (Test-Wsl)) {
    '== WSL'
    try { Start-Process wsl.exe -Verb RunAs -Wait -ArgumentList '--install --no-distribution' } catch { Stop-Here 'Windows did not give the rights. Nothing was changed.' }
    if (-not (Test-Wsl)) { Stop-Here 'Restart Windows now, then run setup again. It goes on from here. If this comes again after the restart, turn on virtualization in the BIOS.' }
}
if ((Get-WslVersion) -lt [version]'2.4.4') {
    '== A newer WSL'
    try { Start-Process wsl.exe -Verb RunAs -Wait -ArgumentList '--update' } catch { Stop-Here 'Windows did not give the rights.' }
    if ((Get-WslVersion) -lt [version]'2.4.4') { Stop-Here 'WSL could not be updated. Run "wsl --update" and then setup again.' }
}
if (-not (Get-Helper)) {
    '== Git for Windows'
    if (-not (Get-Command winget.exe -ErrorAction SilentlyContinue)) { Stop-Here 'Install Git from https://git-scm.com/download/win and run setup again.' }
    winget.exe install --id Git.Git --exact --source winget --accept-package-agreements --accept-source-agreements
    if (-not (Get-Helper)) { Stop-Here 'Git could not be installed. Run setup again to try once more.' }
}
if (-not (Test-Distro)) {
    '== Ubuntu 24.04'
    foreach ($wait in 15, 60, 180, 0) {   # the list of distributions comes from GitHub, which is sometimes busy
        wsl.exe --install Ubuntu-24.04 --name $Distro --no-launch
        if ((Test-Distro) -or -not $wait) { break }
        "Once more in $wait seconds."; Start-Sleep $wait
    }
    if (-not (Test-Distro)) { Stop-Here 'Ubuntu could not be installed. Run setup again to try once more.' }
}
if ((wsl.exe -d $Distro -e id -u) -eq '0') {   # a user of its own, without a password. Whoever uses this Windows account can be root in WSL anyway
    wsl.exe -d $Distro -u root -e bash -c 'id hunter > /dev/null 2>&1 || useradd -m -s /bin/bash hunter'
    wsl.exe --manage $Distro --set-default-user hunter
    if ($LASTEXITCODE) { Stop-Here 'The user for Hunter could not be made.' }
}
'== Packages of Ubuntu'
Invoke-Setup 'root' 'root'
if ($LASTEXITCODE) { Stop-Here 'Some packages could not be installed. Run setup again to go on.' }

'== GitHub sign-in. If a window or the browser opens, sign in there'
$helper = (ConvertTo-Wsl (Get-Helper)) -replace ' ', '\ '
wsl.exe -d $Distro -e git config --global credential.https://github.com.helper $helper
wsl.exe -d $Distro -e git ls-remote -q $repository HEAD | Out-Null
if ($LASTEXITCODE) { Stop-Here 'GitHub did not let this account read VeloSim. Run setup again and sign in with the account that may.' }

$null = New-Item -ItemType Directory -Force $Out
$sync = if ($ResultsInFile) { 'file' } else { 'yes' }
Invoke-Setup '' 'user' "MACHINE='$Name' OUT='$(ConvertTo-Wsl $Out)' SYNC=$sync"
if ($LASTEXITCODE) { Stop-Here 'It did not finish. Run setup again to go on from here.' }
''; 'Now:'; Invoke-Setup '' 'check'
if ($LASTEXITCODE) { Stop-Here 'Something is still missing. Run setup again.' }

# ---- Start
$from = "\\wsl.localhost\$Distro\home\$(wsl.exe -d $Distro -e id -un)\velosim-random\src\VeloSim\tools\Hunter\hunter.ps1"
Copy-Item $from (Join-Path $Out 'hunter.ps1') -Force
[IO.File]::WriteAllText((Join-Path $Out 'distro.txt'), $Distro)
if (-not $NoStart) {
    & (Join-Path $Out 'hunter.ps1') -Install
    Start-Process powershell.exe -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$Out\hunter.ps1`""
}
''; "Hunter is set up. Its results are in $Out. It first builds VeloSim, which takes about 15 minutes, and then tests designs."
exit 0
