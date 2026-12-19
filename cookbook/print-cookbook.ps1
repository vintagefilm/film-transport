<#
  Scanner Cookbook print helper (Scanner Build Lab)
  Prints cookbook PDFs on the Brother HL-L8360CDW series.

  Usage:
    print-cookbook.ps1                      # prints everything in cookbook\to-print (prefers SBL-PRINT-PACKET*.pdf)
    print-cookbook.ps1 -File <path.pdf>     # prints one PDF
    print-cookbook.ps1 -DryRun              # report only: printer, engine, files; prints nothing, moves nothing
    print-cookbook.ps1 -KeepInQueue         # do not move printed files to cookbook\printed
    print-cookbook.ps1 -Printer "<name>"

  Engine: Windows built-in Windows.Data.Pdf renderer + System.Drawing PrintDocument.
  Each page is rendered to a 300 dpi bitmap and printed with its own orientation
  (landscape pages -> Landscape = true), scaled to fit the printable area, aspect ratio kept,
  so mixed portrait/landscape packets are not clipped or turned.
#>
[CmdletBinding()]
param(
    [string]$File,
    [string]$Printer = "Brother HL-L8360CDW series",
    [switch]$DryRun,
    [switch]$KeepInQueue
)

$ErrorActionPreference = 'Stop'
$Root    = Split-Path -Parent $MyInvocation.MyCommand.Path
$Queue   = Join-Path $Root 'to-print'
$Printed = Join-Path $Root 'printed'
$LogFile = Join-Path $Root 'print-log.txt'
$Dpi     = 300

function Write-Log([string]$msg) {
    $line = "{0}  {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'), $msg
    Add-Content -Path $LogFile -Value $line -Encoding UTF8
}

# ---------- engine ----------
$engineOk = $true; $engineErr = ''
try {
    [Windows.Data.Pdf.PdfDocument, Windows.Data.Pdf, ContentType = WindowsRuntime] | Out-Null
    [Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime] | Out-Null
    [Windows.Data.Pdf.PdfPageRenderOptions, Windows.Data.Pdf, ContentType = WindowsRuntime] | Out-Null
    Add-Type -AssemblyName System.Runtime.WindowsRuntime
    Add-Type -AssemblyName System.Drawing
} catch { $engineOk = $false; $engineErr = $_.Exception.Message }

$script:asTaskGeneric = $null; $script:asTaskAction = $null
if ($engineOk) {
    $script:asTaskGeneric = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
        $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
    $script:asTaskAction = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
        $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncAction' })[0]
}
function AwaitOp($op, [Type]$t) { $task = $script:asTaskGeneric.MakeGenericMethod($t).Invoke($null, @($op)); $task.Wait(-1) | Out-Null; $task.Result }
function AwaitAction($op) { $task = $script:asTaskAction.Invoke($null, @($op)); $task.Wait(-1) | Out-Null }

function Open-Pdf([string]$path) {
    $sf = AwaitOp ([Windows.Storage.StorageFile]::GetFileFromPathAsync($path)) ([Windows.Storage.StorageFile])
    AwaitOp ([Windows.Data.Pdf.PdfDocument]::LoadFromFileAsync($sf)) ([Windows.Data.Pdf.PdfDocument])
}

function Get-PdfPageInfo([string]$path) {
    $doc = Open-Pdf $path
    $info = @()
    for ($i = 0; $i -lt $doc.PageCount; $i++) {
        $pg = $doc.GetPage([uint32]$i)
        $w = $pg.Size.Width / 72.0; $h = $pg.Size.Height / 72.0
        $info += [pscustomobject]@{ Page = $i + 1; WidthIn = [math]::Round($w, 2); HeightIn = [math]::Round($h, 2)
                                    Orientation = $(if ($w -gt $h) { 'Landscape' } else { 'Portrait' }) }
        $pg.Dispose()
    }
    $info
}

function Render-PdfPages([string]$path, [string]$tmpDir) {
    $doc = Open-Pdf $path
    $pages = New-Object System.Collections.ArrayList
    for ($i = 0; $i -lt $doc.PageCount; $i++) {
        $pg = $doc.GetPage([uint32]$i)
        $opt = New-Object Windows.Data.Pdf.PdfPageRenderOptions
        $opt.DestinationWidth  = [uint32][math]::Round($pg.Size.Width  / 72.0 * $Dpi)
        $opt.DestinationHeight = [uint32][math]::Round($pg.Size.Height / 72.0 * $Dpi)
        $ras = New-Object Windows.Storage.Streams.InMemoryRandomAccessStream
        AwaitAction ($pg.RenderToStreamAsync($ras, $opt))
        $net = [System.IO.WindowsRuntimeStreamExtensions]::AsStreamForRead($ras)
        $png = Join-Path $tmpDir ("page_{0:D3}.png" -f ($i + 1))
        $fs = [System.IO.File]::Create($png); $net.CopyTo($fs); $fs.Close(); $net.Dispose(); $ras.Dispose()
        [void]$pages.Add([pscustomobject]@{ Path = $png; Landscape = ($pg.Size.Width -gt $pg.Size.Height) })
        $pg.Dispose()
    }
    , $pages
}

$script:pages = $null; $script:pageIdx = 0
function Send-PagesToPrinter($pages, [string]$printerName, [string]$docName) {
    $script:pages = $pages; $script:pageIdx = 0
    $pd = New-Object System.Drawing.Printing.PrintDocument
    $pd.PrinterSettings.PrinterName = $printerName
    if (-not $pd.PrinterSettings.IsValid) { throw "Printer '$printerName' is not valid." }
    $pd.DocumentName = $docName
    $pd.OriginAtMargins = $false
    $pd.DefaultPageSettings.Landscape = [bool]$pages[0].Landscape
    $pd.add_QueryPageSettings({
        param($sender, $e)
        $e.PageSettings.Landscape = [bool]$script:pages[$script:pageIdx].Landscape
    })
    $pd.add_PrintPage({
        param($sender, $e)
        $img = [System.Drawing.Image]::FromFile($script:pages[$script:pageIdx].Path)
        try {
            $pb = $e.PageBounds
            $imgW = $img.Width / $Dpi * 100.0; $imgH = $img.Height / $Dpi * 100.0
            $scale = [math]::Min($pb.Width / $imgW, $pb.Height / $imgH)
            $dw = $imgW * $scale; $dh = $imgH * $scale
            $dx = ($pb.Width - $dw) / 2.0; $dy = ($pb.Height - $dh) / 2.0
            $e.Graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $e.Graphics.DrawImage($img, [single]$dx, [single]$dy, [single]$dw, [single]$dh)
        } finally { $img.Dispose() }
        $script:pageIdx++
        $e.HasMorePages = ($script:pageIdx -lt $script:pages.Count)
    })
    $pd.Print()
    $pd.Dispose()
}

function Wait-Spooler([string]$printerName, [string]$docName, [int]$timeoutSec = 180) {
    $deadline = (Get-Date).AddSeconds($timeoutSec)
    Start-Sleep -Seconds 2
    while ((Get-Date) -lt $deadline) {
        $jobs = @(Get-PrintJob -PrinterName $printerName -ErrorAction SilentlyContinue | Where-Object { $_.DocumentName -eq $docName })
        if ($jobs.Count -eq 0) { return 'left spooler (sent to printer)' }
        $bad = @($jobs | Where-Object { "$($_.JobStatus)" -match 'Error|Offline|PaperOut|Blocked|UserIntervention' })
        if ($bad.Count -gt 0) { return "spooler reports: $($bad[0].JobStatus)" }
        Start-Sleep -Seconds 2
    }
    'timeout waiting for spooler (job still queued)'
}

# ---------- checks ----------
Write-Output "Scanner Cookbook print helper - root: $Root"
$prn = Get-Printer -Name $Printer -ErrorAction SilentlyContinue
if ($prn) { Write-Output "Printer: $Printer  status: $($prn.PrinterStatus)" } else { Write-Output "Printer: $Printer  NOT FOUND" }
if ($engineOk) { Write-Output "PDF engine: Windows.Data.Pdf (built-in) + System.Drawing PrintDocument, $Dpi dpi, per-page orientation" }
else { Write-Output "PDF engine: NOT AVAILABLE - $engineErr" }

# ---------- file list ----------
$files = @()
if ($File) {
    $fp = if ([System.IO.Path]::IsPathRooted($File)) { $File } else { Join-Path (Get-Location) $File }
    if (-not (Test-Path $fp)) { throw "File not found: $fp" }
    $files = @(Get-Item $fp)
} else {
    if (-not (Test-Path $Queue)) { throw "Queue folder missing: $Queue" }
    $all = @(Get-ChildItem -Path $Queue -Filter *.pdf | Sort-Object Name)
    $packet = @($all | Where-Object { $_.Name -like 'SBL-PRINT-PACKET*.pdf' })
    if ($packet.Count -gt 0) {
        $files = $packet
        $others = @($all | Where-Object { $_.Name -notlike 'SBL-PRINT-PACKET*.pdf' })
        if ($others.Count -gt 0) { Write-Output ("Note: packet found; {0} other PDF(s) in to-print skipped this run: {1}" -f $others.Count, (($others | ForEach-Object Name) -join ', ')) }
    } else { $files = $all }
}

if ($files.Count -eq 0) { Write-Output "Nothing to print."; exit 0 }

Write-Output ("Files to print: {0}" -f $files.Count)
foreach ($f in $files) {
    Write-Output ("  {0}  ({1} bytes)" -f $f.FullName, $f.Length)
    if ($engineOk) {
        foreach ($p in (Get-PdfPageInfo $f.FullName)) {
            Write-Output ("     page {0}: {1} x {2} in  {3}" -f $p.Page, $p.WidthIn, $p.HeightIn, $p.Orientation)
        }
    }
}

if ($DryRun) {
    Write-Output "DryRun: nothing printed, nothing moved."
    exit 0
}

if (-not $prn) { throw "Printer '$Printer' not found." }
if (-not $engineOk) { throw "PDF engine not available." }
if (-not (Test-Path $Printed)) { New-Item -ItemType Directory -Path $Printed | Out-Null }

$queueFull = (Get-Item $Queue -ErrorAction SilentlyContinue).FullName
foreach ($f in $files) {
    $tmp = Join-Path $env:TEMP ("sbl_print_" + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $tmp | Out-Null
    try {
        $pages = Render-PdfPages $f.FullName $tmp
        $docName = "Cookbook " + $f.Name
        Send-PagesToPrinter $pages $Printer $docName
        $sp = Wait-Spooler $Printer $docName
        Write-Log ("PRINTED  file={0}  pages={1}  printer={2}  spooler={3}" -f $f.FullName, $pages.Count, $Printer, $sp)
        Write-Output ("Printed {0} ({1} pages) - {2}" -f $f.Name, $pages.Count, $sp)
        if (-not $KeepInQueue -and $f.DirectoryName -eq $queueFull) {
            Move-Item -Path $f.FullName -Destination (Join-Path $Printed $f.Name) -Force
            Write-Output ("  moved to printed\{0}" -f $f.Name)
        }
    } catch {
        Write-Log ("FAILED   file={0}  printer={1}  error={2}" -f $f.FullName, $Printer, $_.Exception.Message)
        throw
    } finally {
        Remove-Item -Path $tmp -Recurse -Force -ErrorAction SilentlyContinue
    }
}
