# Checks the running TouchGFX app over ST-LINK without touching the screen:
#  - reads pc_link (lines received from the PC, CPU/RAM/time, LED state, UI ticks)
#  - optionally "presses" an LED button:  -Press 1|2|3  (green, blue, red)
#  - saves what the display is showing (the framebuffer in SRAM) as screen.png
param([int]$Press = 0, [switch]$Swap, [string]$Png = "$PSScriptRoot\screen.png")
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$plugins = (Get-ChildItem 'C:\ST\STM32CubeIDE_*\STM32CubeIDE\plugins' | Sort-Object FullName | Select-Object -Last 1).FullName
$cli = (Get-ChildItem "$plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_*\tools\bin\STM32_Programmer_CLI.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
$nm  = (Get-ChildItem "$plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*\tools\bin\arm-none-eabi-nm.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
$elf = "$PSScriptRoot\TouchGFX\build\bin\intflash.elf"

$syms = & $nm $elf
$pcl = [Convert]::ToUInt32(((($syms | Select-String ' pc_link$').Line) -split ' ')[0], 16)
$fb  = 0x20011dc8   # TouchGFX_Framebuffer section (320 x 480 x RGB565), see application.map

function Read-Bytes([uint32]$addr, [int]$n) {
  $lines = & $cli -c port=SWD mode=HOTPLUG -r8 ('0x{0:X8}' -f $addr) $n | Select-String '^0x[0-9A-F]+ :'
  [byte[]](($lines | ForEach-Object { ($_.Line -split ':')[1].Trim() -split '\s+' }) | ForEach-Object { [Convert]::ToByte($_, 16) })
}
function Show-Link {
  $d = Read-Bytes $pcl 28
  [pscustomobject]@{
    magic    = '0x{0:X8}' -f [BitConverter]::ToUInt32($d, 0)
    lines    = [BitConverter]::ToUInt32($d, 4)
    cpu      = $d[12]; ram = $d[13]
    pcTime   = '{0:D2}:{1:D2}:{2:D2}' -f $d[14], $d[15], $d[16]
    leds     = 'green={0} blue={1} red={2}' -f ($d[17] -band 1), (($d[17] -shr 1) -band 1), (($d[17] -shr 2) -band 1)
    presses  = [BitConverter]::ToUInt32($d, 20)
    uiTicks  = [BitConverter]::ToUInt32($d, 24)
  }
}

Show-Link | Format-List
if ($Press -ge 1 -and $Press -le 3) {
  & $cli -c port=SWD mode=HOTPLUG -w8 ('0x{0:X8}' -f ($pcl + 18)) ('0x{0:X2}' -f $Press) | Out-Null
  Start-Sleep -Milliseconds 500
  "After pressing button $Press :"
  Show-Link | Format-List
}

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
$bmp.Save($Png, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
"Screen saved to $Png"
