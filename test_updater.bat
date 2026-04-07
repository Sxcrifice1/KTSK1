@echo off
:: Arquivo para testar o layout do Shell do R2 sem precisar compilar o Plugin
:: Utilize este BAT para ajustar o cavalo e as logos ate ficarem perfeitos!

set "SCRIPT_URL=https://assets.clydes.com.br/update_script_Cloudflare.ps1"
set "DUMMY_DOWNLOAD_URL=https://assets.clydes.com.br/KitSync_Universal.zip"
set "DUMMY_PLUGIN_PATH=%CD%\KitSync_Test_Dummy.vst3"

:: O comando abaixo simula EXATAMENTE o que o C++ faz
conhost.exe powershell.exe -ExecutionPolicy Bypass -NoProfile -WindowStyle Normal -Command ^
    "mode con: cols=120 lines=65; " ^
    "$env:UPDATE_URL='%DUMMY_DOWNLOAD_URL%'; " ^
    "$env:UPDATE_PATH='%DUMMY_PLUGIN_PATH%'; " ^
    "$wc = New-Object System.Net.WebClient; " ^
    "[System.Net.ServicePointManager]::ServerCertificateValidationCallback = {$true}; " ^
    "$wc.Encoding = [System.Text.Encoding]::UTF8; " ^
    "[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; " ^
    "try { Invoke-Expression $wc.DownloadString('%SCRIPT_URL%') } catch { Write-Host ('ERRO FATAL: ' + $_); Start-Sleep -Seconds 15 }"

pause
