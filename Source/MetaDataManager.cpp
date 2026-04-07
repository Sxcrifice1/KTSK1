/* --- START OF FILE MetaDataManager.cpp --- */

#include "MetaDataManager.h"

MetaDataManager::MetaDataManager()
{
    // Define o diretório persistente e seguro:
    // Windows: C:\Users\Nome\AppData\Roaming\KitSync\Metadata
    // Mac: ~/Library/Application Support/KitSync/Metadata

    auto appData = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    metadataDirectory = appData.getChildFile("KitSync").getChildFile("Metadata");

    // Garante que a pasta existe (cria KitSync e Metadata se necessário)
    if (!metadataDirectory.exists())
    {
        metadataDirectory.createDirectory();
    }

    DBG("[METADATA] Diretorio de metadados: " << metadataDirectory.getFullPathName());
}

MetaDataManager::~MetaDataManager()
{
}

juce::File MetaDataManager::getMetadataFileForProject(const juce::String& uuid)
{
    // Retorna o caminho completo: . ../Metadata/{UUID}.json
    return metadataDirectory.getChildFile(uuid + ".json");
}

void MetaDataManager::loadProjectMetadata(const juce::String& projectUUID)
{
    currentProject.projectUUID = projectUUID;
    currentProject.buffers.clear();

    juce::File metaFile = getMetadataFileForProject(projectUUID);

    if (metaFile.existsAsFile())
    {
        juce::String jsonString = metaFile.loadFileAsString();
        auto jsonVar = juce::JSON::parse(jsonString);

        if (jsonVar.isObject())
        {
            currentProject = ProjectMetadata::fromJson(jsonVar);
            DBG("[METADATA] Projeto carregado: " << projectUUID);
            DBG("[METADATA] Buffers encontrados: " << currentProject.buffers.size());
        }
        else
        {
            DBG("[METADATA] ERRO: JSON corrompido para " << projectUUID);
        }
    }
    else
    {
        DBG("[METADATA] Novo projeto (sem arquivo existente): " << projectUUID);
    }
}

void MetaDataManager::saveProjectMetadata()
{
    if (currentProject.projectUUID.isEmpty())
    {
        DBG("[METADATA] AVISO: UUID vazio, nao salvando");
        return;
    }

    juce::File metaFile = getMetadataFileForProject(currentProject.projectUUID);

    // Dupla verificação se a pasta existe antes de salvar
    if (!metadataDirectory.exists())
        metadataDirectory.createDirectory();

    if (auto* jsonObj = currentProject.toJson())
    {
        juce::String jsonString = juce::JSON::toString(juce::var(jsonObj));

        if (metaFile.replaceWithText(jsonString))
        {
            DBG("[METADATA] Projeto salvo: " << currentProject.projectUUID);
            DBG("[METADATA] Buffers salvos: " << currentProject.buffers.size());
        }
        else
        {
            DBG("[METADATA] ERRO CRITICO: Falha ao escrever JSON!");
        }
    }
}

void MetaDataManager::registerBuffer(const AudioMetadata& meta)
{
    // Verifica se já existe para evitar duplicatas
    for (const auto& existing : currentProject.buffers)
    {
        if (existing.bufferID == meta.bufferID)
        {
            DBG("[METADATA] Buffer ja registrado: " << meta.originalFileName);
            return;
        }
    }

    currentProject.buffers.add(meta);
    saveProjectMetadata();

    DBG("[METADATA] Buffer registrado: " << meta.originalFileName << " (ID: " << meta.bufferID << ")");
}

void MetaDataManager::unregisterBuffer(const juce::String& bufferID)
{
    for (int i = 0; i < currentProject.buffers.size(); ++i)
    {
        if (currentProject.buffers.getReference(i).bufferID == bufferID)
        {
            juce::String fileName = currentProject.buffers.getReference(i).originalFileName;
            currentProject.buffers.remove(i);
            saveProjectMetadata();

            DBG("[METADATA] Buffer removido: " << fileName << " (ID: " << bufferID << ")");
            return;
        }
    }

    DBG("[METADATA] Buffer nao encontrado para remover: " << bufferID);
}

void MetaDataManager::updateBufferStatus(const juce::String& bufferID, BufferStatus newStatus)
{
    if (auto* entry = getBufferEntry(bufferID))
    {
        if (entry->status != newStatus)
        {
            entry->status = newStatus;
            entry->lastSyncTime = juce::Time::currentTimeMillis();
            saveProjectMetadata();

            juce::String statusStr;
            switch (newStatus)
            {
            case BufferStatus::Empty:       statusStr = "Empty"; break;
            case BufferStatus::Downloading: statusStr = "Downloading"; break;
            case BufferStatus::Partial:     statusStr = "Partial"; break;
            case BufferStatus::Hydrated:    statusStr = "Hydrated"; break;
            case BufferStatus::Error:       statusStr = "Error"; break;
            default:                        statusStr = "Unknown"; break;
            }

            DBG("[METADATA] Status atualizado: " << entry->originalFileName << " -> " << statusStr);
        }
    }
}

AudioMetadata* MetaDataManager::getBufferEntry(const juce::String& bufferID)
{
    for (auto& buffer : currentProject.buffers)
    {
        if (buffer.bufferID == bufferID)
            return &buffer;
    }
    return nullptr;
}

/* --- END OF FILE MetaDataManager. cpp --- */