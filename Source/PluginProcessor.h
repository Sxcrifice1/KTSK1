/* --- START OF FILE PluginProcessor.h --- */

#pragma once

#include <JuceHeader.h>
#include "KitSyncTypes.h"
#include "CloudflareAPI.h"
#include "MetaDataManager.h"
#include "BufferManager.h"

class KitSyncAudioProcessor : public juce::AudioProcessor, public juce::Timer
{
public:
    // ==============================================================================
    // CONSTRUTOR / DESTRUTOR
    // ==============================================================================
    KitSyncAudioProcessor();
    ~KitSyncAudioProcessor() override;

    // ==============================================================================
    // PROCESSAMENTO DE ÁUDIO (PADRÃO JUCE)
    // ==============================================================================
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // ==============================================================================
    // EDITOR DA UI
    // ==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    // ==============================================================================
    // INFORMAÇÕES DO PLUGIN
    // ==============================================================================
    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    // ==============================================================================
    // PERSISTÊNCIA DE ESTADO (CRUCIAL PARA O FL STUDIO)
    // ==============================================================================
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ==============================================================================
    // GETTERS PARA A UI
    // ==============================================================================
    CloudflareAPI& getAPI() { return cloudAPI; }
    MetaDataManager& getMetaDataManager() { return metaManager; }
    BufferManager& getBufferManager() { return bufferManager; }
    juce::AudioDeviceManager& getAudioDeviceManager() { return deviceManager; }

    // ==============================================================================
    // AUTENTICAÇÃO E USUÁRIO (COM PERSISTÊNCIA)
    // ==============================================================================
    CloudflareAPI::UserInfo getUserInfo() const { return userInfo; }
    void setUserInfo(const CloudflareAPI::UserInfo& info) { userInfo = info; }

    juce::String getAuthToken() const { return authToken; }

    // --- ALTERAÇÃO AQUI: Adicionado bool persist ---
    // Define o token e decide se salva no disco (persist = true) ou só memória
    void setAuthToken(const juce::String& token, bool persist);

    // Tenta carregar token salvo ao iniciar
    void loadSavedToken();

    // Limpa token da memoria e do disco
    void logout();

    // ==============================================================================
    // LÓGICA CORE: DRAG & DROP E CACHE
    // ==============================================================================

    /**
     * @brief Prepara um arquivo para ser arrastado para a DAW.
     *
     * Fluxo:
     * 1. Verifica se o arquivo já está em cache (hidratado)
     * 2. Se não está, faz download SÍNCRONO (espera completar)
     * 3.  Registra nos metadados para persistência
     * 4. Retorna o arquivo local com conteúdo
     *
     * @param cloudKey ID/Key do arquivo na nuvem
     * @param fileName Nome original do arquivo
     * @param fileSize Tamanho total do arquivo na nuvem
     * @return Arquivo local pronto para arrastar (com conteúdo)
     */
    juce::File prepareFileForDrag(const juce::String& cloudKey,
        const juce::String& fileName,
        juce::int64 fileSize);

    /**
     * @brief (Uso futuro) Pré-carrega arquivos em background.
     */
    void triggerPreFetch(const juce::String& cloudKey,
        const juce::String& fileName,
        juce::int64 fileSize);

private:
    // ==============================================================================
    // SUBSISTEMAS
    // ==============================================================================
    CloudflareAPI cloudAPI;
    BufferManager bufferManager;
    MetaDataManager metaManager;

    // ==============================================================================
    // ESTADO
    // ==============================================================================
    CloudflareAPI::UserInfo userInfo;
    juce::String authToken;
    juce::AudioDeviceManager deviceManager;

    // Gerenciador de propriedades (Salvar login no disco)
    juce::ApplicationProperties appProperties;

    // ==============================================================================
    // TIMER (Para checagem periódica de cache)
    // ==============================================================================
    void timerCallback() override;

    // ==============================================================================
    // HELPERS INTERNOS
    // ==============================================================================

    /**
     * @brief Restaura arquivos ao abrir projeto.
     * Usa hydrateHeaderOnly para carregamento instantâneo.
     */
    void restoreProjectFiles();

    /**
     * @brief Transforma arquivos em placeholders ao fechar.
     * Economiza espaço em disco quando o plugin não está em uso.
     */
    void cleanUpOnClose();

    /**
     * @brief Verifica limites de cache e deleta arquivos antigos (LRU).
     */
    void checkCacheLimits();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KitSyncAudioProcessor)
};

/* --- END OF FILE PluginProcessor.h --- */