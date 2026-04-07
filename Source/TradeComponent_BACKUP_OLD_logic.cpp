/*
==============================================================================
   BACKUP OF OLD UPLOAD LOGIC (TradeComponent.cpp snippets)
   This contains the recursive approach before ThreadPool refactoring.
==============================================================================
*/

void TradeComponent::filesDropped(const juce::StringArray &f, int, int) {
  // Verifica se está na sala e tem parceiro (nome do parceiro não vazio)
  if (currentState == InRoom &&
      !f.isEmpty() /*&& partnerRealName.isNotEmpty()*/) {

    // IMPORTANTE: NÃO Limpar a fila se já estiver enviando, apenas adicionar!
    if (!isUploadingLocalFiles) {
      uploadQueuePaths.clear();
    }

    // Se for o primeiro upload, define o nome da pasta com base no primeiro
    // arquivo
    juce::File firstItem(f[0]);
    if (currentTradeFolderName.isEmpty()) {
      if (firstItem.isDirectory()) {
        currentTradeFolderName = firstItem.getFileName();
      } else {
        currentTradeFolderName = firstItem.getParentDirectory().getFileName();
      }
      if (currentTradeFolderName.isEmpty())
        currentTradeFolderName = "Meus Arquivos";
    }

    // Coleta arquivos
    for (auto &path : f) {
      juce::File file(path);

      if (file.isDirectory()) {
        juce::Array<juce::File> childFiles;
        file.findChildFiles(childFiles, juce::File::findFiles, false);
        for (auto &cf : childFiles) {
          if (!cf.getFileName().startsWith(".")) {
            // Adiciona visualmente se não existir
            if (!myFullPaths.contains(cf.getFullPathName())) {
              myFileNames.add(cf.getFileName());
              myFullPaths.add(cf.getFullPathName());
              myFileSelections.push_back(false);

              // Adiciona à fila de upload
              uploadQueuePaths.add(cf.getFullPathName());
              myFolderSizeBytes += cf.getSize();
            }
          }
        }
      } else {
        if (!file.getFileName().startsWith(".")) {
          if (!myFullPaths.contains(file.getFullPathName())) {
            myFileNames.add(file.getFileName());
            myFullPaths.add(file.getFullPathName());
            myFileSelections.push_back(false);

            // Adiciona à fila de upload
            uploadQueuePaths.add(file.getFullPathName());
            myFolderSizeBytes += file.getSize();
          }
        }
      }
    }

    // Atualiza a lista visual
    myFilesList.updateContent();
    myStatsFolderSizeValue.setText(formatBytes(myFolderSizeBytes),
                                   juce::dontSendNotification);

    // Inicia o Upload se houver itens na fila
    if (uploadQueuePaths.size() > 0) {
      // FIX: Only start upload loop if NOT already running.
      if (!isUploadingLocalFiles) {
        isUploadingLocalFiles = true;
        uploadCurrentIndex = 0;

        myStatsStatusValue.setText("Enviando...", juce::dontSendNotification);
        confirmBtn.setEnabled(false);

        updateUIState();
        uploadNextLocalFile(); // START RECURSION
      } else {
        // Already uploading. The loop will see the new queue size.
        // Just update status text.
        myStatsStatusValue.setText(
            "Enviando " + juce::String(uploadCurrentIndex + 1) + "/" +
                juce::String(uploadQueuePaths.size()),
            juce::dontSendNotification);
      }
    } else {
      updateUIState();
    }
  }
}

void TradeComponent::uploadNextLocalFile() {
  // Check if finished
  if (uploadCurrentIndex >= uploadQueuePaths.size()) {
    isUploadingLocalFiles = false;
    myStatsStatusValue.setText("Pronto", juce::dontSendNotification);

    if (myFolderSizeBytes > 0) {
      api.updateParticipantStatus(authToken, currentRoomId,
                                  currentTradeFolderName, "ready",
                                  myFolderSizeBytes, [this](bool s) {
                                    // timerCallback enables button
                                  });
    }
    return;
  }

  // Get next file
  juce::File fileToUpload(uploadQueuePaths[uploadCurrentIndex]);

  // Update UI
  myStatsStatusValue.setText("Enviando " +
                                 juce::String(uploadCurrentIndex + 1) + "/" +
                                 juce::String(uploadQueuePaths.size()),
                             juce::dontSendNotification);

  // Upload
  api.uploadTradeFile(
      authToken, currentRoomId, fileToUpload,
      [this](bool success) {
        if (success) {
          uploadCurrentIndex++;
          // Recursion
          uploadNextLocalFile();
        } else {
          isUploadingLocalFiles = false;
          myStatsStatusValue.setText("Erro", juce::dontSendNotification);
          showError("Erro",
                    "Falha ao enviar: " + uploadQueuePaths[uploadCurrentIndex]);
          confirmBtn.setEnabled(true);
        }
      },
      currentTradeFolderName);
}
