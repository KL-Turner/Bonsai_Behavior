# Find-Teensys.ps1 - lists every Teensy plugged into this PC with its COM port and which one it is.
#
# Run it by double-clicking Find-Teensys.bat. Example output:
#
#   COM5   TEENSY A  -  TeensyA_FirmataDAQ        Teensy 4.1   serial 12345670   <- use this port in Bonsai
#   COM7   TEENSY B  -  SWGBE                      Teensy 4.1   serial 14567890
#
# How it works: each Teensy sketch in this repository prints an identity block when its serial port is opened and
# nothing talks to it (see TeensyID.h). This script opens each Teensy port, waits for that text, and
# closes the port again. It sends nothing to the Teensy.
#
# A port that is already open in another program (Bonsai, or the Arduino Serial Monitor) cannot be
# opened here; it is listed as "in use".

$ErrorActionPreference = 'Stop'
$waitSeconds = 7      # every sketch waits 5 s before it prints (teensyIdentityWaitMs in TeensyID.h), so allow more than that

# Teensy USB serial devices: vendor id 16C0 (PJRC), present right now, with a COM port.
$devices = @(Get-CimInstance Win32_PnPEntity |
    Where-Object { $_.PNPDeviceID -match 'VID_16C0' -and $_.Name -match '\((COM\d+)\)' })

if ($devices.Count -eq 0) {
    Write-Host 'No Teensy found. Check the USB cables.'
    return
}

$rows = foreach ($dev in $devices) {
    $null = $dev.Name -match '\((COM\d+)\)'
    $port = $Matches[1]
    # USB serial number. The COM port is one interface (&MI_00) of a composite USB device, and only the
    # parent device's ID ends in the serial number, so look the parent up in that case.
    $usbId = $dev.PNPDeviceID
    if ($usbId -match '&MI_\d+') {
        try {
            $parent = (Get-PnpDeviceProperty -InstanceId $usbId -KeyName DEVPKEY_Device_Parent -ErrorAction Stop).Data
            if ($parent) { $usbId = $parent }
        }
        catch { }
    }
    $usbSerial = ($usbId -split '\\')[-1]
    if ($usbSerial -notmatch '^\d+$') { $usbSerial = '?' }

    $text = ''
    $status = ''
    $sp = New-Object System.IO.Ports.SerialPort $port, 115200
    $sp.DtrEnable = $true       # the sketches watch for this to know a program has connected
    $sp.ReadTimeout = 500
    try {
        $sp.Open()
        $deadline = (Get-Date).AddSeconds($waitSeconds)
        while ((Get-Date) -lt $deadline) {
            Start-Sleep -Milliseconds 200
            $text += $sp.ReadExisting()
            if ($text -match 'Serial number: \d+') { Start-Sleep -Milliseconds 200; $text += $sp.ReadExisting(); break }
        }
    }
    catch [System.UnauthorizedAccessException] {
        $status = 'in use by another program (Bonsai or the Arduino Serial Monitor) - close it and run again'
    }
    catch {
        $status = 'could not open: ' + $_.Exception.Message
    }
    finally {
        if ($sp.IsOpen) { $sp.Close() }
        $sp.Dispose()
    }

    $who = ''; $board = ''
    if ($text -match 'TEENSY\s+(\S+)\s+-\s+(.+)') { $who = 'TEENSY ' + $Matches[1] + '  -  ' + $Matches[2].Trim() }
    if ($text -match 'Board:\s+(.+?)\s{2,}Serial number:') { $board = $Matches[1].Trim() }
    # The serial number the sketch itself reports is the most reliable one; use it when we have it.
    if ($text -match 'Serial number:\s+(\d+)') { $usbSerial = $Matches[1] }
    if (-not $who -and -not $status) {
        $status = 'no identity received - this Teensy is running an older sketch, or one not from this repository'
    }
    if ($who -match '^TEENSY A') { $status = '<- use this port in Bonsai (CreateArduino > PortName)' }

    [pscustomobject]@{ Port = $port; Identity = $who; Board = $board; Serial = $usbSerial; Note = $status }
}

Write-Host ''
foreach ($r in ($rows | Sort-Object { [int]($_.Port -replace 'COM', '') })) {
    $id = if ($r.Identity) { $r.Identity } else { '(unknown)' }
    Write-Host ('{0,-6} {1,-40} {2,-11} serial {3,-10} {4}' -f $r.Port, $id, $r.Board, $r.Serial, $r.Note)
}
Write-Host ''
