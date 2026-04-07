/* --- START OF FILE BufferManager.cpp --- */

#include "BufferManager.h"
#include <fstream> // Necessário para std::fstream
#include <vector>

BufferManager::BufferManager(CloudflareAPI& apiRef)
    : juce::Thread("BufferHydrationThread"), api(apiRef)
{
    auto appDataDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    bufferRootDirectory = appDataDir.getChildFile("KitSync").getChildFile("Buffers");

    if (!bufferRootDirectory.exists())
        bufferRootDirectory.createDirectory();

    DBG("[BUFFER] Diretorio de buffers: " << bufferRootDirectory.getFullPathName());
}

BufferManager::~BufferManager()
{
    stopThread(4000);
}

// ==============================================================================
// UTILITÁRIOS DE ARQUIVO
// ==============================================================================

void BufferManager::createEmptyWavFile(const juce::File& file)
{
    if (file.exists())
        file.deleteFile();

    juce::MemoryOutputStream out;

    out.write("RIFF", 4);
    out.writeInt(36);
    out.write("WAVE", 4);
    out.write("fmt ", 4);
    out.writeInt(16);
    out.writeShort(1);
    out.writeShort(2);
    out.writeInt(44100);
    out.writeInt(44100 * 2 * 2);
    out.writeShort(4);
    out.writeShort(16);
    out.write("data", 4);
    out.writeInt(0);

    juce::FileOutputStream fileOut(file);
    if (fileOut.openedOk())
    {
        fileOut.write(out.getData(), out.getDataSize());
        fileOut.flush();
    }
}

void BufferManager::createWavHeader(const juce::File& file, juce::int64 dataLengthBytes)
{
    if (file.exists())
        file.deleteFile();

    juce::MemoryOutputStream out;
    juce::int64 riffChunkSize = 36 + dataLengthBytes;

    out.write("RIFF", 4);
    out.writeInt((int)riffChunkSize);
    out.write("WAVE", 4);
    out.write("fmt ", 4);
    out.writeInt(16);
    out.writeShort(1);
    out.writeShort(2);
    out.writeInt(44100);
    out.writeInt(44100 * 2 * 2);
    out.writeShort(4);
    out.writeShort(16);
    out.write("data", 4);
    out.writeInt((int)dataLengthBytes);

    juce::FileOutputStream fileOut(file);
    if (fileOut.openedOk())
    {
        fileOut.write(out.getData(), out.getDataSize());
        fileOut.flush();
    }
}

// === NOVO: Patch de Header usando std::fstream ===
// Corrige o header do WAV para que o player toque arquivos parciais (Preview)
void patchWavHeaderForPreview(const juce::File& file)
{
    if (!file.existsAsFile()) return;

    // Usa std::fstream para leitura e escrita binária (r+b)
    // Precisamos converter o caminho para const char* (ou wstring no Windows)
#ifdef JUCE_WINDOWS
    std::fstream stream(file.getFullPathName().toWideCharPointer(), std::ios::in | std::ios::out | std::ios::binary);
#else
    std::fstream stream(file.getFullPathName().getCharPointer(), std::ios::in | std::ios::out | std::ios::binary);
#endif

    if (!stream.is_open()) return;

    // Verifica se é WAV (RIFF....WAVE)
    char header[12];
    stream.read(header, 12);
    if (stream.gcount() != 12) return;

    if (memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0)
        return; // Não é WAV

    // Atualiza o tamanho total do arquivo no Header (RIFF size)
    // O tamanho RIFF é FileSize - 8 bytes
    juce::int64 fileSize = file.getSize();
    int riffSize = (int)(fileSize - 8);

    // RIFF size fica no offset 4
    stream.seekp(4, std::ios::beg);
    stream.write(reinterpret_cast<char*>(&riffSize), 4);

    // Tenta encontrar o chunk 'data' para corrigir o tamanho dele também
    // Busca simples nos primeiros 1024 bytes
    char chunkHeader[8];
    int pos = 12;
    int maxSearch = (int)juce::jmin((juce::int64)1024, fileSize);

    while (pos < maxSearch)
    {
        stream.seekg(pos, std::ios::beg);
        stream.read(chunkHeader, 8);
        if (stream.gcount() != 8) break;

        // Se achou 'data'
        if (memcmp(chunkHeader, "data", 4) == 0)
        {
            // O tamanho do data deve ser o que restou do arquivo
            int dataSize = (int)(fileSize - pos - 8);

            // Tamanho do chunk fica logo após o nome "data" (offset pos + 4)
            stream.seekp(pos + 4, std::ios::beg);
            stream.write(reinterpret_cast<char*>(&dataSize), 4);
            break;
        }

        // Se não for data, pula esse chunk
        int chunkSize = 0;
        memcpy(&chunkSize, chunkHeader + 4, 4);
        pos += 8 + chunkSize;
    }

    stream.close();
    // DBG("[BUFFER] Header WAV corrigido via fstream");
}

// ==============================================================================
// GERENCIAMENTO DE BUFFERS
// ==============================================================================

juce::File BufferManager::getOrCreateBufferFile(const juce::String& cloudID, const juce::String& fileName)
{
    juce::String hash = juce::String::toHexString(cloudID.hashCode64());
    juce::File bufferSubDir = bufferRootDirectory.getChildFile(hash);
    if (!bufferSubDir.exists())
        bufferSubDir.createDirectory();

    return bufferSubDir.getChildFile(fileName);
}

bool BufferManager::isFileHydrated(const juce::String& cloudID, const juce::String& fileName)
{
    juce::File bufferFile = getOrCreateBufferFile(cloudID, fileName);
    return bufferFile.existsAsFile() && bufferFile.getSize() > 1000;
}

AudioMetadata BufferManager::createPlaceholderBuffer(const juce::String& cloudID,
    const juce::String& fileName,
    juce::int64 totalSizeBytes)
{
    AudioMetadata meta;
    meta.cloudID = cloudID;
    meta.bufferID = juce::String::toHexString(cloudID.hashCode64());
    meta.originalFileName = fileName;
    meta.status = BufferStatus::Empty;
    meta.lastSyncTime = juce::Time::currentTimeMillis();
    meta.lastAccessTime = juce::Time::currentTimeMillis();
    meta.fileSize = totalSizeBytes;

    juce::File bufferFile = getOrCreateBufferFile(cloudID, fileName);
    meta.localPath = bufferFile.getFullPathName();

    if (!bufferFile.existsAsFile() || bufferFile.getSize() < 100)
    {
        if (fileName.endsWithIgnoreCase(".wav") && totalSizeBytes > 0)
            createWavHeader(bufferFile, totalSizeBytes);
        else
            createEmptyWavFile(bufferFile);
    }
    else
    {
        meta.status = BufferStatus::Hydrated;
    }

    return meta;
}

void BufferManager::touchFile(AudioMetadata& meta)
{
    meta.lastAccessTime = juce::Time::currentTimeMillis();
}

// ==============================================================================
// HIDRATAÇÃO E DOWNLOAD
// ==============================================================================

bool BufferManager::hydrateBufferSync(const juce::String& authToken,
    const juce::String& cloudID,
    const juce::String& fileName,
    int timeoutMs)
{
    juce::File finalTargetFile = getOrCreateBufferFile(cloudID, fileName);

    // 1. Verifica se já está em cache
    if (finalTargetFile.existsAsFile() && finalTargetFile.getSize() > 1000)
    {
        return true;
    }

    DBG("[BUFFER] Cache miss. Iniciando download ATOMICO...");

    // 2. Cria arquivo temporário
    juce::File tempDownloadFile = finalTargetFile.getSiblingFile(finalTargetFile.getFileName() + ".tmp");
    if (tempDownloadFile.exists())
        tempDownloadFile.deleteFile();

    std::atomic<bool> downloadComplete(false);
    std::atomic<bool> downloadSuccess(false);
    juce::String downloadError;

    // 3. Baixa para o TEMP
    api.downloadFileToPath(authToken, cloudID, tempDownloadFile,
        [&downloadComplete, &downloadSuccess, &downloadError](bool success, juce::String errorMsg)
        {
            downloadSuccess = success;
            downloadError = errorMsg;
            downloadComplete = true;
        });

    // 4. Espera com DispatchLoop (Evita Deadlock)
    int elapsed = 0;
    while (!downloadComplete.load() && elapsed < timeoutMs)
    {
#if JUCE_MODAL_LOOPS_PERMITTED
        juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
#else
        jassertfalse; // Requer JUCE_MODAL_LOOPS_PERMITTED=1
        juce::Thread::sleep(50);
#endif
        elapsed += 50;
    }

    // 5. Swap (Troca atômica)
    if (downloadComplete.load() && downloadSuccess.load())
    {
        if (tempDownloadFile.getSize() > 100)
        {
            // Apaga placeholder antigo
            if (finalTargetFile.exists())
                finalTargetFile.deleteFile();

            // Renomeia .tmp para .wav (Instantâneo)
            bool moveResult = tempDownloadFile.moveFileTo(finalTargetFile);

            if (moveResult)
            {
                DBG("[BUFFER] Download e Swap OK! (" << finalTargetFile.getSize() << " bytes)");
                return true;
            }
        }
    }

    // Limpeza se falhou
    if (tempDownloadFile.exists()) tempDownloadFile.deleteFile();

    return false;
}

void BufferManager::hydrateHeaderOnly(const juce::String& authToken,
    AudioMetadata& meta,
    std::function<void(bool)> callback)
{
    touchFile(meta);
    juce::File targetFile(meta.localPath);

    if (targetFile.getSize() > 10 * 1024)
    {
        meta.status = BufferStatus::Partial;
        if (callback) callback(true);
        return;
    }

    meta.status = BufferStatus::Downloading;

    // Baixa 320KB para um bom preview
    juce::int64 headerSize = 320 * 1024;
    juce::int64 endByte = (meta.fileSize > 0 && meta.fileSize < headerSize) ? -1 : headerSize;

    api.downloadFileRange(authToken, meta.cloudID, targetFile, 0, endByte,
        [this, meta, callback, headerSize](bool success, juce::String errorMsg) mutable
        {
            if (success)
            {
                // Patch do Header para WAVs grandes parciais
                if (meta.originalFileName.endsWithIgnoreCase(".wav") && meta.fileSize > headerSize)
                {
                    patchWavHeaderForPreview(juce::File(meta.localPath));
                }

                bool fullDownload = (meta.fileSize > 0 && juce::File(meta.localPath).getSize() >= meta.fileSize);
                meta.status = fullDownload ? BufferStatus::Hydrated : BufferStatus::Partial;
                meta.lastSyncTime = juce::Time::currentTimeMillis();
            }
            else
            {
                meta.status = BufferStatus::Error;
                if (meta.originalFileName.endsWithIgnoreCase(".wav"))
                    createWavHeader(juce::File(meta.localPath), meta.fileSize);
                else
                    createEmptyWavFile(juce::File(meta.localPath));
            }

            if (callback) callback(success);
        });
}

void BufferManager::hydrateBuffer(const juce::String& authToken,
    AudioMetadata& meta,
    std::function<void(bool)> callback)
{
    touchFile(meta);
    juce::File targetFile(meta.localPath);

    if (meta.status == BufferStatus::Hydrated && targetFile.getSize() >= meta.fileSize && meta.fileSize > 0)
    {
        if (callback) callback(true);
        return;
    }

    meta.status = BufferStatus::Downloading;

    api.downloadFileToPath(authToken, meta.cloudID, targetFile,
        [this, meta, callback](bool success, juce::String errorMsg) mutable
        {
            if (success)
            {
                meta.status = BufferStatus::Hydrated;
                meta.lastSyncTime = juce::Time::currentTimeMillis();
            }
            else
            {
                meta.status = BufferStatus::Error;
            }

            if (callback) callback(success);
        });
}

// ==============================================================================
// LIMPEZA E CACHE (LRU)
// ==============================================================================

void BufferManager::setMaxCacheSize(juce::int64 bytes)
{
    maxCacheSizeBytes = bytes;
}

void BufferManager::enforceCacheLimit(juce::Array<AudioMetadata>& projectBuffers)
{
    juce::int64 currentTotalSize = 0;

    for (auto& meta : projectBuffers)
    {
        if (meta.status == BufferStatus::Hydrated || meta.status == BufferStatus::Partial)
        {
            juce::File f(meta.localPath);
            if (f.existsAsFile())
                currentTotalSize += f.getSize();
        }
    }

    if (currentTotalSize <= maxCacheSizeBytes)
        return;

    std::vector<AudioMetadata*> candidates;
    for (auto& meta : projectBuffers)
    {
        if (meta.status == BufferStatus::Hydrated || meta.status == BufferStatus::Partial)
            candidates.push_back(&meta);
    }

    std::sort(candidates.begin(), candidates.end(),
        [](AudioMetadata* a, AudioMetadata* b) {
            return a->lastAccessTime < b->lastAccessTime;
        });

    for (auto* meta : candidates)
    {
        if (currentTotalSize <= maxCacheSizeBytes)
            break;

        juce::File f(meta->localPath);
        juce::int64 sizeFreed = f.getSize();

        if (meta->originalFileName.endsWithIgnoreCase(".wav"))
            createWavHeader(f, meta->fileSize);
        else
            createEmptyWavFile(f);

        meta->status = BufferStatus::Empty;
        currentTotalSize -= sizeFreed;
    }
}

void BufferManager::purgeAllBuffersToPlaceholders(juce::Array<AudioMetadata>& buffers)
{
    DBG("[BUFFER] PURGE: Limpando cache...");

    int count = 0;
    juce::int64 bytesFreed = 0;

    for (auto& meta : buffers)
    {
        juce::File f(meta.localPath);
        if (f.existsAsFile() && f.getSize() > 100)
        {
            juce::int64 sizeBefore = f.getSize();

            if (meta.originalFileName.endsWithIgnoreCase(".wav"))
                createWavHeader(f, meta.fileSize);
            else
                createEmptyWavFile(f);

            bytesFreed += (sizeBefore - 44);
            count++;

            meta.status = BufferStatus::Empty;
        }
    }

    DBG("[BUFFER] Arquivos convertidos: " << count);
}

bool BufferManager::verifyBufferExists(const juce::String& localPath)
{
    return juce::File(localPath).existsAsFile();
}

void BufferManager::run()
{
    while (!threadShouldExit())
    {
        wait(100);
    }
}

/* --- END OF FILE BufferManager.cpp --- */