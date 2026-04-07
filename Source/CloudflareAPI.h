/* --- START OF FILE CloudflareAPI.h --- */

#pragma once
#include <JuceHeader.h>

class CloudflareAPI {
public:
  CloudflareAPI();
  ~CloudflareAPI() = default;

  // ==============================================================================
  // ESTRUTURAS DE DADOS
  // ==============================================================================

  struct UserInfo {
    juce::String uid;
    juce::String email;
    juce::String displayName;
    juce::String planId;
    juce::String planName;
    float storageLimitGB = 0.0f; // Cota Total
    float storageUsedGB = 0.0f;  // Cota Usada
    juce::String photoURL;
    juce::String role;
    bool isAdmin = false;
  };

  struct CloudAsset {
    juce::String key;
    juce::int64 size = 0;
    juce::String lastModified;
    juce::String etag;
  };

  struct RemoteFileMeta {
    bool exists = false;
    juce::int64 size = 0;
    juce::String contentType;
    juce::String lastModified;
  };

  struct FolderUploadResult {
    int totalFiles = 0;
    int successCount = 0;
    int failedCount = 0;
    juce::StringArray failedFiles;
  };

  // --- ESTRUTURA COMPLETA PARA O SISTEMA DE TROCAS ---
  struct TradeStatus {
    juce::String id;
    juce::String status; // awaiting_join, both_joined, processing_swap,
                         // completed, locked
    juce::String
        securityAlert; // Mensagem de alerta de segurança (ex: "OBS Detectado")

    // Dados do criador da sala
    juce::String creatorName;
    juce::String creatorStatus; // none, uploading, ready, confirmed
    juce::String creatorFolder;
    juce::String creatorPhotoURL;
    juce::int64 creatorFolderSize = 0;

    // Dados do participante (joiner)
    juce::String joinerName;
    juce::String joinerStatus; // none, uploading, ready, confirmed
    juce::String joinerFolder;
    juce::String joinerPhotoURL;
    juce::int64 joinerFolderSize = 0;

    // JSON strings brutas para debug
    juce::String creator;
    juce::String joiner;
  };

  enum class FileType { Audio, MIDI, Text, Unknown };

  enum class BlockedReason { NotBlocked, Image, Executable, Archive, Unknown };

  // ==============================================================================
  // AUTENTICAÇÃO
  // ==============================================================================
  void login(const juce::String &email, const juce::String &password,
             std::function<void(bool success, juce::String token,
                                juce::String errorMsg)>
                 callback);

  UserInfo getUserInfoFromToken(const juce::String &token);

  // ==============================================================================
  // NAVEGAÇÃO E LISTAGEM
  // ==============================================================================
  void listUserFiles(
      const juce::String &token,
      std::function<void(bool success, const juce::Array<CloudAsset> &assets,
                         juce::String errorMsg)>
          callback);

  // ==============================================================================
  // OPERAÇÕES CRUD (ARQUIVOS E PASTAS)
  // ==============================================================================
  void createFolder(
      const juce::String &token, const juce::String &relativeFolderPath,
      std::function<void(bool success, juce::String errorMsg)> callback);

  void
  deleteFile(const juce::String &token, const juce::String &cloudKey,
             std::function<void(bool success, juce::String errorMsg)> callback);

  void deleteFiles(
      const juce::String &token, const juce::StringArray &cloudKeys,
      std::function<void(bool success, juce::String errorMsg)> callback);

  void deleteFolder(
      const juce::String &token, const juce::String &folderPath,
      std::function<void(bool success, juce::String errorMsg)> callback);

  // ==============================================================================
  // UPLOAD
  // ==============================================================================
  // Upload simples para raiz ou pasta específica
  void
  uploadFile(const juce::String &token, const juce::File &file,
             std::function<void(bool success, juce::String errorMsg)> callback);

  void
  uploadFile(const juce::String &token, const juce::File &file,
             const juce::String &targetFolder,
             std::function<void(bool success, juce::String errorMsg)> callback);

  // Upload recursivo de pasta
  void
  uploadFolder(const juce::String &token, const juce::File &folder,
               std::function<void(const FolderUploadResult &result)> callback,
               std::function<void(const juce::String &currentFile, int current,
                                  int total)>
                   progressCallback = nullptr);

  // ==============================================================================
  // DOWNLOAD E STREAMING
  // ==============================================================================
  void downloadFileToPath(
      const juce::String &token, const juce::String &cloudKey,
      const juce::File &targetFile,
      std::function<void(bool success, juce::String errorMsg)> callback);

  void downloadFileRange(
      const juce::String &token, const juce::String &cloudKey,
      const juce::File &targetFile, juce::int64 startByte, juce::int64 endByte,
      std::function<void(bool success, juce::String errorMsg)> callback);

  void getFileMetadata(
      const juce::String &token, const juce::String &cloudKey,
      std::function<void(bool success, RemoteFileMeta meta)> callback);

  void generateDownloadUrl(const juce::String &token, const juce::String &key,
                           std::function<void(juce::String url)> callback);

  // ==============================================================================
  // MÉTODOS PARA O SISTEMA DE TROCA (TRADE / EXCHANGE)
  // ==============================================================================

  // Cria uma nova sala
  void createTradeRoom(const juce::String &token,
                       std::function<void(bool success, juce::String roomId,
                                          juce::String errorMsg)>
                           callback);

  // Entra em uma sala existente
  void joinTradeRoom(
      const juce::String &token, const juce::String &roomId,
      std::function<void(bool success, juce::String errorMsg)> callback);

  // Obtém status da sala (Polling)
  void getTradeStatus(
      const juce::String &token, const juce::String &roomId,
      std::function<void(bool success, TradeStatus status)> callback);

  // Lista arquivos enviados pelo parceiro
  void getTradeFiles(
      const juce::String &token, const juce::String &roomId,
      std::function<void(bool success, juce::StringArray files)> callback);

  // Upload de arquivo para a sala (Bucket temporário da troca) - USADO PELO
  // DRAG & DROP DO PC
  void uploadTradeFile(const juce::String &token, const juce::String &roomId,
                       const juce::File &file,
                       std::function<void(bool success)> callback,
                       const juce::String &remotePrefix = "");

  // Atualiza status do participante (ex: "uploading" -> "ready")
  void updateParticipantStatus(const juce::String &token,
                               const juce::String &roomId,
                               const juce::String &folderName,
                               const juce::String &status,
                               juce::int64 folderSize,
                               std::function<void(bool success)> callback);

  void addCloudFilesToTrade(
      const juce::String &token, const juce::String &roomId,
      const juce::StringArray &fileKeys, const juce::String &folderName,
      juce::int64 folderSize,
      std::function<void(bool success, juce::String errorMsg)> callback);
  // Atualiza a sessão do usuário (Cota e Token)
  void refreshSession(const juce::String &currentToken,
                      std::function<void(bool success, juce::String newToken,
                                         UserInfo updatedInfo)>
                          callback);
  // --- ATUALIZADO: Confirma a troca enviando lista de arquivos aceitos (Filtro
  // de Quota) ---
  void confirmTrade(const juce::String &token, const juce::String &roomId,
                    const juce::StringArray &acceptedFiles, // Novo parâmetro
                    std::function<void(bool success)> callback);

  // --- UPDATE SYSTEM ---
  // Checks if a new version is available.
  // callback(true, "https://download.url", "2.0.0") if update exists.
  void checkPluginUpdates(
      const juce::String &currentVersion,
      std::function<void(bool updateAvailable, juce::String downloadUrl,
                         juce::String newVersion, juce::String successUrl)>
          callback);

  // Envia alerta de segurança (ex: OBS detectado)
  void sendSecurityAlert(const juce::String &token, const juce::String &roomId,
                         const juce::String &threat);

  // Deleta a sala/sai
  void deleteTradeRoom(const juce::String &token, const juce::String &roomId);

  // Obtém URL temporária para streaming de preview na sala
  void getTradeStreamUrl(const juce::String &token, const juce::String &roomId,
                         const juce::String &fileName,
                         std::function<void(juce::String url)> callback);

  // ==============================================================================
  // UTILITÁRIOS
  // ==============================================================================
  static juce::StringArray getBlockedExtensions();
  static BlockedReason checkIfFileIsBlocked(const juce::File &file);
  static bool isFileAllowed(const juce::File &file);
  static FileType detectFileType(const juce::File &file);
  static bool isFileTypeAllowed(FileType type);
  static juce::String getFileTypeDescription(FileType type);
  static juce::String getBlockedReasonDescription(BlockedReason reason);

private:
  juce::String apiBaseUrl;

  void collectFilesRecursively(const juce::File &folder,
                               juce::Array<juce::File> &files);
  static BlockedReason detectBlockedTypeByMagicNumbers(const juce::File &file);
  static FileType detectFileTypeByMagicNumbers(const juce::File &file);
};

/* --- END OF FILE CloudflareAPI.h --- */