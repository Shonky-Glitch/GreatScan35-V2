param([string[]]$Tasks = @('assembleDebug', 'testDebugUnitTest', 'lintDebug'))
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $localJava = Get-ChildItem -LiteralPath '.tools/java' -Directory -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($localJava) { $env:JAVA_HOME = $localJava.FullName }
    $env:GRADLE_USER_HOME = Join-Path $PSScriptRoot '.gradle'
    $env:ANDROID_USER_HOME = Join-Path $PSScriptRoot '.android'
    $env:ANDROID_SDK_HOME = $PSScriptRoot
    if (Test-Path -LiteralPath '.tools/sdk/platforms') {
        $sdkPath = (Join-Path $PSScriptRoot '.tools/sdk').Replace('\', '/')
        Set-Content -LiteralPath 'local.properties' -Value "sdk.dir=$sdkPath" -Encoding ascii
    }
    & ./gradlew.bat @Tasks --console=plain
    if ($LASTEXITCODE -ne 0) { throw "Gradle failed with exit code $LASTEXITCODE" }
} finally { Pop-Location }
