/* --- START OF FILE SecurityMonitor.h --- */

#pragma once
#include <JuceHeader.h>

class SecurityMonitor : public juce::ChangeBroadcaster, private juce::Timer
{
public:
    // Definição dos níveis de ameaça para diferenciar Aviso vs Bloqueio
    enum class ThreatLevel
    {
        Secure,         // Nenhum risco detectado
        SafeShare,      // Apps de Comunicação (Discord, Zoom) -> Exibe Aviso Amarelo, permite continuar
        BlockedCapture  // Apps de Gravação (OBS, Fraps) -> Exibe Bloqueio Vermelho, impede troca
    };

    struct SecurityStatus
    {
        ThreatLevel level;
        juce::String processName;
    };

    SecurityMonitor();
    ~SecurityMonitor() override;

    // Retorna o status atual para a UI decidir qual overlay mostrar
    SecurityStatus getSecurityStatus() const;

    // Método utilitário para forçar o mute do áudio do sistema (se necessário)
    void enforceSystemAudioMute(bool shouldMute);

    // Listas públicas para referência na detecção
    static const juce::StringArray safeShareApps;      // Lista do Discord/Zoom etc.
    static const juce::StringArray blockedCaptureApps; // Lista do OBS/Fraps etc.

private:
    void timerCallback() override;

    // Lógica de varredura
    SecurityStatus scanForThreats();
    bool isProcessRunning(const juce::String& processName);

    SecurityStatus currentStatus = { ThreatLevel::Secure, "" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SecurityMonitor)
};

/* --- END OF FILE SecurityMonitor.h --- */