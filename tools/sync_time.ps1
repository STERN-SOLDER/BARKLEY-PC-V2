param([string]$Port = '', [switch]$Once)
$ErrorActionPreference = 'Stop'
if (-not $Port) {
    Write-Host ('Available ports: ' + ([System.IO.Ports.SerialPort]::GetPortNames() -join ', '))
    $Port = Read-Host 'Enter the CH340 port (for example COM7)'
}
$zoneMap = @{
    'W. Europe Standard Time' = 'Europe/Zurich'
    'Central Europe Standard Time' = 'Europe/Warsaw'
    'Romance Standard Time' = 'Europe/Paris'
    'FLE Standard Time' = 'Europe/Kyiv'
    'UTC' = 'UTC'
}
$serialPort = $null
try {
    while ($true) {
        try {
            $serialPort = New-Object System.IO.Ports.SerialPort $Port,115200,None,8,One
            $serialPort.DtrEnable = $false
            $serialPort.RtsEnable = $false
            $serialPort.ReadTimeout = 100
            $serialPort.WriteTimeout = 1000
            $serialPort.Open()
            Write-Host ('Opened ' + $Port + '. Close PuTTY before using this helper. Ctrl+C stops it.')
            $lastPing = [DateTimeOffset]::MinValue
            $lastSync = [DateTimeOffset]::MinValue
            $deadline = [DateTimeOffset]::UtcNow.AddSeconds(10)
            $pending = $false
            $received = ''
            while ($serialPort.IsOpen) {
                $now = [DateTimeOffset]::UtcNow
                if (($now - $lastPing).TotalSeconds -ge 2) {
                    $serialPort.Write("pc ping`n")
                    $lastPing = $now
                }
                $retrySeconds = if ($pending) { 2 } else { 900 }
                if (($now - $lastSync).TotalSeconds -ge $retrySeconds) {
                    $zone = $zoneMap[[TimeZoneInfo]::Local.Id]
                    if (-not $zone) { $zone = 'Local' }
                    $offset = [int][TimeZoneInfo]::Local.GetUtcOffset([DateTime]::UtcNow).TotalMinutes
                    $serialPort.Write(('time sync {0} {1} {2}' -f [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds(),$offset,$zone) + "`n")
                    $lastSync = $now
                    $pending = $true
                }
                $received += $serialPort.ReadExisting()
                while ($received -match "[\r\n]") {
                    $pos = $received.IndexOfAny([char[]]"`r`n")
                    $line = $received.Substring(0,$pos).Trim()
                    $received = $received.Substring($pos + 1)
                    if ($line.StartsWith('STERN_TIME_OK ')) {
                        $pending = $false
                        Write-Host ('Clock synchronized: ' + $line.Substring(14))
                        if ($Once) { return }
                    } elseif ($line.StartsWith('STERN_TIME_ERROR')) { Write-Host $line }
                }
                if ($received.Length -gt 512) { $received = '' }
                if ($Once -and $now -gt $deadline) { throw 'No clock acknowledgement. Firmware0.8.13+ is required.' }
                Start-Sleep -Milliseconds 50
            }
        } catch {
            if ($Once) { throw }
            Write-Host ($_.Exception.Message + '; retrying in2seconds.')
        } finally {
            if ($serialPort) {
                if ($serialPort.IsOpen) {
                    try { $serialPort.Write("pc bye`n") } catch {}
                    $serialPort.Close()
                }
                $serialPort.Dispose()
                $serialPort = $null
            }
        }
        Start-Sleep -Seconds 2
    }
} finally {
    if ($serialPort) { $serialPort.Dispose() }
}
