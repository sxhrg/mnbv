param(
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\\..")).Path,
    [string]$Compiler = "gcc",
    [string]$OutputPath = "",
    [string]$MirrorPath = ""
)

$ErrorActionPreference = "Stop"

$defaultOutputPath = Join-Path $RepoRoot "src\\hala\\symbolic\\libhala_symbolic.dll"
$defaultMirrorPath = Join-Path $RepoRoot "csrc\\symbolic\\libhala_symbolic.dll"

if (-not $OutputPath) {
    $OutputPath = $defaultOutputPath
}

if (
    -not $MirrorPath -and
    [System.IO.Path]::GetFullPath($OutputPath).Equals(
        [System.IO.Path]::GetFullPath($defaultOutputPath),
        [System.StringComparison]::OrdinalIgnoreCase
    )
) {
    $MirrorPath = $defaultMirrorPath
}

$includeDir = Join-Path $RepoRoot "csrc\\include"
$symbolicDir = Join-Path $RepoRoot "csrc\\symbolic"
$sources = @(
    (Join-Path $RepoRoot "csrc\\core\\hala_memory.c"),
    (Join-Path $RepoRoot "csrc\\core\\hala_runtime.c"),
    (Join-Path $RepoRoot "csrc\\core\\hala_abi.c"),
    (Join-Path $RepoRoot "csrc\\core\\hala_array.c"),
    (Join-Path $RepoRoot "csrc\\core\\hala_container.c"),
    (Join-Path $RepoRoot "csrc\\core\\hala_dtype.c"),
    (Join-Path $RepoRoot "csrc\\core\\hala_mempool.c"),
    (Join-Path $RepoRoot "csrc\\core\\hala_scalar.c"),
    (Join-Path $RepoRoot "csrc\\symbolic\\hala_symbolic_expr.c"),
    (Join-Path $RepoRoot "csrc\\symbolic\\hala_symbolic_foundation.c")
)

$outputDir = Split-Path -Parent $OutputPath
if (-not (Test-Path $outputDir)) {
    New-Item -ItemType Directory -Path $outputDir | Out-Null
}

$arguments = @(
    "-std=c11",
    "-O2",
    "-shared",
    "-static",
    "-I", $includeDir,
    "-I", $symbolicDir
)
$arguments += $sources
$arguments += @(
    "-o", $OutputPath,
    "-lm"
)

& $Compiler @arguments
if ($LASTEXITCODE -ne 0) {
    throw "Failed to build symbolic native DLL: $OutputPath"
}

if (
    $MirrorPath -and
    -not [System.IO.Path]::GetFullPath($MirrorPath).Equals(
        [System.IO.Path]::GetFullPath($OutputPath),
        [System.StringComparison]::OrdinalIgnoreCase
    )
) {
    $mirrorDir = Split-Path -Parent $MirrorPath
    if (-not (Test-Path $mirrorDir)) {
        New-Item -ItemType Directory -Path $mirrorDir | Out-Null
    }
    Copy-Item -LiteralPath $OutputPath -Destination $MirrorPath -Force
}

Write-Output $OutputPath
if ($MirrorPath) {
    Write-Output $MirrorPath
}
