# Flashes build\blink.elf over the Nucleo's ST-LINK, then reads GPIOC->ODR
# (0x42020814) a few times to show PC7 (LD1 green) toggling.
$ErrorActionPreference = 'Stop'
$cli = (Get-ChildItem "C:\ST\STM32CubeIDE_*\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_*\tools\bin\STM32_Programmer_CLI.exe" |
  Sort-Object FullName | Select-Object -Last 1).FullName

& $cli -c port=SWD mode=UR -w "$PSScriptRoot\build\blink.elf" -v -rst
if ($LASTEXITCODE) { throw 'flash failed' }

for ($i = 0; $i -lt 12; $i++) {
  $line = (& $cli -c port=SWD mode=HOTPLUG -r32 0x42020814 1 | Select-String '^0x42020814').Line
  $v = [Convert]::ToUInt32($line.Split(':')[1].Trim(), 16)
  '{0:HH:mm:ss.fff}  PC7={1}' -f (Get-Date), (($v -shr 7) -band 1)
  Start-Sleep -Milliseconds 150
}
