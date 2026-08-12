param(
    [string]$HostName = "127.0.0.1",
    [int]$Port = 5020
)

$ErrorActionPreference = "Stop"
$Root = Resolve-Path (Join-Path $PSScriptRoot "..")
Set-Location $Root

Write-Host "Checking OpenPLC Modbus TCP at $HostName`:$Port"
$tcp = Test-NetConnection $HostName -Port $Port
if (-not $tcp.TcpTestSucceeded) {
    Write-Error "OpenPLC Modbus TCP is not reachable."
}

$exe = Join-Path $Root "build-live\cell_simulator.exe"
if (-not (Test-Path $exe)) {
    Write-Error "Missing build-live\cell_simulator.exe. Build the project first."
}

& $exe --mode plc --health-check --plc-host $HostName --plc-port $Port
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $exe --mode plc --plc-host $HostName --plc-port $Port --parts 1 --seed 42 --poll-ms 20
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Live PLC validation command completed. Review logs/plc_plant_events.csv and OpenPLC Runtime logs."
