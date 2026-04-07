/* --- TradeUploadJob.h --- */

#pragma once

#include "CloudflareAPI.h"
#include <JuceHeader.h>

// ThreadPoolJob for uploading a single file in the trade component
// Inherits from ChangeBroadcaster to notify TradeUploadManager when complete
class TradeUploadJob : public juce::ThreadPoolJob,
                       public juce::ChangeBroadcaster {
public:
  enum class Status { Pending, InProgress, CompletedSuccess, CompletedFailure };

  TradeUploadJob(CloudflareAPI &apiRef, const juce::String &token,
                 const juce::String &roomId, const juce::File &fileToUpload,
                 const juce::String &folderName, int id)
      : ThreadPoolJob("Uploading " + fileToUpload.getFileName()), api(apiRef),
        authToken(token), exchangeId(roomId), file(fileToUpload),
        tradeFolderName(folderName), jobId(id), currentStatus(Status::Pending) {
  }

  ~TradeUploadJob() override { removeAllChangeListeners(); }

  juce::ThreadPoolJob::JobStatus runJob() override {
    setStatus(Status::InProgress);
    DBG("Starting trade upload for: " << file.getFullPathName());

    // Use atomic bool to wait for async callback
    std::atomic<bool> uploadDone(false);
    bool uploadSuccess = false;

    // Call the API's uploadTradeFile method
    // Note: This is called from a background thread, but the callback
    // will be marshalled to the message thread by the API implementation
    api.uploadTradeFile(
        authToken, exchangeId, file,
        [&](bool success) {
          uploadSuccess = success;
          uploadDone = true;
        },
        tradeFolderName);

    // Wait for upload to complete
    while (!uploadDone) {
      if (shouldExit())
        return jobHasFinished; // Job was cancelled
      juce::Thread::sleep(10);
    }

    if (uploadSuccess) {
      DBG("Upload successful for: " << file.getFileName());
      setStatus(Status::CompletedSuccess);
    } else {
      DBG("Upload failed for: " << file.getFileName());
      setStatus(Status::CompletedFailure);
    }

    // Notify the UploadManager (ChangeListener) that this job finished
    sendChangeMessage();

    return jobHasFinished;
  }

  const juce::File &getFile() const { return file; }
  int getJobId() const { return jobId; }
  Status getStatus() const {
    juce::ScopedLock lock(statusLock);
    return currentStatus;
  }

private:
  void setStatus(Status newStatus) {
    juce::ScopedLock lock(statusLock);
    currentStatus = newStatus;
  }

  CloudflareAPI &api;
  juce::String authToken;
  juce::String exchangeId;
  juce::File file;
  juce::String tradeFolderName;
  int jobId;
  Status currentStatus;
  mutable juce::CriticalSection statusLock;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TradeUploadJob)
};
