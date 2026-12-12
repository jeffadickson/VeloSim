[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Primary,
    [Parameter(Mandatory)][string]$Supplemental,
    [Parameter(Mandatory)][string]$Legacy,
    [Parameter(Mandatory)][string]$Destination,
    [string]$FirstSupplemental,
    [string]$Sanitized
)
$ErrorActionPreference = 'Stop'
foreach ($path in @($Primary, $Supplemental, $Legacy)) {
    if (-not (Test-Path -LiteralPath $path -PathType Container)) { throw "Raw root missing: $path" }
}
if (-not (Test-Path -LiteralPath (Split-Path -Parent $Destination) -PathType Container)) { throw 'Destination parent missing' }
if (Test-Path -LiteralPath $Destination) { throw 'Export destination must be new' }
New-Item -ItemType Directory -Path $Destination | Out-Null
$batches = [ordered]@{ reviewed = $Primary; supplemental = $Supplemental; first = $Legacy }
if ($FirstSupplemental) { $batches['first-supplemental'] = $FirstSupplemental }
if ($Sanitized) { $batches['sanitized-model'] = $Sanitized }
$inventory = @()
$all = @()
foreach ($batch in $batches.Keys) {
    $raw = $batches[$batch]
    $recordsPath = Join-Path $raw 'results.jsonl'
    $text = Get-Content -LiteralPath $recordsPath -Raw
    $inventory += [ordered]@{ batch = $batch; rawResultsSha256 = (Get-FileHash -LiteralPath $recordsPath -Algorithm SHA256).Hash.ToLowerInvariant(); format = $(if ($batch -eq 'first') { 'legacy-first-observation' } else { 'reviewed-inventory' }) }
    # Redact only path prefixes. The original raw file hash identifies untouched
    # evidence; these portable compact copies are not claimed to be byte-identical.
    $text = $text.Replace('/tmp/velosim-m10-r53-audit-20261211/release', '<PRIVATE_SOURCE>')
    $text = $text.Replace('/mnt/e/Artifacts/', '<ARTIFACTS>/')
    $text = [regex]::Replace($text, '/mnt/c/Users/[^/]+/', '<USERHOME>/')
    $text = [regex]::Replace($text, 'C:\\\\Users\\\\[^\\]+\\\\', '<USERHOME>/')
    $rows = $text -split "`n" | Where-Object { $_.Trim() } | ForEach-Object { $_ | ConvertFrom-Json }
    foreach ($row in $rows) {
        $row | Add-Member -NotePropertyName EvidenceBatch -NotePropertyValue $batch
        $all += $row
        # Preserve nonempty raw stdout/stderr and independent reference logs.
        $inputDir = Join-Path $raw $row.Id
        $targetDir = Join-Path $Destination ('logs/' + $batch + '/' + $row.Id)
        if (-not (Test-Path -LiteralPath $targetDir -PathType Container)) { New-Item -ItemType Directory -Path $targetDir -Force | Out-Null }
        foreach ($file in Get-ChildItem -LiteralPath $inputDir -File) {
            if (($file.Extension -notin @('.stdout', '.stderr') -and $file.Name -ne 'reference.json') -or $file.Length -eq 0) { continue }
            $content = Get-Content -LiteralPath $file.FullName -Raw
            $content = $content.Replace('/tmp/velosim-m10-r53-audit-20261211/release', '<PRIVATE_SOURCE>')
            $content = [regex]::Replace($content, '/mnt/c/Users/[^/]+/', '<USERHOME>/')
            [IO.File]::WriteAllText((Join-Path $targetDir $file.Name), $content)
        }
    }
    foreach ($name in @('summary.csv', 'cross-tab.csv', 'selected.json', 'inventory.json')) {
        $path = Join-Path $raw $name
        if (Test-Path -LiteralPath $path -PathType Leaf) { Copy-Item -LiteralPath $path -Destination (Join-Path $Destination ($batch + '-' + $name)) }
    }
}
[IO.File]::WriteAllLines((Join-Path $Destination 'results.jsonl'), @($all | ForEach-Object { $_ | ConvertTo-Json -Depth 15 -Compress }))
[IO.File]::WriteAllText((Join-Path $Destination 'raw-inventory.json'), ($inventory | ConvertTo-Json -Depth 5))
$all | Select-Object EvidenceBatch,Id,Variant,OriginalStatus,Verdict,@{n='Issues';e={$_.Issues -join ';'}} | Export-Csv -LiteralPath (Join-Path $Destination 'attempts.csv') -NoTypeInformation
Write-Host 'Exported compact, path-redacted observations. Empty logs are identified by the SHA256 of zero bytes.'
