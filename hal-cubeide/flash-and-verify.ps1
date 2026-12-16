# Flashes build\blink.elf over the Nucleo's ST-LINK, then reads the input
# (actual pin level) registers of GPIOC, GPIOB and GPIOG to show LD1 (PC7), LD2 (PB7) and
# LD3 (PG2) lighting in turn.
$ErrorActionPreference = 'Stop'
$cli = (Get-ChildItem "C:\ST\STM32CubeIDE_*\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_*\tools\bin\STM32_Programmer_CLI.exe" |
  Sort-Object FullName | Select-Object -Last 1).FullName

if ($args -notcontains '-NoFlash') {
  & $cli -c port=SWD mode=UR -w "$PSScriptRoot\build\blink.elf" -v -rst
  if ($LASTEXITCODE) { throw 'flash failed' }
}

function Read-Reg($text, $addr) {
  $line = ($text | Select-String "^$addr").Line
  [Convert]::ToUInt32($line.Split(':')[1].Trim(), 16)
}

for ($i = 0; $i -lt 24; $i++) {
  $out = & $cli -c port=SWD mode=HOTPLUG -r32 0x42020810 1 -r32 0x42020410 1 -r32 0x42021810 1
  $g = ((Read-Reg $out '0x42020810') -shr 7) -band 1
  $b = ((Read-Reg $out '0x42020410') -shr 7) -band 1
  $r = ((Read-Reg $out '0x42021810') -shr 2) -band 1
  '{0:HH:mm:ss.fff}  LD1 green={1}  LD2 blue={2}  LD3 red={3}' -f (Get-Date), $g, $b, $r
  Start-Sleep -Milliseconds 120
}
