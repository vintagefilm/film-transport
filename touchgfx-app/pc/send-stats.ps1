# Sends this PC's CPU load, memory use and the time to the Nucleo once a second,
# over the ST-LINK virtual COM port (USART1 on the board, 115200 8N1).
# Line format: S,<cpu %>,<ram %>,<hh>,<mm>,<ss>\n
# Run:   powershell -ExecutionPolicy Bypass -File send-stats.ps1 [-Port COM5]
# Stop:  Ctrl+C in its window (or close the window).
param([string]$Port)

function Find-StlinkPort {
  $dev = Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match 'STLink Virtual COM Port \((COM\d+)\)' } | Select-Object -First 1
  if ($dev -and $dev.Name -match '\((COM\d+)\)') { return $Matches[1] }
  return $null
}

while ($true) {
  $name = if ($Port) { $Port } else { Find-StlinkPort }
  if (-not $name) { Write-Host 'Waiting for the ST-LINK virtual COM port...'; Start-Sleep 3; continue }

  $sp = New-Object System.IO.Ports.SerialPort $name, 115200, 'None', 8, 'One'
  $sp.NewLine = "`n"
  try {
    $sp.Open()
    Write-Host "Sending to $name. Press Ctrl+C to stop."
    while ($true) {
      $cpu = [int](Get-CimInstance Win32_PerfFormattedData_PerfOS_Processor -Filter "Name='_Total'").PercentProcessorTime
      $os  = Get-CimInstance Win32_OperatingSystem
      $ram = [int](100 * (1 - $os.FreePhysicalMemory / $os.TotalVisibleMemorySize))
      $t   = Get-Date
      $line = 'S,{0},{1},{2},{3},{4}' -f $cpu, $ram, $t.Hour, $t.Minute, $t.Second
      $sp.WriteLine($line)
      Write-Host ("{0:HH:mm:ss}  CPU {1,3}%  RAM {2,3}%" -f $t, $cpu, $ram)
      Start-Sleep -Milliseconds (1000 - (Get-Date).Millisecond)
    }
  } catch {
    Write-Host "Port $name not available ($($_.Exception.Message)). Retrying..."
    Start-Sleep 3
  } finally {
    if ($sp.IsOpen) { $sp.Close() }
    $sp.Dispose()
  }
}
