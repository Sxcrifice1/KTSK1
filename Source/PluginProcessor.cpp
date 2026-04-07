/* --- START OF FILE PluginProcessor.cpp --- */

#include "PluginProcessor.h"
#include "PluginEditor.h"

// ==============================================================================
// CONSTRUTOR / DESTRUTOR
// ==============================================================================

KitSyncAudioProcessor::KitSyncAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
    bufferManager(cloudAPI)
{
    // 1. Configura local de salvamento das credenciais (Persistência Global)
    // Isso cria um arquivo .settings na pasta de dados do usuário
    juce::PropertiesFile::Options options;
    options.applicationName = "KitSync";
    options.filenameSuffix = ".settings";
    options.folderName = "ClydesAudio";
    options.osxLibrarySubFolder = "Application Support";
    options.commonToAllUsers = false;
    options.ignoreCaseOfKeyNames = true;

    appProperties.setStorageParameters(options);

    // Inicializa gerenciador de dispositivos de áudio
    deviceManager.initialiseWithDefaultDevices(0, 2);

    // Garante UUID inicial se for uma nova instância
    if (metaManager.getProjectUUID().isEmpty())
    {
        metaManager.loadProjectMetadata(juce::Uuid().toString());
    }

    // 2. Tenta carregar login salvo (Auto-Login) ao iniciar o plugin
    loadSavedToken();

    // Inicia o Timer de Limpeza de Cache (Roda a cada 30 segundos)
    startTimer(30 * 1000);

    DBG("[PROCESSOR] KitSyncAudioProcessor inicializado");
}

KitSyncAudioProcessor::~KitSyncAudioProcessor()
{
    stopTimer();

    // MÁGICA FINAL: Transforma tudo em placeholders (44 bytes) ao fechar
    // Isso garante que o plugin não ocupe espaço quando não usado
    cleanUpOnClose();

    deviceManager.closeAudioDevice();

    DBG("[PROCESSOR] KitSyncAudioProcessor destruido");
}

// ==============================================================================
// INFORMAÇÕES DO PLUGIN
// ==============================================================================

const juce::String KitSyncAudioProcessor::getName() const { return JucePlugin_Name; }
bool KitSyncAudioProcessor::acceptsMidi() const { return false; }
bool KitSyncAudioProcessor::producesMidi() const { return false; }
bool KitSyncAudioProcessor::isMidiEffect() const { return false; }
double KitSyncAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int KitSyncAudioProcessor::getNumPrograms() { return 1; }
int KitSyncAudioProcessor::getCurrentProgram() { return 0; }
void KitSyncAudioProcessor::setCurrentProgram(int index) { juce::ignoreUnused(index); }
const juce::String KitSyncAudioProcessor::getProgramName(int index) { juce::ignoreUnused(index); return {}; }
void KitSyncAudioProcessor::changeProgramName(int index, const juce::String& newName) { juce::ignoreUnused(index, newName); }

// ==============================================================================
// PROCESSAMENTO DE ÁUDIO (PASS-THROUGH)
// ==============================================================================

void KitSyncAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(sampleRate, samplesPerBlock);
}

void KitSyncAudioProcessor::releaseResources()
{
}

bool KitSyncAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void KitSyncAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Limpa os canais de saída que não têm entrada
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    // Como é um browser, o áudio passa direto
    // A reprodução do preview ocorre na classe AudioPlayerComponent
}

// ==============================================================================
// EDITOR
// ==============================================================================

bool KitSyncAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* KitSyncAudioProcessor::createEditor()
{
    return new KitSyncAudioProcessorEditor(*this);
}

// ==============================================================================
// PERSISTÊNCIA DE LOGIN (AUTO-LOGIN)
// ==============================================================================

void KitSyncAudioProcessor::loadSavedToken()
{
    auto* props = appProperties.getUserSettings();
    if (props != nullptr)
    {
        juce::String savedToken = props->getValue("auth_token");

        if (savedToken.isNotEmpty())
        {
            // Define token na memória
            authToken = savedToken;

            // Tenta obter dados do usuário com este token (decodificação básica ou cache)
            // Se o token estiver expirado, a API retornará erro nas requisições futuras
            userInfo = cloudAPI.getUserInfoFromToken(authToken);

            DBG("[PROCESSOR] Token carregado do disco automaticamente.");
        }
    }
}

// === CORREÇÃO: Função agora aceita o parâmetro 'persist' ===
void KitSyncAudioProcessor::setAuthToken(const juce::String& token, bool persist)
{
    authToken = token;

    auto* props = appProperties.getUserSettings();
    if (props != nullptr)
    {
        if (persist)
        {
            // Se o usuário marcou "Manter conectado", salva no disco
            props->setValue("auth_token", token);
            DBG("[PROCESSOR] Token salvo no disco (Persistente).");
        }
        else
        {
            // Se desmarcou, remove do disco (para não logar sozinho na próxima)
            // mas mantém na memória RAM para a sessão atual
            props->removeValue("auth_token");
            DBG("[PROCESSOR] Token apenas na memoria (Sessao).");
        }
        props->saveIfNeeded();
    }
}

void KitSyncAudioProcessor::logout()
{
    authToken = "";
    userInfo = CloudflareAPI::UserInfo(); // Limpa user info

    // Remove do disco para garantir que não logue sozinho na próxima vez
    auto* props = appProperties.getUserSettings();
    if (props != nullptr)
    {
        props->removeValue("auth_token");
        props->saveIfNeeded();
    }
    DBG("[PROCESSOR] Logout realizado. Token removido.");
}

// ==============================================================================
// LÓGICA CORE: PERSISTÊNCIA (SAVE / LOAD DO PROJETO)
// ==============================================================================

void KitSyncAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    DBG("[PROCESSOR] getStateInformation chamado - Salvando estado...");

    juce::DynamicObject::Ptr state = new juce::DynamicObject();

    // Garante que temos um UUID
    if (metaManager.getProjectUUID().isEmpty())
    {
        metaManager.loadProjectMetadata(juce::Uuid().toString());
    }

    state->setProperty("projectUUID", metaManager.getProjectUUID());

    // Salvamos o token no estado do projeto também por compatibilidade/backup
    state->setProperty("authToken", authToken);

    // Salva metadados no disco (JSON) antes de salvar o state do plugin
    metaManager.saveProjectMetadata();

    juce::MemoryOutputStream stream(destData, true);
    juce::JSON::writeToStream(stream, juce::var(state.get()));

    DBG("[PROCESSOR] Estado salvo.  UUID: " << metaManager.getProjectUUID());
}

void KitSyncAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    DBG("[PROCESSOR] setStateInformation chamado - Restaurando estado...");

    juce::MemoryInputStream stream(data, static_cast<size_t>(sizeInBytes), false);
    juce::var state = juce::JSON::parse(stream);

    // Nota: O token do estado do projeto é restaurado apenas se o auto-login falhar
    if (authToken.isEmpty() && state.hasProperty("authToken"))
    {
        authToken = state["authToken"].toString();
        DBG("[PROCESSOR] Token restaurado do estado do projeto.");
    }

    if (state.hasProperty("projectUUID"))
    {
        juce::String uuid = state["projectUUID"].toString();
        DBG("[PROCESSOR] UUID restaurado: " << uuid);

        // Carrega metadados (quais arquivos estão neste projeto)
        metaManager.loadProjectMetadata(uuid);

        // Restaura os arquivos (baixa headers)
        restoreProjectFiles();
    }
    else
    {
        metaManager.loadProjectMetadata(juce::Uuid().toString());
    }
}

// ==============================================================================
// LÓGICA CORE: DRAG & DROP
// ==============================================================================

juce::File KitSyncAudioProcessor::prepareFileForDrag(const juce::String& cloudKey,
    const juce::String& fileName,
    juce::int64 fileSize)
{
    DBG("[PROCESSOR] prepareFileForDrag chamado");
    DBG("[PROCESSOR]   cloudKey: " << cloudKey);
    DBG("[PROCESSOR]   fileName: " << fileName);
    DBG("[PROCESSOR]   fileSize: " << fileSize);

    if (authToken.isEmpty())
    {
        DBG("[PROCESSOR] ERRO: Token vazio");
        return juce::File();
    }

    // 1. Verifica se já está em cache (hidratado)
    if (bufferManager.isFileHydrated(cloudKey, fileName))
    {
        juce::File cachedFile = bufferManager.getOrCreateBufferFile(cloudKey, fileName);
        DBG("[PROCESSOR] Cache hit!  Usando: " << cachedFile.getFileName() << " (" << cachedFile.getSize() << " bytes)");

        // Registra nos metadados se ainda não estiver
        juce::String bufferID = juce::String::toHexString(cloudKey.hashCode64());
        if (metaManager.getBufferEntry(bufferID) == nullptr)
        {
            AudioMetadata meta;
            meta.cloudID = cloudKey;
            meta.bufferID = bufferID;
            meta.originalFileName = fileName;
            meta.localPath = cachedFile.getFullPathName();
            meta.fileSize = cachedFile.getSize();
            meta.status = BufferStatus::Hydrated;
            meta.lastAccessTime = juce::Time::currentTimeMillis();
            meta.lastSyncTime = juce::Time::currentTimeMillis();
            metaManager.registerBuffer(meta);
        }

        return cachedFile;
    }

    // 2.  Cria placeholder e registra nos metadados
    DBG("[PROCESSOR] Cache miss. Criando placeholder e iniciando download...");
    AudioMetadata meta = bufferManager.createPlaceholderBuffer(cloudKey, fileName, fileSize);
    metaManager.registerBuffer(meta);

    // 3.  Faz download SÍNCRONO (espera completar antes de retornar)
    bool success = bufferManager.hydrateBufferSync(authToken, cloudKey, fileName, 60000);

    if (success)
    {
        juce::File downloadedFile = bufferManager.getOrCreateBufferFile(cloudKey, fileName);

        // Atualiza status nos metadados
        metaManager.updateBufferStatus(meta.bufferID, BufferStatus::Hydrated);

        DBG("[PROCESSOR] Download concluido: " << downloadedFile.getFileName()
            << " (" << downloadedFile.getSize() << " bytes)");

        return downloadedFile;
    }

    DBG("[PROCESSOR] Falha no download.  Retornando arquivo placeholder.");
    return juce::File(meta.localPath);
}

void KitSyncAudioProcessor::triggerPreFetch(const juce::String& cloudKey,
    const juce::String& fileName,
    juce::int64 fileSize)
{
    if (authToken.isEmpty())
        return;

    // Verifica se já está em cache
    if (bufferManager.isFileHydrated(cloudKey, fileName))
        return;

    // Cria placeholder e inicia download em background
    AudioMetadata meta = bufferManager.createPlaceholderBuffer(cloudKey, fileName, fileSize);

    if (metaManager.getBufferEntry(meta.bufferID) == nullptr)
        metaManager.registerBuffer(meta);

    bufferManager.hydrateBuffer(authToken, meta, [this, meta](bool success) mutable
        {
            if (success)
            {
                metaManager.updateBufferStatus(meta.bufferID, BufferStatus::Hydrated);
                DBG("[PROCESSOR] PreFetch concluido: " << meta.originalFileName);
            }
        });
}

// ==============================================================================
// RESTAURAÇÃO E LIMPEZA
// ==============================================================================

void KitSyncAudioProcessor::restoreProjectFiles()
{
    if (authToken.isEmpty())
    {
        DBG("[PROCESSOR] restoreProjectFiles: Token vazio, pulando restauracao");
        return;
    }

    auto& projectData = metaManager.getCurrentProjectData();

    DBG("[PROCESSOR] ========================================");
    DBG("[PROCESSOR] RESTORE: Restaurando " << projectData.buffers.size() << " arquivos.. .");

    for (auto& bufferMeta : projectData.buffers)
    {
        // Baixa apenas o HEADER/ATAQUE (primeiros 256KB) para carregamento rápido
        bufferManager.hydrateHeaderOnly(authToken, bufferMeta, [this, bufferMeta](bool success) mutable
            {
                if (success)
                {
                    metaManager.updateBufferStatus(bufferMeta.bufferID, bufferMeta.status);
                    DBG("[PROCESSOR] Restaurado: " << bufferMeta.originalFileName);
                }
                else
                {
                    DBG("[PROCESSOR] Falha ao restaurar: " << bufferMeta.originalFileName);
                }
            });
    }

    DBG("[PROCESSOR] ========================================");
}

void KitSyncAudioProcessor::cleanUpOnClose()
{
    auto& projectData = metaManager.getCurrentProjectData();

    if (projectData.buffers.size() > 0)
    {
        DBG("[PROCESSOR] ========================================");
        DBG("[PROCESSOR] CLEANUP: Convertendo " << projectData.buffers.size() << " arquivos em placeholders...");

        // Transforma tudo em placeholders (44 bytes) para economizar espaço
        bufferManager.purgeAllBuffersToPlaceholders(projectData.buffers);

        // Salva metadados para restaurar depois
        metaManager.saveProjectMetadata();

        DBG("[PROCESSOR] Metadados salvos.  Plugin pronto para fechar.");
        DBG("[PROCESSOR] ========================================");
    }
}

// ==============================================================================
// TIMER - VERIFICAÇÃO PERIÓDICA DE CACHE
// ==============================================================================

void KitSyncAudioProcessor::timerCallback()
{
    checkCacheLimits();
}

void KitSyncAudioProcessor::checkCacheLimits()
{
    // Limite de 10GB para a pasta de cache
    bufferManager.setMaxCacheSize(10LL * 1024 * 1024 * 1024);

    auto& projectData = metaManager.getCurrentProjectData();
    bufferManager.enforceCacheLimit(projectData.buffers);
}

// ==============================================================================
// CRIAÇÃO DA INSTÂNCIA DO PLUGIN
// ==============================================================================

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KitSyncAudioProcessor();
}

/* --- END OF FILE PluginProcessor.cpp --- */