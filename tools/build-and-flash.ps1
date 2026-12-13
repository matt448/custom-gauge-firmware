$ErrorActionPreference = 'Stop'

function Read-Selection {
    param(
        [string]$Prompt,
        [hashtable]$Choices
    )

    while ($true) {
        $answer = (Read-Host $Prompt).Trim()
        if ($Choices.ContainsKey($answer)) {
            return $Choices[$answer]
        }
        Write-Host 'Invalid selection. Please choose one of the listed numbers.'
    }
}

if (-not (Get-Command idf.py -ErrorAction SilentlyContinue)) {
    throw 'idf.py was not found. Open an ESP-IDF 6.0.2 PowerShell first.'
}

Write-Host 'Display: 1) 4-inch square  2) 2.1-inch round'
$board = Read-Selection 'Display number' @{ '1' = 'square-40'; '2' = 'round-21' }
Write-Host 'Gauge: 1) Oil pressure  2) Engine RPM  3) Voltage  4) Water temperature'
$gauge = Read-Selection 'Gauge number' @{ '1' = 'oil-pressure'; '2' = 'rpm'; '3' = 'voltage'; '4' = 'water-temp' }

$ports = @([System.IO.Ports.SerialPort]::GetPortNames() | Sort-Object)
if ($ports.Count -eq 0) {
    throw 'No serial ports detected. Connect the gauge and try again.'
}
Write-Host "Available ports: $($ports -join ', ')"
do {
    $port = (Read-Host 'COM port').Trim().ToUpperInvariant()
    if ($port -notin $ports) {
        Write-Host 'Choose one of the listed COM ports.'
    }
} while ($port -notin $ports)

$projectRoot = Split-Path -Parent $PSScriptRoot
$idfArgs = @('--preset', $board, "-DGAUGE_TYPE=$gauge", '-p', $port)
$previousIdfTarget = $env:IDF_TARGET
$buildDir = Join-Path (Join-Path $projectRoot 'build') $board
$sdkconfigName = if ($board -eq 'round-21') { 'sdkconfig.v3' } else { 'sdkconfig' }
$targetFiles = @(
    @{ Path = (Join-Path $buildDir $sdkconfigName); Pattern = '^CONFIG_IDF_TARGET="([^"]+)"$' }
    @{ Path = (Join-Path $buildDir 'CMakeCache.txt'); Pattern = '^IDF_TARGET:[^=]+=(.+)$' }
)

Push-Location $projectRoot
try {
    $env:IDF_TARGET = 'esp32p4'
    foreach ($targetFile in $targetFiles) {
        if (Test-Path -LiteralPath $targetFile.Path -PathType Leaf) {
            $match = Select-String -LiteralPath $targetFile.Path -Pattern $targetFile.Pattern |
                Select-Object -First 1
            if ($match -and $match.Matches[0].Groups[1].Value -ne 'esp32p4') {
                do {
                    $backupDir = "$buildDir-incompatible-$(Get-Date -Format 'yyyyMMdd-HHmmss-fffffff')"
                } while (Test-Path -LiteralPath $backupDir)
                Move-Item -LiteralPath $buildDir -Destination $backupDir
                Write-Host "Previous build targets a different chip; preserved it at $backupDir"
                break
            }
        }
    }

    Write-Host "Building $board / $gauge..."
    & idf.py @idfArgs build
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed with exit code $LASTEXITCODE; nothing was flashed."
    }

    Write-Host "Flashing $port..."
    & idf.py @idfArgs flash
    if ($LASTEXITCODE -ne 0) {
        throw "Flash failed with exit code $LASTEXITCODE."
    }
}
finally {
    $env:IDF_TARGET = $previousIdfTarget
    Pop-Location
}
