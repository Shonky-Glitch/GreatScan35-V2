param(
    [string]$Cxx = 'g++',
    [string[]]$CxxArgs = @(),
    [string]$OutDir = (Join-Path $PSScriptRoot 'work/native-tests')
)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutDir = [IO.Path]::GetFullPath($OutDir)
Push-Location $PSScriptRoot
try {
    $cases = @(
        @{ Name='smoke'; Sources=@('tests/native_smoke.cpp','src/core/isotp.cpp','src/core/decoders.cpp','src/core/dtc.cpp','src/core/dtc_decoder.cpp','src/core/dtc_database.cpp','src/core/trip_computer.cpp') },
        @{ Name='boost-response'; Sources=@('tests/boost_response_test.cpp','src/core/decoders.cpp') },
        @{ Name='read-only-dtc'; Sources=@('tests/read_only_dtc_test.cpp','src/core/obd_dtc.cpp','src/core/obd_vin.cpp','src/core/isotp.cpp') },
        @{ Name='vin'; Sources=@('tests/obd_vin_test.cpp','src/core/obd_vin.cpp','src/core/isotp.cpp') },
        @{ Name='vehicle-mode'; Sources=@('tests/vehicle_mode_test.cpp','src/core/obd_dtc.cpp','src/core/obd_vin.cpp','src/core/isotp.cpp') },
        @{ Name='century'; Sources=@('tests/century_protocol_test.cpp','src/core/century_protocol.cpp') },
        @{ Name='fuel-calibration'; Sources=@('tests/fuel_calibration_test.cpp') },
        @{ Name='telemetry'; Sources=@('tests/telemetry_protocol_test.cpp','src/core/obd_vin.cpp','src/core/isotp.cpp') },
        @{ Name='dtc-database'; Sources=@('tests/dtc_database_test.cpp','src/core/dtc_database.cpp','src/core/dtc_decoder.cpp','src/core/dtc.cpp') }
    )
    foreach ($case in $cases) {
        $binary = Join-Path $OutDir ($case.Name + '.exe')
        & $Cxx @CxxArgs -std=c++17 -Wall -Wextra -Werror '-Isrc/core' @($case.Sources) -o $binary
        if ($LASTEXITCODE -ne 0) { throw "Compile failed: $($case.Name)" }
        & $binary
        if ($LASTEXITCODE -ne 0) { throw "Test failed: $($case.Name)" }
        Write-Output "PASS: $($case.Name)"
    }
} finally { Pop-Location }
