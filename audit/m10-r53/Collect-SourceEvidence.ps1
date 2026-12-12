[CmdletBinding()]
param([Parameter(Mandatory)][string]$ReviewedRawRoot, [Parameter(Mandatory)][string]$SupplementalRawRoot, [Parameter(Mandatory)][string]$OutputFile)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
foreach ($path in @($repo, $ReviewedRawRoot, $SupplementalRawRoot, (Split-Path -Parent $OutputFile))) {
    if (-not (Test-Path -LiteralPath $path -PathType Container)) { throw "Directory missing: $path" }
}
$lines = [Collections.Generic.List[string]]::new()
function Add-Excerpt([string]$Path, [string]$Label, [int]$Start, [int]$End) {
    $content = Get-Content -LiteralPath $Path
    $lines.Add("--- $Label sha256=$((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()) ---")
    for ($i = $Start; $i -le [Math]::Min($End, $content.Length); $i++) { $lines.Add("${Label}:${i}: $($content[$i-1])") }
}
$specs = @(
    @('native/compiler/velosim_lv.hpp', 268, 278),
    @('native/compiler/cpp_codegen.cpp', 1235, 1243),
    @('native/compiler/cpp_codegen.cpp', 1724, 1754),
    @('native/compiler/cpp_codegen.cpp', 2957, 2967),
    @('native/compiler/cpp_codegen.cpp', 4542, 4565),
    @('native/compiler/cpp_codegen.cpp', 4616, 4635),
    @('native/compiler/cpp_codegen.cpp', 5718, 5727),
    @('native/compiler/cpp_codegen.cpp', 5986, 5990),
    @('native/compiler/cpp_codegen_4state.inc', 264, 270),
    @('native/compiler/cpp_codegen_4state.inc', 612, 626),
    @('native/compiler/velosim_verilated.hpp', 185, 201),
    @('CMakeLists.txt', 121, 127)
)
foreach ($s in $specs) { Add-Excerpt (Join-Path $repo $s[0]) $s[0] $s[1] $s[2] }
foreach ($id in @('rand_one','rand_impossible','rand_callbacks','rand_disabled','class_error','assert_class','finish','nba','delay_zero','force_dynamic','struct_array','xz_four')) {
    $path = Join-Path $ReviewedRawRoot ($id + '/gen/Vtop.h')
    $content = Get-Content -LiteralPath $path
    $lines.Add("--- generated $id/Vtop.h sha256=$((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()) ---")
    for ($i=0; $i -lt $content.Length; $i++) {
        if ($content[$i] -match 'm_randomize|m_rand_mode|randstate|sv_print|_sva_|std::exit|_aborted|_finished|R0.s0_x|N0.s0_x|fz\d|fv\d|void final|s0_a =|s1_b =') {
            $lines.Add("${id}/Vtop.h:$($i+1): $($content[$i])")
        }
    }
}
foreach ($id in @('xz_ports','xselect_ports','unknown_task','conditional_z')) {
    $path = Join-Path $SupplementalRawRoot ($id + '/gen/Vtop.h')
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { continue }
    $content = Get-Content -LiteralPath $path
    $lines.Add("--- generated $id/Vtop.h sha256=$((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()) ---")
    for ($i=0; $i -lt $content.Length; $i++) {
        if ($content[$i] -match 'audit_unk|audit_select =|not_a_real|sv_print|_finished|lv_cond|audit_code =') { $lines.Add("${id}/Vtop.h:$($i+1): $($content[$i])") }
    }
}
[IO.File]::WriteAllLines($OutputFile, $lines)
