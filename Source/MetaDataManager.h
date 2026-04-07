/* --- START OF FILE MetaDataManager.h --- */

#pragma once
#include <JuceHeader.h>
#include "KitSyncTypes.h"

class MetaDataManager
{
public:
    // ==============================================================================
    // CONSTRUTOR / DESTRUTOR
    // ==============================================================================
    MetaDataManager();
    ~MetaDataManager();

    // ==============================================================================
    // 1. GERENCIAMENTO DE SESSÃO DO PROJETO
    // ==============================================================================

    /**
     * @brief Carrega os metadados associados a um UUID de projeto.
     * Se o arquivo JSON existir em AppData/Roaming/KitSync/Metadata, carrega.
     * Se não existir, inicializa um novo projeto vazio.
     */
    void loadProjectMetadata(const juce::String& projectUUID);

    /**
     * @brief Salva o estado atual no disco (JSON).
     * Arquivo salvo em: AppData/Roaming/KitSync/Metadata/{UUID}.json
     */
    void saveProjectMetadata();

    // ==============================================================================
    // 2.  MANIPULAÇÃO DE REGISTROS DE BUFFER
    // ==============================================================================

    /**
     * @brief Registra um novo buffer no projeto atual.
     * Salva automaticamente após registrar.
     */
    void registerBuffer(const AudioMetadata& meta);

    /**
     * @brief Remove um buffer do projeto atual.
     * Salva automaticamente após remover.
     */
    void unregisterBuffer(const juce::String& bufferID);

    /**
     * @brief Atualiza o status de um buffer existente.
     * Salva automaticamente após atualizar.
     */
    void updateBufferStatus(const juce::String& bufferID, BufferStatus newStatus);

    /**
     * @brief Retorna um ponteiro para os metadados de um buffer específico.
     * @return Ponteiro para AudioMetadata ou nullptr se não encontrado.
     */
    AudioMetadata* getBufferEntry(const juce::String& bufferID);

    // ==============================================================================
    // 3. GETTERS
    // ==============================================================================

    /**
     * @brief Retorna referência para os dados do projeto atual.
     * Permite acesso direto aos buffers para operações em lote.
     */
    ProjectMetadata& getCurrentProjectData() { return currentProject; }

    /**
     * @brief Retorna o UUID do projeto atual.
     */
    juce::String getProjectUUID() const { return currentProject.projectUUID; }

private:
    // Dados do projeto atual
    ProjectMetadata currentProject;

    // Diretório onde os metadados são salvos
    juce::File metadataDirectory;

    // Helper para obter o arquivo . json baseado no UUID
    juce::File getMetadataFileForProject(const juce::String& uuid);
};

/* --- END OF FILE MetaDataManager.h --- */