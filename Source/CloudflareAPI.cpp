/* --- START OF FILE CloudflareAPI.cpp --- */

#include "CloudflareAPI.h"

CloudflareAPI::CloudflareAPI() { apiBaseUrl = "https://api.clydes.com.br/api"; }

// ==============================================================================
// AUTENTICAÇÃO
// ==============================================================================

void CloudflareAPI::login(
    const juce::String &email, const juce::String &password,
    std::function<void(bool success, juce::String token, juce::String errorMsg)>
        callback) {
  juce::String endpoint = apiBaseUrl + "/auth/login";
  juce::DynamicObject::Ptr payloadObj = new juce::DynamicObject();
  payloadObj->setProperty("email", email);
  payloadObj->setProperty("password", password);
  juce::String payloadJson = juce::JSON::toString(juce::var(payloadObj.get()));

  juce::Thread::launch([endpoint, payloadJson, callback]() {
    juce::URL url(endpoint);
    juce::URL::InputStreamOptions options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(30000)
            .withNumRedirectsToFollow(5)
            .withExtraHeaders("Content-Type: application/json\r\n")
            .withHttpRequestCmd("POST");

    int statusCode = 0;
    juce::String responseText;

    if (auto stream =
            url.withPOSTData(payloadJson)
                .createInputStream(options.withStatusCode(&statusCode))) {
      responseText = stream->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([callback, statusCode, responseText]() {
      if (statusCode == 200 || statusCode == 201) {
        auto json = juce::JSON::parse(responseText);
        if (json.getDynamicObject() != nullptr &&
            json.getDynamicObject()->hasProperty("token")) {
          callback(true, json["token"].toString(), "");
          return;
        }
      }

      juce::String errorMsg = "Erro desconhecido";
      if (responseText.isNotEmpty()) {
        auto json = juce::JSON::parse(responseText);
        if (auto *obj = json.getDynamicObject()) {
          if (obj->hasProperty("message"))
            errorMsg = obj->getProperty("message").toString();
          else if (obj->hasProperty("error"))
            errorMsg = obj->getProperty("error").toString();
        }
      } else if (statusCode == 0)
        errorMsg = "Sem resposta do servidor";
      else if (statusCode == 401)
        errorMsg = "Email ou senha incorretos";
      else if (statusCode >= 500)
        errorMsg = "Erro no servidor (" + juce::String(statusCode) + ")";
      else
        errorMsg = "Erro HTTP: " + juce::String(statusCode);

      callback(false, "", errorMsg);
    });
  });
}

CloudflareAPI::UserInfo
CloudflareAPI::getUserInfoFromToken(const juce::String &token) {
  UserInfo info;
  auto parts = juce::StringArray::fromTokens(token, ".", "");
  if (parts.size() == 3) {
    juce::String payload = parts[1];
    while (payload.length() % 4 != 0)
      payload += "=";

    juce::MemoryOutputStream decodedStream;
    if (juce::Base64::convertFromBase64(decodedStream, payload)) {
      auto json = juce::JSON::parse(decodedStream.toString());
      if (auto *obj = json.getDynamicObject()) {
        info.uid = obj->getProperty("uid").toString();
        info.email = obj->getProperty("email").toString();
        info.displayName = obj->getProperty("displayName").toString();
        info.planId = obj->getProperty("planId").toString();

        if (obj->hasProperty("storageLimitGB"))
          info.storageLimitGB = (float)obj->getProperty("storageLimitGB");
        else
          info.storageLimitGB = 1.0f;

        if (obj->hasProperty("storageUsedGB"))
          info.storageUsedGB = (float)obj->getProperty("storageUsedGB");
        else
          info.storageUsedGB = 0.0f;

        info.photoURL = obj->getProperty("photoURL").toString();
        info.role = obj->getProperty("role").toString();
        info.isAdmin = (bool)obj->getProperty("isAdmin");
        info.planName = info.planId;
      }
    }
  }
  return info;
}

// ==============================================================================
// LISTAGEM E NAVEGAÇÃO
// ==============================================================================

void CloudflareAPI::listUserFiles(
    const juce::String &token,
    std::function<void(bool success, const juce::Array<CloudAsset> &assets,
                       juce::String errorMsg)>
        callback) {
  juce::String endpoint = apiBaseUrl + "/files/list";

  juce::Thread::launch([endpoint, token, callback]() {
    juce::URL url(endpoint);
    juce::URL::InputStreamOptions options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(30000)
            .withExtraHeaders("Authorization: Bearer " + token + "\r\n");

    int statusCode = 0;
    juce::String responseText;

    if (auto stream =
            url.createInputStream(options.withStatusCode(&statusCode))) {
      responseText = stream->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([=]() {
      if (statusCode == 200) {
        juce::Array<CloudAsset> assets;
        auto parsedJson = juce::JSON::parse(responseText);

        if (parsedJson.isObject() &&
            parsedJson.getProperty("Contents", juce::var()).isArray()) {
          for (auto &itemVar :
               *parsedJson.getProperty("Contents", juce::var()).getArray()) {
            if (auto *obj = itemVar.getDynamicObject()) {
              CloudAsset asset;
              asset.key = obj->getProperty("Key").toString();
              asset.size = (juce::int64)obj->getProperty("Size");
              assets.add(asset);
            }
          }
          callback(true, assets, "");
          return;
        }
      }
      callback(false, {},
               "Falha ao buscar arquivos. Status: " + juce::String(statusCode));
    });
  });
}

// ==============================================================================
// OPERAÇÕES DE ARQUIVO (CRUD)
// ==============================================================================

void CloudflareAPI::createFolder(
    const juce::String &token, const juce::String &relativeFolderPath,
    std::function<void(bool success, juce::String errorMsg)> callback) {
  juce::String endpoint = apiBaseUrl + "/folders/create";

  juce::String cleanPath = relativeFolderPath;
  cleanPath = cleanPath.trimCharactersAtStart("/");
  cleanPath = cleanPath.trimCharactersAtEnd("/");

  juce::DynamicObject::Ptr payloadObj = new juce::DynamicObject();
  payloadObj->setProperty("folderPath", cleanPath);
  juce::String payloadJson = juce::JSON::toString(juce::var(payloadObj.get()));

  juce::Thread::launch([endpoint, token, payloadJson, callback]() {
    juce::URL url(endpoint);
    juce::URL::InputStreamOptions options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(30000)
            .withExtraHeaders(
                "Content-Type: application/json\r\nAuthorization: Bearer " +
                token + "\r\n")
            .withHttpRequestCmd("POST");

    int statusCode = 0;
    juce::String responseText;

    if (auto stream =
            url.withPOSTData(payloadJson)
                .createInputStream(options.withStatusCode(&statusCode))) {
      responseText = stream->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([callback, statusCode, responseText]() {
      if (statusCode == 201 || statusCode == 200) {
        callback(true, "");
      } else {
        auto json = juce::JSON::parse(responseText);
        juce::String errMsg = json.hasProperty("error")
                                  ? json["error"].toString()
                                  : ("Status " + juce::String(statusCode));
        callback(false, errMsg);
      }
    });
  });
}

void CloudflareAPI::deleteFile(
    const juce::String &token, const juce::String &cloudKey,
    std::function<void(bool success, juce::String errorMsg)> callback) {
  juce::StringArray keys;
  keys.add(cloudKey);
  deleteFiles(token, keys, callback);
}

void CloudflareAPI::deleteFiles(
    const juce::String &token, const juce::StringArray &cloudKeys,
    std::function<void(bool success, juce::String errorMsg)> callback) {
  juce::String endpoint = apiBaseUrl + "/files/delete";

  juce::DynamicObject::Ptr payloadObj = new juce::DynamicObject();
  juce::Array<juce::var> keysArray;

  for (const auto &k : cloudKeys) {
    keysArray.add(k);
  }
  payloadObj->setProperty("keys", keysArray);

  juce::String payloadJson = juce::JSON::toString(juce::var(payloadObj.get()));

  juce::Thread::launch([endpoint, token, payloadJson, callback]() {
    juce::URL url(endpoint);
    juce::URL::InputStreamOptions options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(15000)
            .withExtraHeaders(
                "Content-Type: application/json\r\nAuthorization: Bearer " +
                token + "\r\n")
            .withHttpRequestCmd("POST");

    int statusCode = 0;
    juce::String result;

    if (auto stream = std::unique_ptr<juce::InputStream>(
            url.withPOSTData(payloadJson)
                .createInputStream(options.withStatusCode(&statusCode)))) {
      result = stream->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([callback, statusCode, result]() {
      if (statusCode == 200)
        callback(true, "");
      else {
        juce::String errorMsg = result;
        auto json = juce::JSON::parse(result);
        if (json.hasProperty("error"))
          errorMsg = json["error"].toString();
        callback(false, "Status " + juce::String(statusCode) + ": " + errorMsg);
      }
    });
  });
}

void CloudflareAPI::deleteFolder(
    const juce::String &token, const juce::String &folderPath,
    std::function<void(bool success, juce::String errorMsg)> callback) {
  juce::String endpoint = apiBaseUrl + "/folders/delete";

  juce::DynamicObject::Ptr payloadObj = new juce::DynamicObject();
  juce::Array<juce::var> pathsArray;
  pathsArray.add(folderPath);
  payloadObj->setProperty("folderPaths", pathsArray);

  juce::String payloadJson = juce::JSON::toString(juce::var(payloadObj.get()));

  juce::Thread::launch([endpoint, token, payloadJson, callback]() {
    juce::URL url(endpoint);
    juce::URL::InputStreamOptions options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(30000)
            .withExtraHeaders(
                "Content-Type: application/json\r\nAuthorization: Bearer " +
                token + "\r\n")
            .withHttpRequestCmd("POST");

    int statusCode = 0;
    juce::String result;

    if (auto stream = std::unique_ptr<juce::InputStream>(
            url.withPOSTData(payloadJson)
                .createInputStream(options.withStatusCode(&statusCode)))) {
      result = stream->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([callback, statusCode, result]() {
      if (statusCode == 200)
        callback(true, "");
      else {
        juce::String errorMsg = result;
        auto json = juce::JSON::parse(result);
        if (json.hasProperty("error"))
          errorMsg = json["error"].toString();
        callback(false, "Erro ao deletar pasta (" + juce::String(statusCode) +
                            "): " + errorMsg);
      }
    });
  });
}

// ==============================================================================
// UPLOADS
// ==============================================================================

void CloudflareAPI::uploadFile(
    const juce::String &token, const juce::File &file,
    std::function<void(bool success, juce::String errorMsg)> callback) {
  uploadFile(token, file, "", callback);
}

void CloudflareAPI::uploadFile(
    const juce::String &token, const juce::File &file,
    const juce::String &targetFolder,
    std::function<void(bool success, juce::String errorMsg)> callback) {
  if (!file.existsAsFile()) {
    callback(false, "Arquivo nao encontrado: " + file.getFullPathName());
    return;
  }

  if (file.getSize() > 200 * 1024 * 1024) {
    callback(false, "Arquivo muito grande (>200MB)");
    return;
  }

  juce::String endpoint = apiBaseUrl + "/files/generate-upload-url";

  juce::String filePath = file.getFileName();
  if (targetFolder.isNotEmpty()) {
    if (targetFolder.endsWith("/"))
      filePath = targetFolder + filePath;
    else
      filePath = targetFolder + "/" + filePath;
  }

  juce::String contentType = "application/octet-stream";
  juce::String ext = file.getFileExtension().toLowerCase();

  if (ext == ".wav")
    contentType = "audio/wav";
  else if (ext == ".mp3")
    contentType = "audio/mpeg";
  else if (ext == ".flac")
    contentType = "audio/flac";
  else if (ext == ".ogg")
    contentType = "audio/ogg";
  else if (ext == ".aiff" || ext == ".aif")
    contentType = "audio/aiff";

  juce::String fileToCopyPath = file.getFullPathName();

  juce::Thread::launch([this, endpoint, token, fileToCopyPath, filePath,
                        contentType, callback]() {
    juce::DynamicObject::Ptr payloadObj = new juce::DynamicObject();
    payloadObj->setProperty("filePath", filePath);
    juce::String payloadJson =
        juce::JSON::toString(juce::var(payloadObj.get()));

    juce::URL url(endpoint);
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(30000)
            .withExtraHeaders(
                "Content-Type: application/json\r\nAuthorization: Bearer " +
                token + "\r\n")
            .withHttpRequestCmd("POST");

    int statusCode = 0;
    juce::String responseText;

    if (auto stream =
            url.withPOSTData(payloadJson)
                .createInputStream(options.withStatusCode(&statusCode))) {
      responseText = stream->readEntireStreamAsString();
    }

    if (statusCode != 200) {
      juce::MessageManager::callAsync([callback, statusCode, responseText]() {
        callback(false, "Erro ao obter URL de upload (Status: " +
                            juce::String(statusCode) + ")");
      });
      return;
    }

    auto json = juce::JSON::parse(responseText);
    if (!json.getDynamicObject() ||
        !json.getDynamicObject()->hasProperty("url")) {
      juce::MessageManager::callAsync(
          [callback]() { callback(false, "Resposta invalida do servidor"); });
      return;
    }

    juce::String presignedUrl = json["url"].toString();

    juce::File fileToUpload(fileToCopyPath);
    juce::MemoryBlock fileData;

    if (!fileToUpload.loadFileAsData(fileData)) {
      juce::MessageManager::callAsync(
          [callback]() { callback(false, "Erro ao ler arquivo do disco"); });
      return;
    }

    juce::URL uploadUrl(presignedUrl);
    juce::URL urlWithBody = uploadUrl.withPOSTData(fileData);

    auto uploadOptions =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(300000)
            .withExtraHeaders("Content-Type: " + contentType + "\r\n")
            .withHttpRequestCmd("PUT");

    int uploadStatusCode = 0;
    auto uploadStream = urlWithBody.createInputStream(
        uploadOptions.withStatusCode(&uploadStatusCode));
    bool success = (uploadStatusCode >= 200 && uploadStatusCode < 300);

    juce::MessageManager::callAsync([callback, success, uploadStatusCode]() {
      if (success)
        callback(true, "");
      else
        callback(false,
                 "Erro no Upload HTTP: " + juce::String(uploadStatusCode));
    });
  });
}

void CloudflareAPI::uploadFolder(
    const juce::String &token, const juce::File &folder,
    std::function<void(const FolderUploadResult &result)> callback,
    std::function<void(const juce::String &currentFile, int current, int total)>
        progressCallback) {
  if (!folder.isDirectory()) {
    FolderUploadResult result;
    result.failedCount = 1;
    result.failedFiles.add("Nao e uma pasta valida");
    callback(result);
    return;
  }

  juce::Thread::launch([token, folder, callback, progressCallback, this]() {
    juce::Array<juce::File> allFiles;
    collectFilesRecursively(folder, allFiles);

    FolderUploadResult result;
    result.totalFiles = allFiles.size();

    if (result.totalFiles == 0) {
      juce::MessageManager::callAsync(
          [callback, result]() { callback(result); });
      return;
    }

    juce::String rootFolderPath = folder.getParentDirectory().getFullPathName();

    for (int i = 0; i < allFiles.size(); ++i) {
      const auto &file = allFiles[i];

      if (progressCallback) {
        juce::MessageManager::callAsync([progressCallback, file, i, result]() {
          progressCallback(file.getFileName(), i + 1, result.totalFiles);
        });
      }

      juce::String relPath =
          file.getParentDirectory().getFullPathName().substring(
              rootFolderPath.length());
      relPath = relPath.replace(juce::File::getSeparatorString(), "/");
      if (relPath.startsWith("/"))
        relPath = relPath.substring(1);

      std::atomic<bool> done(false);
      bool ok = false;

      uploadFile(token, file, relPath, [&](bool success, juce::String) {
        ok = success;
        done = true;
      });

      int timeout = 0;
      while (!done && timeout < 6000) {
        juce::Thread::sleep(50);
        timeout++;
      }

      if (ok)
        result.successCount++;
      else
        result.failedCount++;
    }

    juce::MessageManager::callAsync([callback, result]() { callback(result); });
  });
}

// ==============================================================================
// DOWNLOADS E STREAMING
// ==============================================================================

void CloudflareAPI::downloadFileToPath(
    const juce::String &token, const juce::String &cloudKey,
    const juce::File &targetFile,
    std::function<void(bool success, juce::String errorMsg)> callback) {
  juce::String filename = cloudKey.substring(cloudKey.lastIndexOfChar('/') + 1);

  juce::URL downloadUrl(apiBaseUrl + "/files/stream-range");
  downloadUrl = downloadUrl.withParameter("key", cloudKey)
                    .withParameter("filename", filename)
                    .withParameter("token", token);

  juce::Thread::launch([downloadUrl, targetFile, callback]() {
    int statusCode = 0;
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(60000)
            .withStatusCode(&statusCode);

    std::unique_ptr<juce::InputStream> inputStream(
        downloadUrl.createInputStream(options));

    bool success = false;
    juce::String errorMsg = "";

    if (inputStream != nullptr && statusCode == 200) {
      targetFile.getParentDirectory().createDirectory();
      std::unique_ptr<juce::FileOutputStream> outputStream(
          targetFile.createOutputStream());

      if (outputStream != nullptr && outputStream->openedOk()) {
        auto bytesWritten =
            outputStream->writeFromInputStream(*inputStream, -1);
        if (bytesWritten > 0)
          success = true;
        else
          errorMsg = "Zero bytes recebidos.";
      } else
        errorMsg = "Erro I/O disco local.";
    } else
      errorMsg = "Erro HTTP: " + juce::String(statusCode);

    if (!success && targetFile.existsAsFile())
      targetFile.deleteFile();

    juce::MessageManager::callAsync([callback, success, errorMsg]() {
      if (callback)
        callback(success, errorMsg);
    });
  });
}

void CloudflareAPI::downloadFileRange(
    const juce::String &token, const juce::String &cloudKey,
    const juce::File &targetFile, juce::int64 startByte, juce::int64 endByte,
    std::function<void(bool success, juce::String errorMsg)> callback) {
  juce::String filename = cloudKey.substring(cloudKey.lastIndexOfChar('/') + 1);

  juce::URL downloadUrl(apiBaseUrl + "/files/stream-range");
  downloadUrl = downloadUrl.withParameter("key", cloudKey)
                    .withParameter("filename", filename)
                    .withParameter("token", token);

  juce::Thread::launch([downloadUrl, targetFile, startByte, endByte,
                        callback]() {
    int statusCode = 0;
    juce::String headers;

    if (startByte > 0 || endByte > 0) {
      juce::String rangeHeader =
          "Range: bytes=" + juce::String(startByte) + "-";
      if (endByte > 0)
        rangeHeader += juce::String(endByte);
      headers += rangeHeader + "\r\n";
    }

    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(30000)
            .withStatusCode(&statusCode)
            .withExtraHeaders(headers);

    std::unique_ptr<juce::InputStream> inputStream(
        downloadUrl.createInputStream(options));

    bool success = false;
    juce::String errorMsg = "";

    if (inputStream != nullptr && (statusCode == 200 || statusCode == 206)) {
      targetFile.getParentDirectory().createDirectory();
      bool appendMode = (startByte > 0) && targetFile.existsAsFile();
      std::unique_ptr<juce::FileOutputStream> outputStream;

      if (appendMode) {
        outputStream.reset(new juce::FileOutputStream(targetFile, 256 * 1024));
        if (outputStream->openedOk())
          outputStream->setPosition(startByte);
      } else
        outputStream = targetFile.createOutputStream();

      if (outputStream != nullptr && outputStream->openedOk()) {
        auto bytesWritten =
            outputStream->writeFromInputStream(*inputStream, -1);
        if (bytesWritten > 0)
          success = true;
        else
          errorMsg = "Zero bytes recebidos.";
      } else
        errorMsg = "Erro I/O disco local.";
    } else
      errorMsg = "Erro HTTP: " + juce::String(statusCode);

    if (!success && startByte == 0 && targetFile.existsAsFile())
      targetFile.deleteFile();

    juce::MessageManager::callAsync([callback, success, errorMsg]() {
      if (callback)
        callback(success, errorMsg);
    });
  });
}

void CloudflareAPI::getFileMetadata(
    const juce::String &token, const juce::String &cloudKey,
    std::function<void(bool success, RemoteFileMeta meta)> callback) {
  RemoteFileMeta meta;
  meta.exists = true;
  if (callback)
    callback(true, meta);
}
void CloudflareAPI::generateDownloadUrl(
    const juce::String &token, const juce::String &key,
    std::function<void(juce::String)> callback) {
  juce::String endpoint = apiBaseUrl + "/files/generate-download-url";

  juce::URL url(endpoint);
  url = url.withParameter("key", key);

  juce::URL::InputStreamOptions options(
      juce::URL::ParameterHandling::inAddress);
  options.withExtraHeaders("Authorization: Bearer " + token);
  options.withConnectionTimeoutMs(10000);

  juce::Thread::launch([url, options, callback] {
    std::unique_ptr<juce::InputStream> stream = url.createInputStream(options);

    if (stream != nullptr) {
      auto result = juce::JSON::parse(stream->readEntireStreamAsString());

      if (result.hasProperty("url")) {
        juce::String downloadUrl = result["url"].toString();

        juce::MessageManager::callAsync([callback, downloadUrl] {
          if (callback)
            callback(downloadUrl);
        });
        return;
      }
    }

    juce::MessageManager::callAsync([callback] {
      if (callback)
        callback(juce::String());
    });
  });
}
// ==============================================================================
// UTILITÁRIOS E VALIDAÇÃO
// ==============================================================================

juce::StringArray CloudflareAPI::getBlockedExtensions() {
  return {".jpg", ".jpeg", ".png",  ".gif", ".bmp", ".webp", ".svg",
          ".ico", ".mp4",  ".avi",  ".mov", ".mkv", ".flv",  ".wmv",
          ".exe", ".dll",  ".bat",  ".cmd", ".sh",  ".msi",  ".dmg",
          ".pdf", ".doc",  ".docx", ".xls", ".zip", ".rar",  ".7z",
          ".js",  ".py",   ".php",  ".rb",  ".java"};
}

CloudflareAPI::BlockedReason
CloudflareAPI::detectBlockedTypeByMagicNumbers(const juce::File &file) {
  if (!file.existsAsFile())
    return BlockedReason::NotBlocked;
  juce::FileInputStream stream(file);
  if (!stream.openedOk())
    return BlockedReason::NotBlocked;

  char header[12];
  memset(header, 0, sizeof(header));
  stream.read(header, 12);

  if (header[0] == (char)0xFF && header[1] == (char)0xD8)
    return BlockedReason::Image;
  if (header[0] == (char)0x89 && memcmp(header + 1, "PNG", 3) == 0)
    return BlockedReason::Image;
  if (memcmp(header, "GIF8", 4) == 0)
    return BlockedReason::Image;
  if (header[0] == 'M' && header[1] == 'Z')
    return BlockedReason::Executable;
  if (header[0] == 'P' && header[1] == 'K')
    return BlockedReason::Archive;

  return BlockedReason::NotBlocked;
}

CloudflareAPI::BlockedReason
CloudflareAPI::checkIfFileIsBlocked(const juce::File &file) {
  juce::String ext = file.getFileExtension().toLowerCase();
  if (getBlockedExtensions().contains(ext))
    return BlockedReason::Unknown;
  return detectBlockedTypeByMagicNumbers(file);
}

bool CloudflareAPI::isFileAllowed(const juce::File &file) {
  return checkIfFileIsBlocked(file) == BlockedReason::NotBlocked;
}

CloudflareAPI::FileType
CloudflareAPI::detectFileTypeByMagicNumbers(const juce::File &file) {
  if (!file.existsAsFile())
    return FileType::Unknown;
  juce::FileInputStream stream(file);
  if (!stream.openedOk())
    return FileType::Unknown;

  char header[16];
  memset(header, 0, sizeof(header));
  stream.read(header, 16);

  if (memcmp(header, "RIFF", 4) == 0 && memcmp(header + 8, "WAVE", 4) == 0)
    return FileType::Audio;
  if (memcmp(header, "ID3", 3) == 0 ||
      (header[0] == (char)0xFF && (header[1] & 0xE0) == 0xE0))
    return FileType::Audio;
  if (memcmp(header, "fLaC", 4) == 0)
    return FileType::Audio;
  if (memcmp(header, "OggS", 4) == 0)
    return FileType::Audio;
  if (memcmp(header, "MThd", 4) == 0)
    return FileType::MIDI;

  return FileType::Unknown;
}

CloudflareAPI::FileType CloudflareAPI::detectFileType(const juce::File &file) {
  juce::String ext = file.getFileExtension().toLowerCase();
  if (ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg" ||
      ext == ".aiff")
    return FileType::Audio;
  if (ext == ".mid" || ext == ".midi")
    return FileType::MIDI;
  return detectFileTypeByMagicNumbers(file);
}

bool CloudflareAPI::isFileTypeAllowed(FileType type) {
  return type == FileType::Audio || type == FileType::MIDI ||
         type == FileType::Text;
}

juce::String CloudflareAPI::getFileTypeDescription(FileType type) {
  switch (type) {
  case FileType::Audio:
    return "Audio";
  case FileType::MIDI:
    return "MIDI";
  case FileType::Text:
    return "Texto";
  default:
    return "Arquivo Bloqueado";
  }
}

juce::String CloudflareAPI::getBlockedReasonDescription(BlockedReason reason) {
  if (reason == BlockedReason::NotBlocked)
    return "Permitido";
  return "Tipo de arquivo bloqueado por seguranca";
}

void CloudflareAPI::collectFilesRecursively(const juce::File &folder,
                                            juce::Array<juce::File> &files) {
  for (const auto &entry : juce::RangedDirectoryIterator(
           folder, true, "*", juce::File::findFilesAndDirectories)) {
    if (!entry.isDirectory() && entry.getFile().existsAsFile() &&
        !entry.getFile().getFileName().startsWith(".")) {
      files.add(entry.getFile());
    }
  }
}

// ==============================================================================
// MÉTODOS DE TRADE (EXCHANGES) - ATUALIZADOS
// ==============================================================================

void CloudflareAPI::createTradeRoom(
    const juce::String &token,
    std::function<void(bool, juce::String, juce::String)> callback) {
  juce::String endpoint = apiBaseUrl + "/exchanges/create";

  juce::Thread::launch([endpoint, token, callback]() {
    juce::URL url(endpoint);
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(15000)
            .withExtraHeaders("Authorization: Bearer " + token + "\r\n")
            .withHttpRequestCmd("POST");

    int code = 0;
    juce::String resp;

    try {
      if (auto stream = url.createInputStream(options.withStatusCode(&code))) {
        resp = stream->readEntireStreamAsString();
      }
    } catch (...) {
      code = 0;
      resp = "Exception occurred";
    }

    juce::MessageManager::callAsync([callback, code, resp, endpoint]() {
      if (code == 201) {
        auto json = juce::JSON::parse(resp);
        if (json.hasProperty("exchange") && json["exchange"].isObject() &&
            json["exchange"]["id"].toString().isNotEmpty()) {
          juce::String roomId = json["exchange"]["id"].toString();
          callback(true, roomId, "");
          return;
        }
      }

      juce::String errorMsg =
          "Erro ao criar sala (Status " + juce::String(code) + ")";
      if (!resp.isEmpty())
        errorMsg += ": " + resp;
      callback(false, "", errorMsg);
    });
  });
}

void CloudflareAPI::joinTradeRoom(
    const juce::String &token, const juce::String &roomId,
    std::function<void(bool, juce::String)> callback) {
  juce::String endpoint = apiBaseUrl + "/exchanges/" + roomId + "/join";

  juce::Thread::launch([endpoint, token, callback]() {
    juce::URL url(endpoint);
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(10000)
            .withExtraHeaders("Authorization: Bearer " + token + "\r\n")
            .withHttpRequestCmd("POST");

    int code = 0;
    juce::String resp;
    if (auto stream = url.createInputStream(options.withStatusCode(&code))) {
      resp = stream->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([callback, code, resp]() {
      if (code == 200) {
        callback(true, "");
      } else {
        auto json = juce::JSON::parse(resp);
        juce::String err = json["error"].toString();
        callback(false,
                 err.isNotEmpty() ? err : "Sala nao encontrada ou cheia");
      }
    });
  });
}

void CloudflareAPI::getTradeStatus(
    const juce::String &token, const juce::String &roomId,
    std::function<void(bool, TradeStatus)> callback) {
  juce::String endpoint = apiBaseUrl + "/exchanges";

  juce::Thread::launch([endpoint, token, roomId, callback]() {
    juce::URL url(endpoint);
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(10000)
            .withExtraHeaders("Authorization: Bearer " + token + "\r\n");

    int code = 0;
    juce::String resp;

    try {
      if (auto stream = url.createInputStream(options.withStatusCode(&code))) {
        resp = stream->readEntireStreamAsString();
      }
    } catch (...) {
      code = 0;
      resp = "";
    }

    juce::MessageManager::callAsync([callback, code, resp, roomId]() {
      if (code == 200) {
        auto json = juce::JSON::parse(resp);
        if (json.isArray()) {
          for (auto &item : *json.getArray()) {
            if (item["id"].toString() == roomId) {
              TradeStatus ts;
              ts.id = roomId;
              ts.status = item["status"].toString();

              auto creator = item["creator"];
              ts.creatorName = creator["displayName"].toString();
              ts.creatorStatus = creator["status"].toString();
              ts.creatorFolder = creator["folderName"].toString();
              ts.creatorPhotoURL = creator["photoURL"].toString();
              if (creator.hasProperty("folderSize"))
                ts.creatorFolderSize =
                    static_cast<juce::int64>(creator["folderSize"]);

              if (item.hasProperty("joiner") && !item["joiner"].isVoid()) {
                auto joiner = item["joiner"];
                ts.joinerName = joiner["displayName"].toString();
                ts.joinerStatus = joiner["status"].toString();
                ts.joinerFolder = joiner["folderName"].toString();
                ts.joinerPhotoURL = joiner["photoURL"].toString();
                if (joiner.hasProperty("folderSize"))
                  ts.joinerFolderSize =
                      static_cast<juce::int64>(joiner["folderSize"]);
              }

              callback(true, ts);
              return;
            }
          }
        }
      }
      callback(false, TradeStatus());
    });
  });
}

void CloudflareAPI::updateParticipantStatus(
    const juce::String &token, const juce::String &roomId,
    const juce::String &folderName, const juce::String &status,
    juce::int64 folderSize, std::function<void(bool)> callback) {
  juce::String endpoint =
      apiBaseUrl + "/exchanges/" + roomId + "/update-participant";

  juce::DynamicObject::Ptr p = new juce::DynamicObject();
  p->setProperty("folderName", folderName);
  p->setProperty("status", status);
  p->setProperty("folderSize", folderSize);

  juce::String body = juce::JSON::toString(juce::var(p.get()));

  juce::Thread::launch([endpoint, token, body, callback]() {
    juce::URL url(endpoint);
    int code = 0;
    url.withPOSTData(body).createInputStream(
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withExtraHeaders(
                "Content-Type: application/json\r\nAuthorization: Bearer " +
                token + "\r\n")
            .withHttpRequestCmd("POST")
            .withStatusCode(&code));
    if (callback)
      juce::MessageManager::callAsync(
          [callback, code]() { callback(code == 200); });
  });
}

void CloudflareAPI::addCloudFilesToTrade(
    const juce::String &token, const juce::String &roomId,
    const juce::StringArray &fileKeys, const juce::String &folderName,
    juce::int64 folderSize, std::function<void(bool, juce::String)> callback) {
  juce::String endpoint =
      apiBaseUrl + "/exchanges/" + roomId + "/add-cloud-files";

  juce::DynamicObject::Ptr p = new juce::DynamicObject();
  p->setProperty("folderName", folderName);
  p->setProperty("folderSize", folderSize);

  juce::Array<juce::var> keysArray;
  for (auto &k : fileKeys)
    keysArray.add(k);
  p->setProperty("fileKeys", keysArray);

  juce::String body = juce::JSON::toString(juce::var(p.get()));

  juce::Thread::launch([endpoint, token, body, callback]() {
    juce::URL url(endpoint);
    int code = 0;
    juce::String resp;

    if (auto s = url.withPOSTData(body).createInputStream(
            juce::URL::InputStreamOptions(
                juce::URL::ParameterHandling::inAddress)
                .withExtraHeaders(
                    "Content-Type: application/json\r\nAuthorization: Bearer " +
                    token + "\r\n")
                .withHttpRequestCmd("POST")
                .withStatusCode(&code))) {
      resp = s->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([callback, code, resp]() {
      if (callback) {
        if (code == 200 || code == 201) {
          callback(true, "");
        } else {
          juce::String errMsg = "Status " + juce::String(code);
          auto json = juce::JSON::parse(resp);
          if (json.hasProperty("error"))
            errMsg = json["error"].toString();
          callback(false, errMsg);
        }
      }
    });
  });
}

/* --- EM CloudflareAPI.cpp --- */

void CloudflareAPI::uploadTradeFile(
    const juce::String &token, const juce::String &roomId,
    const juce::File &file, std::function<void(bool)> callback,
    const juce::String &remotePrefix) // <--- Aqui NÃO tem = ""
{
  juce::String endpoint = apiBaseUrl + "/exchanges/generate-upload-url";
  juce::DynamicObject::Ptr p = new juce::DynamicObject();
  p->setProperty("exchangeId", roomId);

  // Lógica de prefixo para manter estrutura de pasta
  juce::String pathToSend = file.getFileName();
  if (remotePrefix.isNotEmpty()) {
    pathToSend = remotePrefix + "/" + pathToSend;
  }
  p->setProperty("filePath", pathToSend);

  juce::String jsonStr = juce::JSON::toString(juce::var(p.get()));
  juce::String filePath = file.getFullPathName();

  // Determina o tipo de conteúdo
  juce::String contentType = "application/octet-stream";
  juce::String ext = file.getFileExtension().toLowerCase();

  if (ext == ".wav")
    contentType = "audio/wav";
  else if (ext == ".mp3")
    contentType = "audio/mpeg";
  else if (ext == ".flac")
    contentType = "audio/flac";
  else if (ext == ".ogg")
    contentType = "audio/ogg";
  else if (ext == ".aiff" || ext == ".aif")
    contentType = "audio/aiff";

  // Inicia thread de upload
  juce::Thread::launch([endpoint, token, jsonStr, filePath, contentType,
                        callback]() {
    juce::URL url(endpoint);
    int code = 0;
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withExtraHeaders(
                "Content-Type: application/json\r\nAuthorization: Bearer " +
                token + "\r\n")
            .withHttpRequestCmd("POST")
            .withStatusCode(&code);

    juce::String resp;
    if (auto s = url.withPOSTData(jsonStr).createInputStream(options))
      resp = s->readEntireStreamAsString();

    if (code != 200) {
      juce::MessageManager::callAsync([callback]() { callback(false); });
      return;
    }

    auto json = juce::JSON::parse(resp);
    juce::String uploadUrl = json["url"].toString();

    juce::File f(filePath);
    juce::MemoryBlock data;
    if (!f.loadFileAsData(data)) {
      juce::MessageManager::callAsync([callback]() { callback(false); });
      return;
    }

    juce::URL putUrl(uploadUrl);

    // Corrige URL se tiver espaços
    if (!putUrl.isWellFormed()) {
      uploadUrl = uploadUrl.replace(" ", "%20");
      putUrl = juce::URL(uploadUrl);
    }

    juce::URL urlWithData = putUrl.withPOSTData(data);

    auto putOpts =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(60000)
            .withHttpRequestCmd("PUT")
            .withExtraHeaders("Content-Type: " + contentType + "\r\n");

    int putCode = 0;
    urlWithData.createInputStream(putOpts.withStatusCode(&putCode));

    juce::MessageManager::callAsync(
        [callback, putCode]() { callback(putCode >= 200 && putCode < 300); });
  });
}

void CloudflareAPI::getTradeFiles(
    const juce::String &token, const juce::String &roomId,
    std::function<void(bool, juce::StringArray)> callback) {
  juce::String endpoint = apiBaseUrl + "/exchanges/" + roomId + "/files";
  juce::Thread::launch([endpoint, token, callback]() {
    juce::URL url(endpoint);
    int code = 0;
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(10000)
            .withExtraHeaders("Authorization: Bearer " + token + "\r\n")
            .withStatusCode(&code);

    juce::String resp;
    if (auto s = url.createInputStream(options))
      resp = s->readEntireStreamAsString();

    juce::MessageManager::callAsync([callback, code, resp]() {
      juce::StringArray files;
      if (code == 200) {
        auto json = juce::JSON::parse(resp);
        if (json["files"].isArray()) {
          for (auto &f : *json["files"].getArray())
            files.add(f.toString());
        }
        callback(true, files);
      } else
        callback(false, {});
    });
  });
}

void CloudflareAPI::getTradeStreamUrl(
    const juce::String &token, const juce::String &roomId,
    const juce::String &fileName, std::function<void(juce::String)> callback) {
  juce::String endpoint = apiBaseUrl + "/exchanges/" + roomId + "/stream-url";
  juce::DynamicObject::Ptr p = new juce::DynamicObject();
  p->setProperty("fileName", fileName);
  juce::String body = juce::JSON::toString(juce::var(p.get()));

  juce::Thread::launch([endpoint, token, body, callback]() {
    juce::URL url(endpoint);
    juce::String resp;
    if (auto s = url.withPOSTData(body).createInputStream(
            juce::URL::InputStreamOptions(
                juce::URL::ParameterHandling::inAddress)
                .withExtraHeaders(
                    "Content-Type: application/json\r\nAuthorization: Bearer " +
                    token + "\r\n")
                .withHttpRequestCmd("POST"))) {
      resp = s->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([callback, resp]() {
      auto json = juce::JSON::parse(resp);
      callback(json["url"].toString());
    });
  });
}

// --- ATUALIZADO: ENVIA O BODY COM ACCEPTED FILES ---
void CloudflareAPI::confirmTrade(const juce::String &token,
                                 const juce::String &roomId,
                                 const juce::StringArray &acceptedFiles,
                                 std::function<void(bool)> callback) {
  juce::String endpoint = apiBaseUrl + "/exchanges/" + roomId + "/confirm";

  // Cria JSON com acceptedFiles se não estiver vazio
  juce::DynamicObject::Ptr p = new juce::DynamicObject();
  if (!acceptedFiles.isEmpty()) {
    juce::Array<juce::var> arr;
    for (auto &f : acceptedFiles)
      arr.add(f);
    p->setProperty("acceptedFiles", arr);
  }

  juce::String body = juce::JSON::toString(juce::var(p.get()));

  juce::Thread::launch([endpoint, token, body, callback]() {
    juce::URL url(endpoint);
    int code = 0;
    url.withPOSTData(body).createInputStream(
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withExtraHeaders(
                "Content-Type: application/json\r\nAuthorization: Bearer " +
                token + "\r\n")
            .withHttpRequestCmd("POST")
            .withStatusCode(&code));

    juce::MessageManager::callAsync(
        [callback, code]() { callback(code == 200); });
  });
}

void CloudflareAPI::sendSecurityAlert(const juce::String &token,
                                      const juce::String &roomId,
                                      const juce::String &threat) {
  juce::String endpoint =
      apiBaseUrl + "/exchanges/" + roomId + "/security-alert";
  juce::DynamicObject::Ptr p = new juce::DynamicObject();
  p->setProperty("threat", threat);
  juce::String body = juce::JSON::toString(juce::var(p.get()));

  juce::Thread::launch([endpoint, token, body]() {
    juce::URL url(endpoint);
    url.withPOSTData(body).createInputStream(
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withExtraHeaders(
                "Content-Type: application/json\r\nAuthorization: Bearer " +
                token + "\r\n")
            .withHttpRequestCmd("POST"));
  });
}

void CloudflareAPI::deleteTradeRoom(const juce::String &token,
                                    const juce::String &roomId) {
  if (roomId.isEmpty())
    return;
  juce::String endpoint = apiBaseUrl + "/exchanges/" + roomId;
  juce::Thread::launch([endpoint, token]() {
    juce::URL url(endpoint);
    url.createInputStream(
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withExtraHeaders("Authorization: Bearer " + token + "\r\n")
            .withHttpRequestCmd("DELETE"));
  });
}

void CloudflareAPI::refreshSession(
    const juce::String &currentToken,
    std::function<void(bool success, juce::String newToken,
                       UserInfo updatedInfo)>
        callback) {
  juce::String endpoint = apiBaseUrl + "/user/me";

  juce::Thread::launch([endpoint, currentToken, callback]() {
    juce::URL url(endpoint);
    int code = 0;
    juce::String resp;

    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(10000)
            .withExtraHeaders("Authorization: Bearer " + currentToken + "\r\n")
            .withStatusCode(&code);

    if (auto s = url.createInputStream(options)) {
      resp = s->readEntireStreamAsString();
    }

    juce::MessageManager::callAsync([callback, code, resp]() {
      if (code == 200) {
        auto json = juce::JSON::parse(resp);
        if (json.hasProperty("token") && json.hasProperty("user")) {
          juce::String newToken = json["token"].toString();

          UserInfo info;
          auto *obj = json["user"].getDynamicObject();
          if (obj) {
            info.uid = obj->getProperty("uid").toString();
            if (obj->hasProperty("storageLimitGB"))
              info.storageLimitGB = (float)obj->getProperty("storageLimitGB");
            if (obj->hasProperty("storageUsedGB"))
              info.storageUsedGB = (float)obj->getProperty("storageUsedGB");
          }
          if (callback)
            callback(true, newToken, info);
          return;
        }
      }
      if (callback)
        callback(false, "", UserInfo());
    });
  });
}

// ==============================================================================
// UPDATE SYSTEM
// ==============================================================================
// ==============================================================================
// UPDATE SYSTEM
// ==============================================================================
void CloudflareAPI::checkPluginUpdates(
    const juce::String &currentVersion,
    std::function<void(bool, juce::String, juce::String, juce::String)>
        callback) {
  // Executa em background para não travar a UI
  juce::Thread::launch([this, currentVersion, callback]() {
    // URL ONDE O PLUGIN VAI BUSCAR NOVIDADES
    // VOCÊ DEVE CRIAR ESSE ARQUIVO NO SEU SERVIDOR
    // Exemplo de conteúdo do JSON:
    // { "version": "2.0.0", "url": "https://clydes.com.br/plugins", "critical":
    // true }
    juce::String updateApiUrl =
        "https://pub-2c01f72bf5b243f3b3cf03c8f7a1fb85.r2.dev/"
        "kitsync_version.json?t=" +
        juce::String(juce::Time::currentTimeMillis());

    juce::URL url(updateApiUrl);
    juce::String jsonResponse;

    // Timeout curto (3s) para não ficar tentando eternamente
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(3000)
            .withResponseHeaders(nullptr)
            .withStatusCode(nullptr);

    if (auto stream = url.createInputStream(options)) {
      jsonResponse = stream->readEntireStreamAsString();
    } else {
      // Falha na conexão ou arquivo não existe -> Sem updates
      // Falha na conexão - sem updates
      if (callback)
        juce::MessageManager::callAsync(
            [callback] { callback(false, "", "", ""); });
      return;
    }

    // Parse JSON
    auto json = juce::JSON::parse(jsonResponse);
    if (json.hasProperty("version")) {
      juce::String remoteVer = json["version"].toString();

      // --- SMART FORMAT DETECTION ---
      juce::File currentFile =
          juce::File::getSpecialLocation(juce::File::currentExecutableFile);
      juce::String ext =
          currentFile.getFileExtension().toLowerCase(); // .vst3, .aax, etc.
      juce::String downloadUrl;

#if JUCE_WINDOWS
      // Prioridade: Formato Específico > URL Genérica de Windows > URL Genérica
      if (ext == ".vst3" && json.hasProperty("win_vst3"))
        downloadUrl = json["win_vst3"].toString();
      else if (ext == ".aax" && json.hasProperty("win_aax"))
        downloadUrl = json["win_aax"].toString();
      else if (ext == ".dll" && json.hasProperty("win_vst2"))
        downloadUrl = json["win_vst2"].toString();
      else if (json.hasProperty("win_url"))
        downloadUrl = json["win_url"].toString();
      else if (json.hasProperty("url"))
        downloadUrl = json["url"].toString();
#elif JUCE_MAC
      // Prioridade: Formato Específico > URL Genérica de Mac > URL Genérica
      if (ext == ".vst3" && json.hasProperty("mac_vst3"))
        downloadUrl = json["mac_vst3"].toString();
      else if (ext == ".component" && json.hasProperty("mac_au"))
        downloadUrl = json["mac_au"].toString();
      else if (ext == ".aaxplugin" && json.hasProperty("mac_aax"))
        downloadUrl =
            json["mac_aax"].toString(); // AAX no Mac é pasta .aaxplugin
      else if (ext == ".aax" && json.hasProperty("mac_aax"))
        downloadUrl = json["mac_aax"].toString();
      else if (json.hasProperty("mac_url"))
        downloadUrl = json["mac_url"].toString();
      else if (json.hasProperty("url"))
        downloadUrl = json["url"].toString();
#else
      if (json.hasProperty("url"))
        downloadUrl = json["url"].toString();
#endif

      juce::String successUrl = "";
      if (json.hasProperty("success_url"))
        successUrl = json["success_url"].toString();

      // Comparação Simples de Versão
      if (remoteVer != currentVersion && remoteVer.isNotEmpty() &&
          downloadUrl.isNotEmpty()) {
        juce::MessageManager::callAsync(
            [callback, downloadUrl, remoteVer, successUrl] {
              callback(true, downloadUrl, remoteVer, successUrl);
            });
        return;
      }
    }

    // Nada encontrado ou versão igual
    // Nada encontrado ou versão igual
    juce::MessageManager::callAsync(
        [callback] { callback(false, "", "", ""); });
  });
}
