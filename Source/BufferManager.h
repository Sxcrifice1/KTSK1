/* --- START OF FILE BufferManager.h --- */

#pragma once
#include <JuceHeader.h>
#include "KitSyncTypes.h"
#include "CloudflareAPI.h"

class BufferManager : public juce::Thread
{
public:
    BufferManager(CloudflareAPI& apiRef);
    ~BufferManager() override;

    // ==============================================================================
    // 1.  GERENCIAMENTO DE ARQUIVOS VIRTUAIS (VFS USER-SPACE)
    // ==============================================================================

    /**
     * @brief Cria um placeholder "inteligente" para enganar a DAW.
     * Cria um cabeçalho RIFF válido de 44 bytes.
     * O arquivo físico terá o nome ORIGINAL para a DAW mostrar corretamente.
     *
     * @param cloudID ID/Key na nuvem (ex: "users/uid/Kits/kick. wav")
     * @param fileName Nome do arquivo (ex: "kick. wav")
     * @param totalSizeBytes Tamanho real do arquivo na nuvem (para o header WAV)
     */
    AudioMetadata createPlaceholderBuffer(const juce::String& cloudID,
        const juce::String& fileName,
        juce::int64 totalSizeBytes = 0);

    /**
     * @brief Retorna o caminho do arquivo de buffer para um cloudID/fileName.
     * Cria a estrutura de pastas se necessário.
     * Usa hash do cloudID como subpasta para evitar conflitos de nomes.
     */
    juce::File getOrCreateBufferFile(const juce::String& cloudID, const juce::String& fileName);

    /**
     * @brief Verifica se o arquivo já foi baixado (tem mais de 1KB).
     */
    bool isFileHydrated(const juce::String& cloudID, const juce::String& fileName);

    /**
     * @brief Atualiza o timestamp de acesso para o algoritmo de limpeza (LRU).
     * Deve ser chamado sempre que um arquivo é carregado/tocado/arrastado.
     */
    void touchFile(AudioMetadata& meta);

    // ==============================================================================
    // 2. HIDRATAÇÃO E STREAMING
    // ==============================================================================

    /**
     * @brief Download SÍNCRONO - espera o download completar antes de retornar.
     * Usado para Drag & Drop (precisa do arquivo completo imediatamente).
     *
     * @param authToken Token de autenticação
     * @param cloudID ID/Key na nuvem
     * @param fileName Nome do arquivo
     * @param timeoutMs Timeout em milissegundos (padrão: 60 segundos)
     * @return true se o arquivo foi baixado com sucesso
     */
    bool hydrateBufferSync(const juce::String& authToken,
        const juce::String& cloudID,
        const juce::String& fileName,
        int timeoutMs = 60000);

    /**
     * @brief Baixa APENAS o início do arquivo (ex: primeiros 256KB).
     * Permite playback instantâneo ("Click & Play").
     * Define status como BufferStatus::Partial.
     */
    void hydrateHeaderOnly(const juce::String& authToken,
        AudioMetadata& meta,
        std::function<void(bool success)> callback);

    /**
     * @brief Baixa o arquivo completo (assíncrono).
     * Usado para download em background.
     */
    void hydrateBuffer(const juce::String& authToken,
        AudioMetadata& meta,
        std::function<void(bool success)> callback);

    // ==============================================================================
    // 3. LIMPEZA E CACHE (LRU)
    // ==============================================================================

    /**
     * @brief Define o limite máximo de cache em Bytes (padrão: 10GB).
     */
    void setMaxCacheSize(juce::int64 bytes);

    /**
     * @brief Verifica o tamanho total da pasta Buffers.
     * Se exceder o limite, deleta os arquivos menos acessados (LRU),
     * transformando-os de volta em placeholders para economizar espaço.
     */
    void enforceCacheLimit(juce::Array<AudioMetadata>& projectBuffers);

    /**
     * @brief Transforma TODOS os arquivos em placeholders ao fechar o projeto.
     * CRUCIAL: Isso economiza espaço em disco quando o plugin não está em uso.
     * Os metadados JSON são preservados para restaurar depois.
     */
    void purgeAllBuffersToPlaceholders(juce::Array<AudioMetadata>& buffers);

    // ==============================================================================
    // 4.  UTILITÁRIOS
    // ==============================================================================

    bool verifyBufferExists(const juce::String& localPath);
    juce::File getBufferRootDirectory() const { return bufferRootDirectory; }

private:
    CloudflareAPI& api;
    juce::File bufferRootDirectory;

    // Limite de Cache (Padrão 10 GB)
    juce::int64 maxCacheSizeBytes = 10LL * 1024 * 1024 * 1024;

    // Helper para criar arquivo WAV vazio (44 bytes - apenas header)
    void createEmptyWavFile(const juce::File& file);

    // Helper para criar header WAV com tamanho específico reportado
    void createWavHeader(const juce::File& file, juce::int64 dataLengthBytes);

    // Thread loop (reservado para uso futuro)
    void run() override;
};

/* --- END OF FILE BufferManager.h --- */