param(
    [int]$HmiPort = 8504
)

$Root = Resolve-Path (Join-Path $PSScriptRoot "..")
Set-Location $Root

Write-Host "Start OpenPLC Runtime manually, then load plc/automation_cell.st."
Write-Host "Starting Streamlit HMI on port $HmiPort..."
Start-Process -WindowStyle Hidden -FilePath "python" -ArgumentList "-m", "streamlit", "run", "hmi\app.py", "--server.port", "$HmiPort", "--server.headless", "true"
Write-Host "Run the plant/integration simulator with:"
Write-Host "  .\build-openplc\plc_cell_simulator.exe --scenario normal --parts 1 --seed 42"
