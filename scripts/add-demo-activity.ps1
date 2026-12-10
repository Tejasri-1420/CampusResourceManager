# scripts/add-demo-activity.ps1
#
# The demo data (database/seed.sql) has bookings on fixed November 2026
# dates. Before recording a demonstration, run this script against a running
# DEMO server to add realistic UPCOMING activity, through the REST API exactly
# as users would: lab reservations by faculty, equipment requests by students
# (waiting for approval) and two problem reports.
#
#   .\scripts\add-demo-activity.ps1 -Password Campus2026
#   .\scripts\add-demo-activity.ps1 -Password Campus2026 -Port 8097
#
# -Password is the CRM_DEMO_PASSWORD the server was started with.
param(
    [Parameter(Mandatory)][string]$Password,
    [int]$Port = 8080
)
$ErrorActionPreference = 'Stop'
$base = "http://localhost:$Port"

try { Invoke-RestMethod "$base/api/health" | Out-Null }
catch { throw "No server answers on $base. Start it first (see docs/demo-guide.md)." }

function Connect-As([string]$Email) {
    $session = New-Object Microsoft.PowerShell.Commands.WebRequestSession
    Invoke-WebRequest "$base/api/auth/login" -Method Post -ContentType 'application/json' `
        -Body (@{ email = $Email; password = $Password } | ConvertTo-Json) -WebSession $session -UseBasicParsing | Out-Null
    return $session
}

function Send-Json($Session, [string]$Method, [string]$Path, $Body, [string]$Label) {
    try {
        $response = Invoke-WebRequest "$base$Path" -Method $Method -ContentType 'application/json' `
            -Body ($Body | ConvertTo-Json) -WebSession $Session -UseBasicParsing
        Write-Host ("  {0,-48} {1}" -f $Label, $response.StatusCode) -ForegroundColor Green
    } catch {
        $reader = New-Object IO.StreamReader($_.Exception.Response.GetResponseStream())
        Write-Host ("  {0,-48} {1} {2}" -f $Label, $_.Exception.Response.StatusCode.value__, $reader.ReadToEnd()) -ForegroundColor Yellow
    }
}

# The next weekday on or after today + $Offset days (labs are booked on weekdays).
function Get-Weekday([int]$Offset) {
    $day = (Get-Date).Date.AddDays($Offset)
    while ($day.DayOfWeek -in 'Saturday', 'Sunday') { $day = $day.AddDays(1) }
    return $day.ToString('yyyy-MM-dd')
}

$meena = Connect-As 'meena.iyer@campus.edu'
$arjun = Connect-As 'arjun.rao@campus.edu'
$asha = Connect-As 'asha.raman@campus.edu'
$karthik = Connect-As 'karthik.s@campus.edu'
$divya = Connect-As 'divya.menon@campus.edu'
$rahul = Connect-As 'rahul.verma@campus.edu'

$day1 = Get-Weekday 1; $day2 = Get-Weekday 2; $day3 = Get-Weekday 4

Write-Host 'Lab reservations (faculty: approved immediately)'
Send-Json $meena POST '/api/bookings' @{ resourceType = 'LAB'; resourceId = 1; start = "$day1 09:00"; end = "$day1 11:00"; purpose = 'Data Structures lab - section A' } "CSL-101 $day1 09:00 (Dr. Meena Iyer)"
Send-Json $arjun POST '/api/bookings' @{ resourceType = 'LAB'; resourceId = 2; start = "$day1 14:00"; end = "$day1 16:00"; purpose = 'OOP in C++ practical' } "CSL-102 $day1 14:00 (Dr. Arjun Rao)"
Send-Json $meena POST '/api/bookings' @{ resourceType = 'LAB'; resourceId = 4; start = "$day2 10:00"; end = "$day2 12:30"; purpose = 'IoT workshop' } "IOT-301 $day2 10:00 (Dr. Meena Iyer)"

Write-Host 'Equipment requests (students: waiting for approval)'
Send-Json $asha POST '/api/bookings' @{ resourceType = 'EQUIPMENT'; resourceId = 3; quantity = 2; start = "$day1 14:00"; end = "$day1 16:00"; purpose = 'Mini project - sensor readings' } "2 x multimeter (Asha Raman)"
Send-Json $karthik POST '/api/bookings' @{ resourceType = 'EQUIPMENT'; resourceId = 10; quantity = 1; start = "$day2 11:00"; end = "$day2 12:00"; purpose = 'Seminar presentation' } "1 x projector (Karthik S)"
Send-Json $divya POST '/api/bookings' @{ resourceType = 'EQUIPMENT'; resourceId = 1; quantity = 1; start = "$day3 09:30"; end = "$day3 11:30"; purpose = 'Signals lab record' } "1 x oscilloscope (Divya Menon)"
Send-Json $rahul POST '/api/bookings' @{ resourceType = 'EQUIPMENT'; resourceId = 6; quantity = 1; start = "$day3 15:00"; end = "$day3 17:00"; purpose = 'Project demo rehearsal' } "1 x IoT sensor pack (Rahul Verma)"
# Asha now has 2 active bookings (1 from the seed data + 1 above), so in the
# demo she can make one more before reaching the student limit of 3.

Write-Host 'Problem reports'
Send-Json $karthik POST '/api/maintenance' @{ equipmentId = 5; priority = 'HIGH'; description = 'Two keys stuck and the display flickers after a few minutes.' } 'Raspberry Pi kit - HIGH (Karthik S)'
Send-Json $asha POST '/api/maintenance' @{ equipmentId = 12; priority = 'MEDIUM'; description = 'Network cable port is loose.' } '3D printer - MEDIUM (Asha Raman)'

Write-Host "Done. Open $base and sign in." -ForegroundColor Cyan
