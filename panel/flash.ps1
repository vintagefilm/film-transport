# Builds the TouchGFX app and flashes it, internal flash plus the W25Q64 on the
# Riverdi board (the font glyphs live there), using the board's external loader.
#   powershell -ExecutionPolicy Bypass -File flash.ps1 [-NoBuild]
param([switch]$NoBuild, [string]$TouchGFX = 'E:\TouchGFX\4.27.0')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

if (-not (Test-Path 'Middlewares\ST\touchgfx\framework')) {
  "Copying the TouchGFX framework from $TouchGFX\touchgfx ..."
  New-Item -ItemType Directory -Force 'Middlewares\ST\touchgfx' | Out-Null
  foreach ($d in 'framework', 'lib', '3rdparty', 'os') {
    Copy-Item "$TouchGFX\touchgfx\$d" 'Middlewares\ST\touchgfx' -Recurse -Force
  }
}

if (-not $NoBuild) {
  & "$TouchGFX\designer\tgfx.exe" generate -p TouchGFX\STM32U575ZI_NUCLEO_RVA35HI.touchgfx
  & "$TouchGFX\designer\tgfx.exe" compile -t -p TouchGFX\STM32U575ZI_NUCLEO_RVA35HI.touchgfx
}

$plugins = (Get-ChildItem 'C:\ST\STM32CubeIDE_*\STM32CubeIDE\plugins' | Sort-Object FullName | Select-Object -Last 1).FullName
$cli = (Get-ChildItem "$plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_*\tools\bin\STM32_Programmer_CLI.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
& $cli -c port=SWD mode=UR -el gcc\W25Q64_NUCLEO-U575ZI-RVA35HI.stldr -w TouchGFX\build\bin\target.hex -v -rst
