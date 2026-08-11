Get-CimInstance Win32_Process |
    Where-Object { $_.Name -like "python*" -and $_.CommandLine -like "*streamlit*industrial-automation-cell-simulator*" } |
    ForEach-Object { Stop-Process -Id $_.ProcessId -ErrorAction SilentlyContinue }

Write-Host "Requested Streamlit HMI stop. Stop OpenPLC Runtime from its own console/service manager."
