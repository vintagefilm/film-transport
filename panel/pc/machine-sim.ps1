# Pretends to be the machine's STM32, over the ST-LINK virtual COM port.
#
# The panel sends the same frames on USART1 (the ST-LINK USB serial port) as on
# the machine wire, so this script can answer in the machine's place: it reads
# PANEL_STATE and STEP, runs a pretend film transport, and sends TELEMETRY back
# ten times a second. Protocol: common/link_protocol.h. It keeps the same rules
# as the motor board: the film moves only with tension taut and the lamp off;
# a link loss, the lamp going on or tension going off latches a stop that only
# a STOP from the panel clears (so does power-up); STEP is refused while
# stopped by a rule.
#
#   powershell -ExecutionPolicy Bypass -File pc\machine-sim.ps1 [-Port COM5] [-Fps 24]
param([string]$Port = '', [double]$Fps = 24.0, [int]$FastSpeed = 8)
$ErrorActionPreference = 'Stop'

# Find the panel: with more than one ST-LINK plugged in (the motor board has
# one too), listen on each ST-LINK serial port for the panel's PANEL_STATE
# frames (0xA5 0x10), which it sends five times a second. Keep looking until
# one turns up, so this can be started before the panel.
function Find-PanelPort {
  $ports = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match 'STLink Virtual COM Port \((COM\d+)\)' } |
    ForEach-Object { [regex]::Match($_.Name, 'COM\d+').Value })
  foreach ($p in $ports) {
    $probe = New-Object System.IO.Ports.SerialPort $p, 115200, 'None', 8, 'One'
    $probe.ReadTimeout = 100
    try { $probe.Open() } catch { continue }
    $prev = -1; $found = $false; $until = (Get-Date).AddSeconds(1.5)
    while (-not $found -and (Get-Date) -lt $until) {
      try { $b = $probe.ReadByte() } catch { continue }
      if ($prev -eq 0xA5 -and $b -eq 0x10) { $found = $true }
      $prev = $b
    }
    $probe.Close()
    if ($found) { return $p }
  }
  return $null
}
if (-not $Port) {
  Write-Host 'Looking for the panel on the ST-LINK serial ports...'
  while (-not ($Port = Find-PanelPort)) {
    Write-Host '  not found yet (is the panel plugged in and running?), trying again'
    Start-Sleep 2
  }
}

function Get-Crc8([byte[]]$data) {
  $crc = 0
  foreach ($b in $data) {
    $crc = $crc -bxor $b
    for ($i = 0; $i -lt 8; $i++) {
      if ($crc -band 0x80) { $crc = (($crc -shl 1) -bxor 0x07) -band 0xFF } else { $crc = ($crc -shl 1) -band 0xFF }
    }
  }
  [byte]$crc
}

$names = @('STOP', 'PAUSE', 'PLAY', 'PLAY REV', 'FAST FWD', 'FAST REV')
$speed = @(0, 0, 1, -1, $FastSpeed, -$FastSpeed)   # frames per frame period

$sp = New-Object System.IO.Ports.SerialPort $Port, 115200, 'None', 8, 'One'
$sp.ReadTimeout = 50
$sp.Open()
Write-Host "Machine simulator on $Port at $Fps fps. Ctrl-C to stop."

$transport = 0; $tensionWanted = $false; $tensionAt = 0.0; $tensioned = $false; $lampOn = $false; $framing = 0; $exposure = 500; $frame = 0.0; $panelSeen = $false; $runFps = $Fps; $rate = 0.0; $lastResetSeq = -1; $panelRx = 0; $lastStateAt = 0.0; $linkLost = $false; $hold = $true
$buf = New-Object System.Collections.Generic.List[byte]
$clock = [Diagnostics.Stopwatch]::StartNew()
$lastTick = 0.0; $lastSend = 0.0; $lastStepSeq = -1

try {
  while ($true) {
    # ---- read whatever arrived and pull out whole frames
    $n = $sp.BytesToRead
    if ($n -gt 0) { $chunk = New-Object byte[] $n; [void]$sp.Read($chunk, 0, $n); $buf.AddRange($chunk) }
    while ($buf.Count -ge 4) {
      if ($buf[0] -ne 0xA5) { $buf.RemoveAt(0); continue }
      $len = $buf[2]
      if ($len -gt 32) { $buf.RemoveAt(0); continue }
      if ($buf.Count -lt $len + 4) { break }
      $body = $buf.GetRange(1, $len + 2).ToArray()
      if ((Get-Crc8 $body) -ne $buf[$len + 3]) { $buf.RemoveAt(0); continue }
      $type = $body[0]; $p = $body[2..($len + 1)]
      $buf.RemoveRange(0, $len + 4)

      if ($type -eq 0x10 -and $len -ge 6) {
        $panelRx = ($panelRx + 1) % 256
        $lastStateAt = $clock.Elapsed.TotalSeconds
        if ($linkLost) { $linkLost = $false; Write-Host ('{0:HH:mm:ss}  link back (stays stopped until the panel sends STOP)' -f (Get-Date)) }
        $t = $p[1]; if ($t -ge $names.Count) { $t = 0 }
        if ($t -eq 0 -and $hold) { $hold = $false }
        $fr = [BitConverter]::ToInt16($p, 2); $ex = [BitConverter]::ToUInt16($p, 4)
        $tw = ($len -ge 7) -and (($p[6] -band 1) -ne 0)
        $lw = ($len -ge 7) -and (($p[6] -band 2) -ne 0)
        if ($len -ge 8 -and $p[7] -gt 0 -and $p[7] -ne $runFps) { $runFps = [double]$p[7]; Write-Host ('{0:HH:mm:ss}  panel: RUN SPEED {1} fps' -f (Get-Date), $runFps) }
        if ($lw -and -not $lampOn) { $hold = $true }
        if ($lw -ne $lampOn) { $lampOn = $lw; Write-Host ('{0:HH:mm:ss}  panel: PREVIEW LAMP {1}' -f (Get-Date), $(if ($lw) { 'ON' } else { 'OFF' })) }
        if ($tensionWanted -and -not $tw) { $hold = $true; $tensioned = $false }
        if ($tw -ne $tensionWanted) { $tensionWanted = $tw; $tensionAt = $clock.Elapsed.TotalSeconds + 1.0; Write-Host ('{0:HH:mm:ss}  panel: TENSION {1}' -f (Get-Date), $(if ($tw) { 'ON' } else { 'OFF' })) }
        if (-not $panelSeen -or $t -ne $transport -or $fr -ne $framing -or $ex -ne $exposure) {
          $transport = $t; $framing = $fr; $exposure = $ex; $panelSeen = $true
          Write-Host ('{0:HH:mm:ss}  panel: {1,-8} framing {2,4}  exposure {3,5:N1} %' -f (Get-Date), $names[$t], $fr, ($ex / 10))
        }
      } elseif ($type -eq 0x12 -and $len -ge 1) {
        if ($p[0] -ne $lastResetSeq) {
          $lastResetSeq = $p[0]; $frame = 0.0
          Write-Host ('{0:HH:mm:ss}  panel: COUNTER RESET -> frame 0' -f (Get-Date))
        }
      } elseif ($type -eq 0x11 -and $len -ge 2) {
        if ($p[0] -ne $lastStepSeq) {
          $lastStepSeq = $p[0]
          $steps = [int]$p[1]; if ($steps -gt 127) { $steps -= 256 }
          if (-not $tensioned -or $lampOn -or $hold -or $linkLost) {
            Write-Host ('{0:HH:mm:ss}  panel: STEP {1:+0;-0}  refused (no tension, lamp on, or stopped by a rule)' -f (Get-Date), $steps)
          } else {
            $frame += $steps
            Write-Host ('{0:HH:mm:ss}  panel: STEP {1:+0;-0}  -> frame {2}' -f (Get-Date), $steps, [int]$frame)
          }
        }
      }
    }

    # ---- run the transport
    $now = $clock.Elapsed.TotalSeconds
    # no PANEL_STATE for 1 s: stop, drop tension, and stay stopped until a STOP
    if ($panelSeen -and -not $linkLost -and $now - $lastStateAt -ge 1.0) {
      $linkLost = $true; $hold = $true; $tensioned = $false; $tensionWanted = $false
      Write-Host ('{0:HH:mm:ss}  LINK LOST: no PANEL_STATE for 1 s, stopped' -f (Get-Date))
    }
    # the machine refuses to move the film without tension, with the preview lamp on,
    # or while a stop is latched
    $moving = $speed[$transport]; if (-not $tensioned -or $lampOn -or $hold -or $linkLost) { $moving = 0 }
    # PLAY runs at the speed set on the panel; fast wind is FastSpeed x the base fps
    $rate = if ([math]::Abs($moving) -eq 1) { $moving * $runFps } else { $moving * $Fps }
    $frame += $rate * ($now - $lastTick)
    $lastTick = $now

    # ---- telemetry, 10 per second
    if ($now - $lastSend -ge 0.1) {
      $lastSend = $now
      # the dancer arms take a second to take up the slack, or to let go
      if ($tensioned -ne $tensionWanted -and $now -ge $tensionAt) { $tensioned = $tensionWanted }
      $flags = 0
      if ($moving -ne 0) { $flags = $flags -bor 0x01 }                   # MOTOR   transport motor turning
      if ($lampOn) { $flags = $flags -bor 0x02 }                         # PREVIEW preview lamp on
      if ($tensioned) { $flags = $flags -bor 0x04 }                      # TENSION film is taut
      if ([math]::Abs($framing) -ge 500) { $flags = $flags -bor 0x08 }   # LIMIT   framing at the end of its travel
      $fpsX100 = [int]([math]::Abs($rate) * 100)
      if ($fpsX100 -gt 65535) { $fpsX100 = 65535 }
      $pl = New-Object System.Collections.Generic.List[byte]
      # transport: what the film is actually doing, not what was asked
      $actual = if ($moving -ne 0) { $transport } elseif ($transport -eq 1) { 1 } else { 0 }
      $pl.Add(1); $pl.Add([byte]$actual)
      $pl.AddRange([BitConverter]::GetBytes([uint16]$flags))
      $pl.AddRange([BitConverter]::GetBytes([int32][math]::Floor($frame)))
      $pl.AddRange([BitConverter]::GetBytes([uint16]$fpsX100))
      $pl.Add([byte]$panelRx)   # PANEL_STATE frames heard: proves we still hear the panel
      $body = [byte[]](@(0x80, $pl.Count) + $pl.ToArray())
      $f = [byte[]](@(0xA5) + $body + @(Get-Crc8 $body))
      $sp.Write($f, 0, $f.Length)
    }
    Start-Sleep -Milliseconds 10
  }
} finally {
  $sp.Close()
}
