param(
    [string]$RepoRoot = (Join-Path $PSScriptRoot "..\.."),
    [string]$OutputPath = (Join-Path $PSScriptRoot "windows_mingw_numeric_probe_latest.json")
)

$ErrorActionPreference = "Stop"

function Invoke-Step {
    param(
        [string]$Name,
        [scriptblock]$Action
    )

    $output = @()
    $exitCode = 0
    try {
        $raw = & $Action 2>&1
        if ($raw) {
            $output = @($raw | ForEach-Object {
                if ($_ -is [System.Management.Automation.ErrorRecord]) {
                    $_.Exception.Message
                } else {
                    $_.ToString()
                }
            })
        }
        if ($LASTEXITCODE) {
            $exitCode = $LASTEXITCODE
        }
    } catch {
        $exitCode = 1
        $output = @($_.Exception.Message)
    }

    [pscustomobject]@{
        name = $Name
        exitCode = $exitCode
        ok = ($exitCode -eq 0)
        output = $output
    }
}

$resolvedRepoRoot = (Resolve-Path $RepoRoot).Path
$gcc = "G:\mingw64\bin\gcc.exe"
$gxx = "G:\mingw64\bin\g++.exe"
$tempRoot = Join-Path $env:TEMP "hala_numeric_probe"
New-Item -ItemType Directory -Path $tempRoot -Force | Out-Null

$steps = @(
    (Invoke-Step -Name "compile_cpu_isa" -Action {
        & $gcc -std=c11 -I $resolvedRepoRoot -I (Join-Path $resolvedRepoRoot "csrc/include") -I (Join-Path $resolvedRepoRoot "csrc") `
            -c (Join-Path $resolvedRepoRoot "csrc/accel/cpu_isa.c") `
            -o (Join-Path $tempRoot "cpu_isa_probe.o")
    }),
    (Invoke-Step -Name "compile_dispatch" -Action {
        & $gxx -std=c++17 -I $resolvedRepoRoot -I (Join-Path $resolvedRepoRoot "csrc/include") -I (Join-Path $resolvedRepoRoot "csrc") -I (Join-Path $resolvedRepoRoot "csrc/numeric") `
            -c (Join-Path $resolvedRepoRoot "csrc/numeric/simd/dispatch.cpp") `
            -o (Join-Path $tempRoot "dispatch_probe.o")
    }),
    (Invoke-Step -Name "compile_reduction" -Action {
        & $gxx -std=c++17 -I $resolvedRepoRoot -I (Join-Path $resolvedRepoRoot "csrc/include") -I (Join-Path $resolvedRepoRoot "csrc") -I (Join-Path $resolvedRepoRoot "csrc/numeric") `
            -c (Join-Path $resolvedRepoRoot "csrc/numeric/reduction.cpp") `
            -o (Join-Path $tempRoot "reduction_probe.o")
    }),
    (Invoke-Step -Name "compile_blas1" -Action {
        & $gxx -std=c++17 -I $resolvedRepoRoot -I (Join-Path $resolvedRepoRoot "csrc/include") -I (Join-Path $resolvedRepoRoot "csrc") -I (Join-Path $resolvedRepoRoot "csrc/numeric") `
            -c (Join-Path $resolvedRepoRoot "csrc/numeric/blas1.cpp") `
            -o (Join-Path $tempRoot "blas1_probe.o")
    }),
    (Invoke-Step -Name "compile_hala_init" -Action {
        & $gcc -std=c11 -I $resolvedRepoRoot -I (Join-Path $resolvedRepoRoot "csrc/include") -I (Join-Path $resolvedRepoRoot "csrc") `
            -c (Join-Path $resolvedRepoRoot "csrc/core/hala_init.c") `
            -o (Join-Path $tempRoot "hala_init_probe.o")
    }),
    (Invoke-Step -Name "compile_core_hala_simd" -Action {
        & $gcc -std=c11 -I $resolvedRepoRoot -I (Join-Path $resolvedRepoRoot "csrc/include") -I (Join-Path $resolvedRepoRoot "csrc") `
            -c (Join-Path $resolvedRepoRoot "csrc/core/hala_simd.c") `
            -o (Join-Path $tempRoot "hala_simd_scope_probe.o")
    }),
    (Invoke-Step -Name "compile_core_hala_memory" -Action {
        & $gcc -std=c11 -I $resolvedRepoRoot -I (Join-Path $resolvedRepoRoot "csrc/include") -I (Join-Path $resolvedRepoRoot "csrc") `
            -c (Join-Path $resolvedRepoRoot "csrc/core/hala_memory.c") `
            -o (Join-Path $tempRoot "hala_memory_scope_probe.o")
    }),
    (Invoke-Step -Name "link_hala_c_numeric_probe" -Action {
        & $gxx -shared -o (Join-Path $tempRoot "hala_c_numeric_probe.dll") `
            (Join-Path $tempRoot "hala_init_probe.o") `
            (Join-Path $tempRoot "cpu_isa_probe.o") `
            (Join-Path $tempRoot "dispatch_probe.o") `
            (Join-Path $tempRoot "reduction_probe.o") `
            (Join-Path $tempRoot "blas1_probe.o")
    }),
    (Invoke-Step -Name "link_hala_c_numeric_plus_core_probe" -Action {
        & $gxx -shared -o (Join-Path $tempRoot "hala_c_numeric_plus_core_probe.dll") `
            (Join-Path $tempRoot "hala_init_probe.o") `
            (Join-Path $tempRoot "cpu_isa_probe.o") `
            (Join-Path $tempRoot "dispatch_probe.o") `
            (Join-Path $tempRoot "reduction_probe.o") `
            (Join-Path $tempRoot "blas1_probe.o") `
            (Join-Path $tempRoot "hala_simd_scope_probe.o") `
            (Join-Path $tempRoot "hala_memory_scope_probe.o")
    })
)

$compileSteps = @($steps | Where-Object { $_.name -like "compile_*" })
$numericLinkStep = @($steps | Where-Object { $_.name -eq "link_hala_c_numeric_probe" })[0]
$numericPlusCoreLinkStep = @($steps | Where-Object { $_.name -eq "link_hala_c_numeric_plus_core_probe" })[0]
$numericCompileCleared = ($compileSteps | Where-Object { -not $_.ok }).Count -eq 0
$firstNewBlocker = $null
if ($numericCompileCleared -and -not $numericLinkStep.ok) {
    $firstNewBlocker = ($numericLinkStep.output -join "`n").Trim()
}

$cmakeAvailable = $null -ne (Get-Command cmake -ErrorAction SilentlyContinue)

$result = [pscustomobject]@{
    packet = "P1-NUMERIC-001"
    lane = "03"
    memberId = "01KKY5MQ8W67SQ6B2N3RFA0DC2"
    scope = @(
        "csrc/accel/**",
        "csrc/numeric/**",
        "tests/numeric/**"
    )
    repoRoot = $resolvedRepoRoot
    toolchain = [pscustomobject]@{
        gcc = $gcc
        gxx = $gxx
        cmakeAvailable = $cmakeAvailable
    }
    compileProbe = [pscustomobject]@{
        numericCompileCleared = $numericCompileCleared
        advancedPastNumericCompileBlocker = ($numericCompileCleared -and -not $numericLinkStep.ok)
        firstNewBlocker = $firstNewBlocker
        outputDll = (Join-Path $tempRoot "hala_c_numeric_probe.dll")
    }
    ownershipProbe = [pscustomobject]@{
        coreOwnedDefinitions = @(
            "csrc/core/hala_simd.c",
            "csrc/core/hala_memory.c"
        )
        linkSucceededAfterAddingCoreOwnedObjects = $numericPlusCoreLinkStep.ok
        outputDll = (Join-Path $tempRoot "hala_c_numeric_plus_core_probe.dll")
        remainingBlocker = if ($numericPlusCoreLinkStep.ok) { $null } else { ($numericPlusCoreLinkStep.output -join "`n").Trim() }
    }
    steps = $steps
}

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText(
    $OutputPath,
    ($result | ConvertTo-Json -Depth 6),
    $utf8NoBom
)

$result | ConvertTo-Json -Depth 6
