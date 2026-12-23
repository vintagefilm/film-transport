# Create the Windows venv for the Open Film Scanner PC host and report PySpin.
# Core packages come from requirements.txt. PySpin is optional: the app runs
# the mock camera until the Spinnaker wheel is installed.
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

function Get-Python312 {
    if (Get-Command py -ErrorAction SilentlyContinue) {
        $exe = & py -3.12 -c "import sys; print(sys.executable)" 2>$null
        if ($LASTEXITCODE -eq 0 -and $exe) {
            return ($exe | Select-Object -Last 1).Trim()
        }
    }
    $local = Join-Path $env:LOCALAPPDATA 'Programs\Python\Python312\python.exe'
    if (Test-Path $local) {
        return $local
    }
    foreach ($name in @('python', 'python3')) {
        if (-not (Get-Command $name -ErrorAction SilentlyContinue)) {
            continue
        }
        $exe = & $name -c "import sys; print(sys.executable if sys.version_info[:2]==(3,12) else '')"
        if ($LASTEXITCODE -eq 0 -and $exe.Trim()) {
            return $exe.Trim()
        }
    }
    return $null
}

function Find-PySpinWheel {
    if ($env:PYSPIN_WHEEL -and (Test-Path $env:PYSPIN_WHEEL)) {
        return $env:PYSPIN_WHEEL
    }
    $roots = @(
        (Join-Path $Root 'wheels'),
        'C:\Program Files\Teledyne\Spinnaker',
        'C:\Program Files\FLIR Systems\Spinnaker',
        'C:\Program Files\Spinnaker'
    )
    $found = @()
    foreach ($dir in $roots) {
        if (-not (Test-Path $dir)) { continue }
        $found += @(Get-ChildItem -Path $dir -Recurse -Filter '*.whl' -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -like 'PySpin*' -or $_.Name -like 'spinnaker_python*' })
    }
    $match = @($found | Where-Object { $_.Name -match 'cp312' -and $_.Name -match 'win_amd64' })
    if ($match.Count -gt 0) { return $match[0].FullName }
    if ($found.Count -gt 0) { return $found[0].FullName }
    return $null
}

$python = Get-Python312
if (-not $python) {
    Write-Host 'Python 3.12 was not found.' -ForegroundColor Red
    Write-Host 'Install Python 3.12 x64 (the DDR5X machine has 3.12.10) and re-run this script.'
    exit 1
}

Write-Host "Using $python"
& $python -c "import sys; raise SystemExit(0 if sys.version_info[:2]==(3,12) else 1)"
if ($LASTEXITCODE -ne 0) {
    Write-Host 'That interpreter is not Python 3.12.' -ForegroundColor Red
    exit 1
}

$venvPython = Join-Path $Root '.venv\Scripts\python.exe'
if (-not (Test-Path $venvPython)) {
    Write-Host 'Creating .venv'
    & $python -m venv (Join-Path $Root '.venv')
}

Write-Host 'Installing requirements.txt'
& $venvPython -m pip install --upgrade pip
& $venvPython -m pip install -r (Join-Path $Root 'requirements.txt')
if ($LASTEXITCODE -ne 0) {
    Write-Host 'pip install of requirements.txt failed.' -ForegroundColor Red
    exit 1
}

$importCheck = & $venvPython -c "import importlib.util; raise SystemExit(0 if importlib.util.find_spec('PySpin') else 2)"
if ($LASTEXITCODE -ne 0) {
    $wheel = Find-PySpinWheel
    if ($wheel) {
        Write-Host "Installing PySpin wheel: $wheel"
        & $venvPython -m pip install $wheel
        if ($LASTEXITCODE -ne 0) {
            Write-Host 'The PySpin wheel did not install. The app still runs with the mock camera.' -ForegroundColor Yellow
        }
    }
}

& $venvPython -c "import PySide6, serial, numpy"
if ($LASTEXITCODE -ne 0) {
    Write-Host 'PySide6, pyserial, or numpy failed to import.' -ForegroundColor Red
    exit 1
}

$pySpinCode = & $venvPython -c "import importlib.util; raise SystemExit(0 if importlib.util.find_spec('PySpin') else 2)"
Write-Host ''
if ($LASTEXITCODE -eq 0) {
    Write-Host 'PySpin: installed. The Spinnaker backend can open the Blackfly S.' -ForegroundColor Green
} else {
    Write-Host 'PySpin: NOT INSTALLED' -ForegroundColor Yellow
    Write-Host 'The shell runs with the mock camera. For the Blackfly S BFS-U3-50S5C-C (SN 20419253):'
    Write-Host '  1. Install the Teledyne Spinnaker SDK for Windows, including the USB3 driver.'
    Write-Host '  2. Install the matching Python 3.12 wheel (cp312, win_amd64).'
    Write-Host '     Drop it in pc-host\wheels, or set PYSPIN_WHEEL to the .whl path, and re-run this script.'
    Write-Host '  The wheel must be the same Spinnaker version as the installed SDK.'
}

Write-Host ''
Write-Host 'Ready.'
Write-Host '  Double-click Start-ScannerPC.vbs'
Write-Host '  or, from this folder, with a console for tracebacks:'
Write-Host '  .\.venv\Scripts\python.exe -m scanner_pc'
exit 0
