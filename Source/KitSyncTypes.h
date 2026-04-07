/* --- START OF FILE KitSyncTypes.h --- */

#pragma once
#include <JuceHeader.h>

// ==============================================================================
// ENUMS
// ==============================================================================

/**
 * @brief Status do buffer local.
 * Indica o estado atual do arquivo em relação à nuvem.
 */
enum class BufferStatus
{
    Empty,          // Placeholder (44 bytes) - apenas header WAV
    Downloading,    // Download em progresso
    Partial,        // Download parcial (apenas header/ataque)
    Hydrated,       // Arquivo completo baixado
    Error           // Erro no download
};

// ==============================================================================
// ESTRUTURAS DE DADOS
// ==============================================================================

/**
 * @brief Metadados de um arquivo de áudio gerenciado pelo plugin.
 * Contém todas as informações necessárias para rastrear e restaurar arquivos.
 */
struct AudioMetadata
{
    juce::String cloudID;           // Key/ID na nuvem (ex: "users/uid/Kits/kick. wav")
    juce::String bufferID;          // ID local único (hash do cloudID)
    juce::String originalFileName;  // Nome original do arquivo (ex: "kick. wav")
    juce::String localPath;         // Caminho completo do arquivo local
    juce::int64 fileSize = 0;       // Tamanho total do arquivo na nuvem
    BufferStatus status = BufferStatus::Empty;
    juce::int64 lastSyncTime = 0;   // Timestamp do último sync com a nuvem
    juce::int64 lastAccessTime = 0; // Timestamp do último acesso (para LRU)

    // ==============================================================================
    // SERIALIZAÇÃO JSON
    // ==============================================================================

    juce::DynamicObject* toJson() const
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("cloudID", cloudID);
        obj->setProperty("bufferID", bufferID);
        obj->setProperty("originalFileName", originalFileName);
        obj->setProperty("localPath", localPath);
        obj->setProperty("fileSize", fileSize);
        obj->setProperty("status", static_cast<int>(status));
        obj->setProperty("lastSyncTime", lastSyncTime);
        obj->setProperty("lastAccessTime", lastAccessTime);
        return obj;
    }

    static AudioMetadata fromJson(const juce::var& json)
    {
        AudioMetadata meta;
        if (auto* obj = json.getDynamicObject())
        {
            meta.cloudID = obj->getProperty("cloudID").toString();
            meta.bufferID = obj->getProperty("bufferID").toString();
            meta.originalFileName = obj->getProperty("originalFileName").toString();
            meta.localPath = obj->getProperty("localPath").toString();
            meta.fileSize = static_cast<juce::int64>(obj->getProperty("fileSize"));
            meta.status = static_cast<BufferStatus>(static_cast<int>(obj->getProperty("status")));
            meta.lastSyncTime = static_cast<juce::int64>(obj->getProperty("lastSyncTime"));
            meta.lastAccessTime = static_cast<juce::int64>(obj->getProperty("lastAccessTime"));
        }
        return meta;
    }
};

/**
 * @brief Metadados de um projeto.
 * Contém o UUID do projeto e a lista de todos os buffers associados.
 */
struct ProjectMetadata
{
    juce::String projectUUID;               // UUID único do projeto
    juce::Array<AudioMetadata> buffers;     // Lista de buffers do projeto

    // ==============================================================================
    // SERIALIZAÇÃO JSON
    // ==============================================================================

    juce::DynamicObject* toJson() const
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("projectUUID", projectUUID);

        juce::Array<juce::var> buffersArray;
        for (const auto& buffer : buffers)
        {
            buffersArray.add(juce::var(buffer.toJson()));
        }
        obj->setProperty("buffers", buffersArray);

        return obj;
    }

    static ProjectMetadata fromJson(const juce::var& json)
    {
        ProjectMetadata project;
        if (auto* obj = json.getDynamicObject())
        {
            project.projectUUID = obj->getProperty("projectUUID").toString();

            if (obj->hasProperty("buffers"))
            {
                auto buffersVar = obj->getProperty("buffers");
                if (buffersVar.isArray())
                {
                    for (const auto& bufferVar : *buffersVar.getArray())
                    {
                        project.buffers.add(AudioMetadata::fromJson(bufferVar));
                    }
                }
            }
        }
        return project;
    }
};

/* --- END OF FILE KitSyncTypes. h --- */