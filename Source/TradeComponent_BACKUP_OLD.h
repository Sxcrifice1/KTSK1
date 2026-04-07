/* --- START OF FILE TradeComponent.h --- */

#pragma once

#include "AudioPlayerComponent.h"
#include "CloudflareAPI.h"
#include "SecurityMonitor.h"
#include <JuceHeader.h>
#include <map>
#include <vector>

// Certifique-se de que o módulo 'juce_gui_extra' está habilitado no Projucer!
#include <juce_gui_extra/juce_gui_extra.h>

class TradeComponent : public juce::Component,
                       public juce::Timer,
                       public juce::ChangeListener,
                       public juce::FileDragAndDropTarget {
public:
  TradeComponent(CloudflareAPI &api, juce::AudioDeviceManager &dm,
                 const juce::String &token);
  ~TradeComponent() override;

  void paint(juce::Graphics &g) override;
  void resized() override;
  void timerCallback() override;

  // FileDragAndDropTarget
  bool isInterestedInFileDrag(const juce::StringArray &files) override;
  void filesDropped(const juce::StringArray &files, int x, int y) override;

  // ChangeListener (para AudioThumbnail)
  void changeListenerCallback(juce::ChangeBroadcaster *source) override;

  void setRoomData(const juce::String &roomId, bool isHost,
                   const juce::String &partnerName);

  // Callbacks para navegação
  std::function<void()> onBack;
  std::function<void(const juce::String &)> onTradeCompleted;

private:
  CloudflareAPI &api;
  juce::AudioDeviceManager &audioDeviceManager;
  juce::String authToken;

  juce::LookAndFeel_V4 customLookAndFeel;

  enum State { Lobby, InRoom, Trading, Completed };
  State currentState = Lobby;

  juce::String currentRoomId;
  bool isHost = false;

  // --- VARIÁVEIS DE SEGURANÇA ---
  bool isAudioMutedBySecurity = false;
  bool isSecurityLocked = false;
  bool hasUserTrustedSafeShare = false;

  // Dados do Usuário
  juce::String myRealName;
  juce::Image myAvatarImage;
  juce::String partnerRealName;
  juce::Image partnerAvatarImage;
  juce::String partnerPhotoUrl;

  juce::int64 myFolderSizeBytes = 0;
  juce::int64 partnerFolderSizeBytes = 0;
  juce::String currentTradeFolderName;

  juce::File secureLocalTempFolder;
  juce::Image backgroundImage;
  juce::Image tradeBackgroundImage;

  std::unique_ptr<AudioPlayerComponent> audioPlayer;
  int currentlyPlayingIndex = -1;
  bool isCurrentlyPlaying = false;
  bool isPlayingPartnerFile = false;

  // --- Waveforms ---
  juce::AudioFormatManager waveformFormatManager;
  std::unique_ptr<juce::AudioThumbnailCache> waveformThumbnailCache;
  std::vector<std::unique_ptr<juce::AudioThumbnail>> myFileThumbnails;
  std::vector<std::unique_ptr<juce::AudioThumbnail>> partnerFileThumbnails;

  juce::Slider headerVolumeKnob;
  juce::Label dbDisplayLabel;

  // --- UI ELEMENTS ---
  juce::Label welcomeLabel, subtitleLabel, createTitleLabel, createDescLabel,
      proPlanLabel;

  juce::TextButton createBtn{"Criar Sala"};
  juce::Label joinTitleLabel, joinDescLabel;
  juce::TextEditor codeEditor;
  juce::TextButton joinBtn{"Entrar"};
  juce::TextButton backBtn{"< Voltar"};
  juce::Label roomCodeLabel;
  juce::TextButton copyCodeBtn{"Copiar"};

  juce::Label myNameLabel, myOfferTitleLabel;

  juce::TextButton uploadFolderBtn;
  juce::TextButton addFilesBtn{"+"};
  juce::TextButton removeFilesBtn{"-"};

  juce::ListBox myFilesList;
  juce::StringArray myFileNames;
  juce::StringArray myFullPaths;

  // Stats Eu
  juce::Label myStatsFolderSizeLabel, myStatsFolderSizeValue;
  juce::Label myStatsStatusLabel, myStatsStatusValue;
  juce::Label myStatsStorageLabel, myStatsStorageValue;

  // Stats Parceiro
  juce::Label partnerNameLabel, partnerOfferTitleLabel, partnerWaitingLabel;
  juce::ListBox partnerFilesList;
  juce::StringArray partnerFileNames;

  // --- CONTROLE DE SELEÇÃO E COTA ---
  std::vector<bool> partnerFileSelections;
  std::vector<bool> myFileSelections;
  void updateQuotaVisuals();
  void removeSelectedUserFiles();
  void updateStorageStats();

  juce::Label partnerStatsFolderSizeLabel, partnerStatsFolderSizeValue;
  juce::Label partnerStatsStatusLabel, partnerStatsStatusValue;
  juce::Label partnerStatsSecureLabel, partnerStatsSecureValue;

  juce::TextButton confirmBtn;
  juce::Label statusLabel;
  juce::Label connectionStatusLabel;

  // Nuvem
  juce::StringArray selectedCloudKeys;
  bool isUsingCloudFiles = false;
  void linkCloudFilesToTrade();

  // Local (Drag & Drop do PC) - OLD VARIABLES
  juce::StringArray uploadQueuePaths;
  int uploadCurrentIndex = 0;
  bool isUploadingLocalFiles = false;
  void uploadNextLocalFile(); // Old recursive function

  // --- Helpers Gráficos ---
  juce::String formatBytes(juce::int64 bytes);
  void drawGlassPanel(juce::Graphics &g, juce::Rectangle<int> bounds,
                      bool isEmpty);
  void setupStatLabel(juce::Label &title, juce::Label &val, juce::String tText,
                      juce::String vText, juce::Colour valColor);
  void drawAvatarCircle(juce::Graphics &g, const juce::Rectangle<int> &area,
                        const juce::Image &img,
                        const juce::String &nameFallback);
  void downloadAvatar(const juce::String &url, bool isPartner);

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TradeComponent)
};
