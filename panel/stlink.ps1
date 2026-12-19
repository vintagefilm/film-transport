# Picks the ST-LINK that is wired to the panel (NUCLEO-U575ZI-Q, device ID
# 0x482), so a flash or a verify never reaches the 767 motor board's ST-LINK
# when both are plugged in. Dot-source it, then use $Probe in every
# STM32_Programmer_CLI connect string:  -c port=SWD $Probe ...
#   $Sn   if set, that ST-LINK serial number is used as is.
function Find-PanelProbe([string]$cli, [string]$Sn) {
  if ($Sn) { return "sn=$Sn" }
  $serials = @(& $cli -l st | Select-String 'ST-LINK SN\s*:\s*(\S+)' | ForEach-Object { $_.Matches[0].Groups[1].Value })
  if ($serials.Count -eq 0) { throw 'No ST-LINK found. Is the panel plugged in?' }
  foreach ($s in $serials) {
    $out = & $cli -c port=SWD sn=$s mode=HOTPLUG | Out-String
    if ($out -match 'Device ID\s*:\s*0x482') { return "sn=$s" }
  }
  throw ('None of the ST-LINKs ({0}) is connected to an STM32U575 (device ID 0x482). Pass -Sn to choose one.' -f ($serials -join ', '))
}
