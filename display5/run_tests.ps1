param([string[]]$Tests = @('features','ui','dtc','obd','widgets','buffered','reference','render'))
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$zig = Join-Path $project '.pio/test-tools/ziglang/zig.exe'
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $project '.pio/zig-cache'
$out = Join-Path $project '.pio/display-tests'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$ui = @('display5/src/ui/UiScreens.cpp','display5/src/ui/UiFeatures.cpp','display5/src/ui/DashboardFeatures.cpp','display5/src/ui/NavigationBar.cpp','display5/src/ui/UiTheme.cpp')
$render = @('display5/src/core/DisplayManager.cpp','display5/src/ui/UiWidgets.cpp')
$cases = @{
    features = @{ Sources=@('display5/tests/dashboard_features_test.cpp','display5/src/ui/DashboardFeatures.cpp') }
    ui = @{ Sources=@('display5/tests/ui_port_test.cpp')+$ui+@('src/core/obd_vin.cpp','src/core/isotp.cpp') }
    dtc = @{ Sources=@('display5/tests/dtc_port_test.cpp','display5/src/dtc_ui.cpp','display5/src/dtc_shared.cpp','display5/src/ui/UiTheme.cpp') }
    obd = @{ Sources=@('display5/tests/obd_port_test.cpp','display5/src/obd_ui.cpp','display5/src/dtc_shared.cpp','display5/src/ui/UiTheme.cpp') }
    widgets = @{ Sources=@('display5/tests/widgets_test.cpp','display5/src/ui/UiWidgets.cpp','display5/src/ui/UiTheme.cpp') }
    buffered = @{ Render=$true; Sources=@('display5/tests/buffered_update_test.cpp')+$render+@('display5/src/ui/NavigationBar.cpp','display5/src/ui/UiTheme.cpp') }
    reference = @{ Render=$true; Sources=@('display5/tests/reference_render_test.cpp')+$render+$ui }
    render = @{ Render=$true; Sources=@('display5/tests/features_render_test.cpp')+$render+$ui }
}
Push-Location $project
try {
    foreach ($name in $Tests) {
        if (-not $cases.ContainsKey($name)) { throw "Unknown test: $name" }
        $case = $cases[$name]
        $includes = @('-Idisplay5/tests/stubs','-Idisplay5/include')
        if ($case.Render) { $includes = @('-Idisplay5/tests/render_stubs','-Idisplay5/include','-Idisplay5/tests/stubs') }
        $binary = Join-Path $out ($name + '.exe')
        $optimization = @()
        if ($name -eq 'render' -or $name -eq 'reference') { $optimization = @('-O2') }
        & $zig c++ -target x86_64-windows-gnu -std=c++17 @optimization @includes @($case.Sources) -o $binary
        if ($LASTEXITCODE -ne 0) { throw "Compile failed: $name" }
        if ($name -eq 'render') {
            $preview = Join-Path $project '.pio/features-preview'
            New-Item -ItemType Directory -Force -Path $preview | Out-Null
            & $binary $preview
        } else { & $binary }
        if ($LASTEXITCODE -ne 0) { throw "Test failed: $name" }
    }
} finally { Pop-Location }
