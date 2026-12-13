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
Write-Host 'Gauge: 1) Oil pressure  2) Engine RPM'
$gauge = Read-Selection 'Gauge number' @{ '1' = 'oil-pressure'; '2' = 'rpm' }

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

Push-Location $projectRoot
try {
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
    Pop-Location
}
