param([switch]$NoPlay, [ValidateRange(1,6)][int]$Preset = 1)
$ErrorActionPreference = 'Stop'
$ffmpeg = (Get-Command ffmpeg.exe).Source
if (!$NoPlay) { $ffplay = (Get-Command ffplay.exe).Source }
$devices = @(Get-CimInstance Win32_SerialPort | Where-Object {
    $_.PNPDeviceID -like 'USB\VID_0483&PID_5740*'
})
if ($devices.Count -ne 1) {
    throw 'Expected one Daisy USB serial port. Check patch-usb firmware and USB connection.'
}
$port = [IO.Ports.SerialPort]::new($devices[0].DeviceID, 115200)
$port.ReadTimeout = 4000
$port.DtrEnable = $true
$packet = [byte[]]::new(1008)
$pcm = [byte[]]::new(384000)
try {
    $port.Open()
    $port.DiscardInBuffer()
    if ($Preset -eq 1) { $port.Write('K') }
    else { $port.Write([string]$Preset) }
    for ($i = 0; $i -lt 384; $i++) {
        $offset = 0
        while ($offset -lt $packet.Length) {
            $offset += $port.Read($packet, $offset, $packet.Length - $offset)
        }
        if ([BitConverter]::ToUInt32($packet, 0) -ne 0x494b494b -or
            [BitConverter]::ToUInt32($packet, 4) -ne $i) {
            throw "Unexpected Daisy packet at index $i"
        }
        [Array]::Copy($packet, 8, $pcm, $i * 1000, 1000)
    }
} finally {
    $port.Dispose()
}

# Pipe the board's signed 16-bit mono samples directly to FFmpeg.
$dir = [IO.Directory]::CreateDirectory((Join-Path $PSScriptRoot '..\recordings'))
$path = Join-Path $dir.FullName ("Kicki-Daisy-P$Preset-" + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.mp3')
$encoder = [Diagnostics.Process]::new()
$encoder.StartInfo.FileName = $ffmpeg
$encoder.StartInfo.Arguments = '-v error -n -f s16le -ar 48000 -ac 1 -i pipe:0 -c:a libmp3lame -b:a 320k "' + $path + '"'
$encoder.StartInfo.UseShellExecute = $false
$encoder.StartInfo.RedirectStandardInput = $true
$encoder.StartInfo.CreateNoWindow = $true
try {
    [void]$encoder.Start()
    try {
        $encoder.StandardInput.BaseStream.Write($pcm, 0, $pcm.Length)
    } finally {
        $encoder.StandardInput.Close()
        $encoder.WaitForExit()
    }
    if ($encoder.ExitCode -ne 0) { throw "MP3 encoding failed for $path" }
} finally {
    $encoder.Dispose()
}
Write-Output $path
if (!$NoPlay) {
    & $ffplay -v error -nodisp -autoexit $path
    if ($LASTEXITCODE -ne 0) { throw "Playback failed for $path" }
}
