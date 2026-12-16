# Flashes build\lcd-demo.elf over the Nucleo's ST-LINK, then reads the lcd_diag
# struct from RAM to check the display: controller ID, registers, and one GRAM
# pixel read back from each colour bar. Pass -NoFlash to only read.
$ErrorActionPreference = 'Stop'
$plugins = (Get-ChildItem 'C:\ST\STM32CubeIDE_*\STM32CubeIDE\plugins' | Sort-Object FullName | Select-Object -Last 1).FullName
$cli = (Get-ChildItem "$plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_*\tools\bin\STM32_Programmer_CLI.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
$nm  = (Get-ChildItem "$plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*\tools\bin\arm-none-eabi-nm.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
$elf = "$PSScriptRoot\build\lcd-demo.elf"

if ($args -notcontains '-NoFlash') {
  & $cli -c port=SWD mode=UR -w $elf -v -rst
  if ($LASTEXITCODE) { throw 'flash failed' }
  Start-Sleep -Seconds 3
}

$addr = '0x' + ((& $nm $elf | Select-String ' lcd_diag$').Line -split ' ')[0]
function Read-Diag {
  $lines = & $cli -c port=SWD mode=HOTPLUG -r8 $addr 44 | Select-String '^0x[0-9A-F]+ :'
  [byte[]](($lines | ForEach-Object { ($_.Line -split ':')[1].Trim() -split '\s+' }) | ForEach-Object { [Convert]::ToByte($_, 16) })
}

$d = Read-Diag
$magic = [BitConverter]::ToUInt32($d, 0)
'magic   : 0x{0:X8} {1}' -f $magic, $(if ($magic -eq 0x4C434421) { 'ok' } else { 'NOT RUNNING' })
'stage   : {0} (4 = drawn)' -f [BitConverter]::ToUInt32($d, 4)
'ID4     : {0:X2} {1:X2} {2:X2}  {3}' -f $d[9], $d[10], $d[11], $(if ($d[10] -eq 0x94 -and $d[11] -eq 0x88) { 'ILI9488 ok' } else { 'unexpected' })
'MADCTL  : 0x{0:X2}   PIXFMT: 0x{1:X2}   power mode: 0x{2:X2} (0x9C = on)' -f $d[12], $d[13], $d[14]
$names = 'white', 'yellow', 'cyan', 'green', 'magenta', 'red', 'blue', 'black'
for ($i = 0; $i -lt 8; $i++) {
  $o = 16 + 3 * $i
  '  bar {0,-8} R={1:X2} G={2:X2} B={3:X2}' -f $names[$i], $d[$o], $d[$o + 1], $d[$o + 2]
}
$s1 = [BitConverter]::ToUInt32($d, 40); Start-Sleep -Seconds 2; $s2 = [BitConverter]::ToUInt32((Read-Diag), 40)
'uptime  : {0} -> {1} s over 2 s' -f $s1, $s2
