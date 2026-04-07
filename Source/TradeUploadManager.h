/* --- TradeUploadManager.h --- */

#pragma once

#include "TradeUploadJob.h"
#include <JuceHeader.h>
#include <atomic>

// Manages the upload queue using a ThreadPool
// Acts as ChangeListener for individual UploadJobs
// Acts as ChangeBroadcaster to notify TradeComponent of queue changes
class TradeUploadManager : public juce::ChangeBroadcaster,
                           public juce::ChangeListener {
public:
  TradeUploadManager(int maxConcurrentUploads = 2)
      : pool(maxConcurrentUploads), nextJobId(0) {}

  ~TradeUploadManager() override {
    // Stop all jobs and clean up
    // stopAllThreads is removed in JUCE 7/8. Destructor handles it or
    // removeAllJobs.
    pool.removeAllJobs(true, 5000);

    // Remove listeners from remaining jobs
    for (auto *job : activeJobs)
      job->removeChangeListener(this);
    activeJobs.clear();
  }

  void addFileToQueue(CloudflareAPI &api, const juce::String &authToken,
                      const juce::String &roomId, const juce::File &file,
                      const juce::String &folderName) {
    // Create new upload job
    auto *newJob = new TradeUploadJob(api, authToken, roomId, file, folderName,
                                      nextJobId++);
    newJob->addChangeListener(this); // Listen for completion

    // Add to thread pool (pool takes ownership)
    pool.addJob(newJob, true);

    // Track active jobs
    {
      juce::ScopedLock lock(activeJobsLock);
      activeJobs.add(newJob);
    }

    DBG("File added to upload queue: "
        << file.getFileName() << ", Total active: " << activeJobs.size());

    // Notify TradeComponent that queue changed
    sendChangeMessage();
  }

  // Called when an UploadJob finishes (success or failure)
  void changeListenerCallback(juce::ChangeBroadcaster *source) override {
    if (auto *job = dynamic_cast<TradeUploadJob *>(source)) {
      DBG("UploadJob finished: " << job->getFile().getFileName()
                                 << ", Status: " << (int)job->getStatus());

      // Remove from active jobs list
      {
        juce::ScopedLock lock(activeJobsLock);
        activeJobs.removeFirstMatchingValue(job); // Correct JUCE API
      }

      // Notify TradeComponent that a job completed
      sendChangeMessage();
    }
  }

  // Query methods for UI
  int getNumActiveUploads() const { return pool.getNumJobs(); }

  const juce::Array<TradeUploadJob *> &getActiveJobs() const {
    return activeJobs;
  }

  bool isUploading() const { return pool.getNumJobs() > 0; }

  // Get total size of files in queue
  juce::int64 getTotalQueueSize() const {
    juce::ScopedLock lock(activeJobsLock);
    juce::int64 total = 0;
    for (auto *job : activeJobs) {
      total += job->getFile().getSize();
    }
    return total;
  }

private:
  juce::ThreadPool pool;
  std::atomic<int> nextJobId;
  juce::Array<TradeUploadJob *> activeJobs;
  mutable juce::CriticalSection activeJobsLock;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TradeUploadManager)
};
