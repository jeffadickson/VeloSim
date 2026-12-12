[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Frontend,
    [string]$Distribution = 'Ubuntu-24.04',
    [string]$ArtifactRoot = $(if ($env:CODEX_ARTIFACT_ROOT) { $env:CODEX_ARTIFACT_ROOT } else { 'E:\Artifacts' }),
    [string]$ExistingPrivateBuild = '',
    [switch]$SupplementalOnly
)
$ErrorActionPreference = 'Stop'
$audit = $PSScriptRoot
if (-not (Test-Path -LiteralPath $audit -PathType Container)) { throw 'Audit directory missing' }
if (-not (Test-Path -LiteralPath $Frontend -PathType Container)) { throw 'Pinned frontend checkout missing' }
if (-not (Test-Path -LiteralPath $ArtifactRoot -PathType Container)) { throw 'Artifact root must exist' }
$frontendFull = (Resolve-Path -LiteralPath $Frontend).Path
$pin = (git -C $frontendFull rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or $pin -ne '759c1e279951d9c545538b4042e810a1f6cb0c47') { throw 'Frontend revision mismatch' }
if (git -C $frontendFull status --porcelain) { throw 'Frontend must be clean' }
$run = Join-Path $ArtifactRoot ('VeloSim-M10-r53-' + [guid]::NewGuid().ToString('N'))
if (Test-Path -LiteralPath $run) { throw 'Output collision' }
New-Item -ItemType Directory -Path $run | Out-Null
function Convert-LinuxPath([string]$Path) {
    # WSL's launch boundary reparses backslashes; forward slashes preserve paths.
    $converted = wsl -d $Distribution -- wslpath -a ($Path.Replace('\', '/'))
    if ($LASTEXITCODE -ne 0) { throw 'wslpath failed' }
    return $converted.Trim()
}
$auditLinux = Convert-LinuxPath $audit
$frontendLinux = Convert-LinuxPath $frontendFull
$runLinux = Convert-LinuxPath $run
dotnet test (Join-Path $audit 'tests/Qualification.Tests.csproj') --artifacts-path (Join-Path $run 'dotnet') --results-directory (Join-Path $run 'tests') --collect 'XPlat Code Coverage' --logger trx
if ($LASTEXITCODE -ne 0) { throw 'Checker verification failed' }
if ($ExistingPrivateBuild) {
    wsl -d $Distribution -- test -d $ExistingPrivateBuild
    if ($LASTEXITCODE -ne 0) { throw 'Private Linux build path missing' }
    $buildSource = $ExistingPrivateBuild
} else {
    $linuxRoot = wsl -d $Distribution -- mktemp -d /tmp/velosim-m10-r53-reproduce-XXXXXXXX
    if ($LASTEXITCODE -ne 0) { throw 'Cannot create private Linux root' }
    $buildSource = $linuxRoot.Trim() + '/release'
    wsl -d $Distribution -- bash ($auditLinux + '/build-linux.sh') $frontendLinux $buildSource
    $originalBuildExit = $LASTEXITCODE
    if ($originalBuildExit -ne 0) {
        Write-Host "Original build exit $originalBuildExit; inspect build.log. Applying documented header-only compiler flag."
        wsl -d $Distribution -- bash ($auditLinux + '/build-adapted-linux.sh') $buildSource
        Write-Host "Adapted build/full CTest exit $LASTEXITCODE; known missing frontend test remains a non-pass."
    }
}
$tool = $runLinux + '/dotnet/bin/Qualification/debug/Qualification.dll'
$manifests = if ($SupplementalOnly) { @('supplemental') } else { @('manifest', 'supplemental') }
foreach ($name in $manifests) {
    $output = $runLinux + '/' + $name
    wsl -d $Distribution -- dotnet $tool run ($auditLinux + '/probes/' + $name + '.json') ($buildSource + '/build/bin/velosim_cc') /usr/bin/clang++-19 $output
    if ($LASTEXITCODE -ne 0) { throw 'Runner/evidence infrastructure failed; preserve partial attempt root' }
    wsl -d $Distribution -- dotnet $tool check ($output + '/selected.json') ($output + '/results.jsonl') $output
    if ($LASTEXITCODE -ne 0) { throw 'Evidence validation failed' }
}
Write-Host "Audit observations retained at $run"
Write-Host 'A completed runner does not mean the simulator satisfied all contracts; inspect summary.csv.'
