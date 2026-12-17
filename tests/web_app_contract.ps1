$ErrorActionPreference = 'Stop'

function Assert-True([bool]$Condition, [string]$Message)
{
    if (-not $Condition)
    {
        throw $Message
    }
}

$projectRoot = Split-Path -Parent $PSScriptRoot
$dashboardPath = Join-Path $projectRoot 'src/network/web_dashboard.cpp'
$assetsPath = Join-Path $projectRoot 'src/network/web_app_assets.h'
$manifestPath = Join-Path $projectRoot 'manifest.json'
$configPath = Join-Path $projectRoot 'include/project_config.h'

$dashboard = Get-Content -Raw -LiteralPath $dashboardPath
$assets = Get-Content -Raw -LiteralPath $assetsPath
$manifestText = Get-Content -Raw -LiteralPath $manifestPath
$manifest = $manifestText | ConvertFrom-Json

Assert-True ($manifest.display -eq 'standalone') 'Manifest display mode is not standalone.'
Assert-True ($manifest.start_url -eq '/' -and $manifest.scope -eq '/' -and $manifest.id -eq '/') 'Manifest URL scope contract failed.'
Assert-True ($manifest.icons.Count -eq 2) 'Manifest icon count failed.'
Assert-True (($manifest.icons.sizes -contains '192x192') -and ($manifest.icons.sizes -contains '512x512')) 'Manifest install icon sizes failed.'

$embeddedManifest = [regex]::Match(
    $assets,
    'R"MANIFEST\(\r?\n(?<json>.*?)\r?\n\)MANIFEST"',
    [Text.RegularExpressions.RegexOptions]::Singleline)
Assert-True $embeddedManifest.Success 'Embedded manifest was not found.'
Assert-True ($embeddedManifest.Groups['json'].Value.Trim() -eq $manifestText.Trim()) 'Embedded and repository manifests differ.'

$requiredMarkup = @(
    'apple-mobile-web-app-capable',
    'apple-mobile-web-app-status-bar-style',
    'apple-mobile-web-app-title',
    'apple-touch-icon',
    'theme-color',
    'viewport-fit=cover',
    'Waiting for GreatScan 3.5',
    'overflow-x:hidden',
    'min-height:44px',
    'nav button{display:inline-flex'
)
foreach ($needle in $requiredMarkup)
{
    Assert-True $dashboard.Contains($needle) "Missing web contract: $needle"
}

foreach ($safeArea in @('safe-area-inset-top', 'safe-area-inset-right', 'safe-area-inset-bottom', 'safe-area-inset-left'))
{
    Assert-True $dashboard.Contains("env($safeArea)") "Missing $safeArea"
}

foreach ($page in @('drive', 'trip', 'engine', 'dpf', 'trans', 'vehicle', 'dtc', 'reference'))
{
    Assert-True $dashboard.Contains(('id="' + $page + '" class="page')) "Page missing: $page"
}

Assert-True (
    $dashboard.Contains("fetch('/api/status',{cache:'no-store'})") -and
    $dashboard.Contains("fetch('/api/dtc/status',{cache:'no-store'})")) 'Live GET requests are not explicitly no-store.'
$apiRoutes = [regex]::Matches($dashboard, 'server_\.on\("/api/[^\"]+", HTTP_\w+, \[this\]\(\) \{(?<body>.*?)\n    \}\);', [Text.RegularExpressions.RegexOptions]::Singleline)
Assert-True ($apiRoutes.Count -eq 9) 'Expected nine API routes.'
foreach ($route in $apiRoutes) {
    Assert-True ($route.Groups['body'].Value.Contains('server_.sendHeader("Cache-Control", "no-store')) 'Every live API response must be no-store.'
}
Assert-True (-not $dashboard.Contains('serviceWorker')) 'A service worker was unexpectedly introduced.'

function Get-IconDimensions([string]$Name)
{
    $match = [regex]::Match(
        $assets,
        "const uint8_t $Name\[\] PROGMEM = \{(?<bytes>.*?)\};",
        [Text.RegularExpressions.RegexOptions]::Singleline)
    Assert-True $match.Success "Missing icon array: $Name"

    $bytes = @(
        [regex]::Matches($match.Groups['bytes'].Value, '0x([0-9a-f]{2})') |
            ForEach-Object { [Convert]::ToByte($_.Groups[1].Value, 16) }
    )
    Assert-True ($bytes.Count -gt 24 -and $bytes[0] -eq 0x89 -and $bytes[1] -eq 0x50) "Invalid PNG data: $Name"

    $width = (([int]$bytes[16] -shl 24) -bor ([int]$bytes[17] -shl 16) -bor ([int]$bytes[18] -shl 8) -bor [int]$bytes[19])
    $height = (([int]$bytes[20] -shl 24) -bor ([int]$bytes[21] -shl 16) -bor ([int]$bytes[22] -shl 8) -bor [int]$bytes[23])
    return "$width`x$height"
}

Assert-True ((Get-IconDimensions 'APPLE_TOUCH_ICON') -eq '180x180') 'Apple touch icon dimensions failed.'
Assert-True ((Get-IconDimensions 'WEB_APP_ICON_192') -eq '192x192') '192px icon dimensions failed.'
Assert-True ((Get-IconDimensions 'WEB_APP_ICON_512') -eq '512x512') '512px icon dimensions failed.'

$config = Get-Content -Raw -LiteralPath $configPath
Assert-True (
    $config.Contains('kApIpA = 192') -and
    $config.Contains('kApIpB = 168') -and
    $config.Contains('kApIpC = 8') -and
    $config.Contains('kApIpD = 1')) 'GreatScan URL changed.'

Write-Output 'GreatScan web app contract checks passed.'
