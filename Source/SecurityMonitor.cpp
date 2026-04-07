/* --- START OF FILE SecurityMonitor.cpp --- */

#include "SecurityMonitor.h"

#if JUCE_WINDOWS
#include <windows.h>
#include <tlhelp32.h>
#endif

// ==============================================================================
// LISTAS DE PROCESSOS
// ==============================================================================

// Lista de Apps "SafeShare" (Aviso Amarelo - Comunicação/Transmissão)
// Estes NÃO bloqueiam a troca, apenas exibem um aviso para o usuário confirmar.
const juce::StringArray SecurityMonitor::safeShareApps = {
    "Discord", "Discord.exe", "DiscordPTB.exe", "DiscordCanary.exe",
    "Teams", "Teams.exe", "MSTeams.exe",
    "Zoom", "Zoom.exe", "zoom.us",
    "Slack", "Slack.exe",
    "Google Meet", "chrome.exe", "msedge.exe", "firefox.exe"
};

// Lista de Apps "BlockedCapture" (Bloqueio Vermelho - Gravadores Dedicados)
// Estes BLOQUEIAM a troca e impedem o upload até que sejam fechados.
const juce::StringArray SecurityMonitor::blockedCaptureApps = {
    // OBS & Derivados
    "obs64.exe", "obs32.exe", "obs.exe", "OBS Studio",
    "Streamlabs OBS.exe", "Streamlabs Desktop.exe", "slobs.exe",

    // Gravadores de Jogo/Tela
    "Fraps.exe",
    "Bandicam.exe", "bdcam.exe",
    "Action.exe", "action_svc.exe", // Mirillis Action!
    "Dxtory.exe",
    "XSplit.Core.exe", "XSplit.exe",
    "NVIDIA Share.exe", "nvsphelper64.exe", // ShadowPlay
    "RadeonSoftware.exe", "AMDRSServ.exe", // AMD ReLive
    "Medal.exe", "MedalEncoder.exe",
    "fbx.exe", // FBX Recorder

    // Gravadores Profissionais / Produtividade
    "CamtasiaStudio.exe", "CamRecorder.exe",
    "ScreenFlow",
    "Wirecast.exe",
    "vMix64.exe", "vMix.exe",
    "Snagit32.exe", "SnagitEditor.exe", "SnagIt.exe",
    "ShareX.exe",
    "Loom.exe", "Loom Recorder.exe",

    // Gravadores de Áudio (Risco para cópia dos arquivos)
    "Audacity.exe",
    "Audition.exe",
    "TotalRecorder.exe",

    // Outros
    "QuickTime Player",
    "ffmpeg.exe"
};

// ==============================================================================
// IMPLEMENTAÇÃO DA CLASSE
// ==============================================================================

SecurityMonitor::SecurityMonitor()
{
    startTimer(1500); // Verifica a cada 1.5 segundos
}

SecurityMonitor::~SecurityMonitor()
{
    stopTimer();
}

SecurityMonitor::SecurityStatus SecurityMonitor::getSecurityStatus() const
{
    return currentStatus;
}

void SecurityMonitor::enforceSystemAudioMute(bool shouldMute)
{
    // A lógica de mute real do áudio do plugin é feita no TradeComponent via setGain(0).
    // Esta função existe caso no futuro queiramos mutar o áudio do OS (CoreAudio/WASAPI).
}

// ==============================================================================
// LÓGICA DE DETECÇÃO (WINDOWS)
// ==============================================================================

bool SecurityMonitor::isProcessRunning(const juce::String& processName)
{
#if JUCE_WINDOWS
    bool exists = false;
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (hSnap != INVALID_HANDLE_VALUE)
    {
        PROCESSENTRY32 pe32;
        pe32.dwSize = sizeof(PROCESSENTRY32);

        if (Process32First(hSnap, &pe32))
        {
            do
            {
                if (processName.equalsIgnoreCase(pe32.szExeFile))
                {
                    exists = true;
                    break;
                }
            } while (Process32Next(hSnap, &pe32));
        }
        CloseHandle(hSnap);
    }
    return exists;
#else
    // Em Mac/Linux a implementação muda, 
    // mas o retorno 'false' evita quebra de compilação.
    return false;
#endif
}

SecurityMonitor::SecurityStatus SecurityMonitor::scanForThreats()
{
    // 1. Prioridade Alta: Bloqueio Crítico (Gravadores de Tela - OBS, Fraps, etc)
    for (const auto& app : blockedCaptureApps)
    {
        if (isProcessRunning(app))
        {
            return { ThreatLevel::BlockedCapture, app };
        }
    }

    // 2. Prioridade Média: Safe Share (Comunicação - Discord, Zoom, etc)
    for (const auto& app : safeShareApps)
    {
        if (isProcessRunning(app))
        {
            return { ThreatLevel::SafeShare, app };
        }
    }

    // 3. Seguro: Nenhum programa de risco detectado
    return { ThreatLevel::Secure, "" };
}

void SecurityMonitor::timerCallback()
{
    SecurityStatus newStatus = scanForThreats();

    // Apenas notifica a UI se o nível de ameaça mudar ou o aplicativo detectado mudar
    if (newStatus.level != currentStatus.level || newStatus.processName != currentStatus.processName)
    {
        currentStatus = newStatus;
        sendChangeMessage();
    }
}

/* --- END OF FILE SecurityMonitor.cpp --- */