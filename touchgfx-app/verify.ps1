# Checks the running TouchGFX app over ST-LINK without touching the screen:
#  - reads pc_link (lines received from the PC, CPU/RAM/time, LED state, UI ticks)
#  - optionally "presses" an LED button:  -Press 1|2|3  (green, blue, red)
#  - reads input_link (I2C NeoKey + encoders) and can fake them:
#      -Key 1..4   -TurnA n   -TurnB n   -PushDial 1|2   (n = detents, negative = anticlockwise)
#  - saves what the display is showing (the framebuffer in SRAM) as screen.png
param([int]$Action = 0, [int]$Key = 0, [int]$TurnA = 0, [int]$TurnB = 0, [int]$PushDial = 0, [switch]$Swap, [switch]$Native, [string]$Png = "$PSScriptRoot\screen.png")
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$plugins = (Get-ChildItem 'C:\ST\STM32CubeIDE_*\STM32CubeIDE\plugins' | Sort-Object FullName | Select-Object -Last 1).FullName
$cli = (Get-ChildItem "$plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_*\tools\bin\STM32_Programmer_CLI.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
$nm  = (Get-ChildItem "$plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*\tools\bin\arm-none-eabi-nm.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
$elf = "$PSScriptRoot\TouchGFX\build\bin\intflash.elf"

$syms = & $nm $elf
$mll = [Convert]::ToUInt32(((($syms | Select-String ' machine_link$').Line) -split ' ')[0], 16)
$inl = [Convert]::ToUInt32(((($syms | Select-String ' input_link$').Line) -split ' ')[0], 16)
$fb  = [Convert]::ToUInt32(((($syms | Select-String 'frameBufE$').Line) -split ' ')[0], 16)   # 320 x 480 RGB565, native portrait

function Read-Bytes([uint32]$addr, [int]$n) {
  $lines = & $cli -c port=SWD mode=HOTPLUG -r8 ('0x{0:X8}' -f $addr) $n | Select-String '^0x[0-9A-F]+ :'
  [byte[]](($lines | ForEach-Object { ($_.Line -split ':')[1].Trim() -split '\s+' }) | ForEach-Object { [Convert]::ToByte($_, 16) })
}
$transportNames = @('STOP', 'PAUSE', 'PLAY', 'PLAY REV', 'FAST FWD', 'FAST REV')
function Show-Link {
  $d = Read-Bytes $mll 52
  [pscustomobject]@{
    magic        = '0x{0:X8}' -f [BitConverter]::ToUInt32($d, 0)
    panel        = '{0}  framing {1}  exposure {2}' -f $transportNames[$d[8]], [BitConverter]::ToInt16($d, 10), [BitConverter]::ToUInt16($d, 12)
    machine      = '{0}  frame {1}  fps {2}  flags 0x{3:X4}' -f $transportNames[[Math]::Min($d[32], 5)], [BitConverter]::ToInt32($d, 24), ([BitConverter]::ToUInt16($d, 28) / 100), [BitConverter]::ToUInt16($d, 30)
    telemetry    = [BitConverter]::ToUInt32($d, 16)
    source       = @('none', 'machine wire', 'PC (ST-LINK)')[$d[34]]
    txFrames     = [BitConverter]::ToUInt32($d, 36)
    rxFrames     = [BitConverter]::ToUInt32($d, 40)
    rxErrors     = [BitConverter]::ToUInt32($d, 44)
    leds         = 'LD1={0} LD2={1} LD3={2}' -f ($d[15] -band 1), (($d[15] -shr 1) -band 1), (($d[15] -shr 2) -band 1)
    uiTicks      = [BitConverter]::ToUInt32($d, 48)
  }
}

Show-Link | Format-List
if ($Action -ge 1) {
  & $cli -c port=SWD mode=HOTPLUG -w8 ('0x{0:X8}' -f ($mll + 14)) ('0x{0:X2}' -f $Action) | Out-Null
  Start-Sleep -Milliseconds 700
  "After action $Action :"
  Show-Link | Format-List
}
function Show-Input {
  $d = Read-Bytes $inl 56
  $p = $d[12]
  [pscustomobject]@{
    inputMagic = '0x{0:X8}' -f [BitConverter]::ToUInt32($d, 0)
    polls      = [BitConverter]::ToUInt32($d, 4)
    i2cErrors  = [BitConverter]::ToUInt32($d, 8)
    boards     = 'keys={0} dialA={1} dialB={2}' -f ($p -band 1), (($p -shr 1) -band 1), (($p -shr 2) -band 1)
    keysHeld   = '0x{0:X}' -f $d[13]
    dialPos    = '{0} {1}' -f [BitConverter]::ToInt32($d, 16), [BitConverter]::ToInt32($d, 20)
    keyRgb     = (0..3 | ForEach-Object { '{0:X6}' -f [BitConverter]::ToUInt32($d, 24 + 4 * $_) }) -join ' '
    dialRgb    = (0..1 | ForEach-Object { '{0:X6}' -f [BitConverter]::ToUInt32($d, 40 + 4 * $_) }) -join ' '
  }
}
function Write-Byte([uint32]$addr, [int]$v) {
  & $cli -c port=SWD mode=HOTPLUG -w8 ('0x{0:X8}' -f $addr) ('0x{0:X2}' -f ($v -band 0xFF)) | Out-Null
}
Show-Input | Format-List
if ($Key -ge 1 -and $Key -le 4) { Write-Byte ($inl + 52) $Key; Start-Sleep -Milliseconds 300; "After key $Key :" }
if ($TurnA) { Write-Byte ($inl + 53) $TurnA; Start-Sleep -Milliseconds 300; "After turning dial A by $TurnA :" }
if ($TurnB) { Write-Byte ($inl + 54) $TurnB; Start-Sleep -Milliseconds 300; "After turning dial B by $TurnB :" }
if ($PushDial -eq 1 -or $PushDial -eq 2) { Write-Byte ($inl + 55) $PushDial; Start-Sleep -Milliseconds 300; "After pushing dial $PushDial :" }
if ($Key -or $TurnA -or $TurnB -or $PushDial) { Start-Sleep -Milliseconds 500; Show-Input | Format-List; Show-Link | Format-List }

$raw = "$env:TEMP\tgfx_fb.bin"
& $cli -c port=SWD mode=HOTPLUG -u ('0x{0:X8}' -f $fb) 307200 $raw | Out-Null
$bytes = [IO.File]::ReadAllBytes($raw)
$bmp = New-Object System.Drawing.Bitmap 320, 480
for ($y = 0; $y -lt 480; $y++) {
  for ($x = 0; $x -lt 320; $x++) {
    $i = 2 * ($y * 320 + $x)
    $v = [int]$bytes[$i] -bor ([int]$bytes[$i + 1] -shl 8)
    if ($Swap) { $v = (($v -band 0xFF) -shl 8) -bor ($v -shr 8) }
    $r = (($v -shr 11) -band 0x1F) * 255 / 31; $g = (($v -shr 5) -band 0x3F) * 255 / 63; $b = ($v -band 0x1F) * 255 / 31
    $bmp.SetPixel($x, $y, [System.Drawing.Color]::FromArgb([int]$r, [int]$g, [int]$b))
  }
}
if (-not $Native) { $bmp.RotateFlip([System.Drawing.RotateFlipType]::Rotate90FlipNone) }
$bmp.Save($Png, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
"Screen saved to $Png"
