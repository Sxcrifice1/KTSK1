/* --- START OF FILE TradeComponent.h --- */

#pragma once

#include "AudioPlayerComponent.h"
#include "CloudflareAPI.h"
#include "SecurityMonitor.h"
#include "TradeUploadManager.h"
#include <JuceHeader.h>
#include <map>
#include <vector>

// Certifique-se de que o módulo 'juce_gui_extra' está habilitado no Projucer!
// Se não estiver, esta inclusão pode ser inócua ou causar problemas dependendo
// do path. Mas vamos manter pois estava lá.
#include <juce_gui_extra/juce_gui_extra.h>

// ==============================================================================
// OVERLAY DE UPLOAD (Replicado de CloudAssetBrowser para evitar dependencias)
// ==============================================================================
class TradeUploadOverlay : public juce::Component, private juce::Timer {
public:
  TradeUploadOverlay();

  void showLoading(const juce::String &msg, float progress = -1.0f);
  void updateProgress(float progress, const juce::String &msg = "");
  void hide();

  void paint(juce::Graphics &g) override;
  void timerCallback() override;

private:
  std::unique_ptr<juce::Drawable> loadingIcon;
  juce::String message;
  float rotationAngle = 0.0f;
  float currentProgress = -1.0f;
  bool isSpinning = false;
};

// ==============================================================================
// CUSTOM LOOK AND FEEL
// ==============================================================================
class TradeLookAndFeel : public juce::LookAndFeel_V4 {
public:
  TradeLookAndFeel();
  void drawButtonBackground(juce::Graphics &g, juce::Button &button,
                            const juce::Colour &backgroundColour,
                            bool shouldDrawButtonAsHighlighted,
                            bool shouldDrawButtonAsDown) override;
  void drawButtonText(juce::Graphics &g, juce::TextButton &button,
                      bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;
  void drawLinearSlider(juce::Graphics &g, int x, int y, int width, int height,
                        float sliderPos, float minSliderPos, float maxSliderPos,
                        const juce::Slider::SliderStyle style,
                        juce::Slider &slider) override;
  void drawTickBox(juce::Graphics &g, juce::Component &component, float x,
                   float y, float w, float h, bool ticked, bool isEnabled,
                   bool shouldDrawButtonAsHighlighted,
                   bool shouldDrawButtonAsDown) override;
  void fillTextEditorBackground(juce::Graphics &g, int width, int height,
                                juce::TextEditor &ed) override;
  void drawTextEditorOutline(juce::Graphics &g, int width, int height,
                             juce::TextEditor &ed) override;
  void drawRotarySlider(juce::Graphics &g, int x, int y, int width, int height,
                        float sliderPos, const float rotaryStartAngle,
                        const float rotaryEndAngle,
                        juce::Slider &slider) override;
  juce::Image knobImage;
  juce::Image backBtnImage;
  int getDefaultScrollbarWidth() override;
  void drawScrollbar(juce::Graphics &g, juce::ScrollBar &scrollbar, int x,
                     int y, int width, int height, bool isScrollbarVertical,
                     int thumbStartPosition, int thumbSize,
                     bool isMouseOverScrollbar,
                     bool isMouseDownOnScrollbar) override;
};

// ==============================================================================
// MODELO DA LISTA SIMPLES (ATUALIZADO PARA CHECKBOXES)
// ==============================================================================
class TradeFileListModel : public juce::ListBoxModel {
public:
  TradeFileListModel(
      juce::StringArray &data, std::function<void(int)> onPlayClick,
      std::function<bool(int)> isPlayingCallback,
      std::function<juce::AudioThumbnail *(int)> getThumbnailCallback,
      std::function<bool(int)> isSelectedCallback = nullptr,
      std::function<void(int)> onToggleCallback = nullptr);

  int getNumRows() override;
  void paintListBoxItem(int row, juce::Graphics &g, int w, int h,
                        bool selected) override;
  void listBoxItemClicked(int row, const juce::MouseEvent &e) override;

private:
  juce::StringArray &listData;
  std::function<void(int)> playCallback;
  std::function<bool(int)> isPlayingCallback;
  std::function<juce::AudioThumbnail *(int)> getThumbnailCallback;

  // Novos callbacks para seleção
  std::function<bool(int)> isSelectedCallback;
  std::function<void(int)> onToggleCallback;
};

// ==============================================================================
// CLASSE PRINCIPAL DO COMPONENTE
// ==============================================================================
class TradeComponent : public juce::Component,
                       public juce::Timer,
                       public juce::ChangeListener {
public:
  std::function<void()> onTradeCompleted;
  std::function<void()> onLibraryUpdated;
  TradeComponent(CloudflareAPI &api, juce::AudioDeviceManager &dm,
                 const juce::String &authToken);
  ~TradeComponent() override;

  void paint(juce::Graphics &g) override;
  void resized() override;
  void visibilityChanged() override;

private:
  TradeLookAndFeel customLookAndFeel;
  CloudflareAPI &api;
  juce::String authToken;
  juce::AudioDeviceManager &audioDeviceManager;
  SecurityMonitor securityMonitor;

  enum State { Lobby, InRoom, Locked };
  State currentState = Lobby;

  juce::String currentRoomId;
  bool isHost = false;
  CloudflareAPI::TradeStatus tradeStatus;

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
  juce::String
      currentTradeFolderName; // Helper para manter nome original da pasta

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
  juce::Label dbDisplayLabel; // RENOMEADO para evitar conflitos de cache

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
  // Botões de controle (+ e -)
  juce::TextButton addFilesBtn{"+"};
  juce::TextButton removeFilesBtn{"-"};

  juce::ListBox myFilesList;
  juce::StringArray myFileNames;
  juce::StringArray myFullPaths;

  // Stats Eu
  juce::Label myStatsFolderSizeLabel, myStatsFolderSizeValue;
  juce::Label myStatsStatusLabel, myStatsStatusValue;
  juce::Label myStatsStorageLabel, myStatsStorageValue;

  // Overlay de Upload
  TradeUploadOverlay uploadOverlay;
  int totalFilesBatch = 0; // Para rastrear "3 de 5"

  // Stats Parceiro
  juce::Label partnerNameLabel, partnerOfferTitleLabel, partnerWaitingLabel;
  juce::ListBox partnerFilesList;
  juce::StringArray partnerFileNames;

  // --- CONTROLE DE SELEÇÃO E COTA ---
  std::vector<bool> partnerFileSelections;
  std::vector<bool> myFileSelections; // Seleção do usuário local
  void updateQuotaVisuals();
  void removeSelectedUserFiles(); // Helper para remover arquivos
  void updateStorageStats();      // Helper para verificar limite
  // ---------------------------------

  juce::Label partnerStatsFolderSizeLabel, partnerStatsFolderSizeValue;
  juce::Label partnerStatsStatusLabel, partnerStatsStatusValue;
  juce::Label partnerStatsSecureLabel, partnerStatsSecureValue;

  juce::TextButton confirmBtn;
  juce::Label statusLabel;
  juce::Label connectionStatusLabel;

  // ==============================================================================
  // DIALOG: SELETOR DE KITS DA NUVEM
  // ==============================================================================
  class CloudKitSelectorDialog : public juce::Component {
  public:
    CloudKitSelectorDialog(
        CloudflareAPI &api, const juce::String &token,
        std::function<void(const juce::StringArray &, juce::int64)> onConfirmed,
        std::function<void()> onCancelled);
    ~CloudKitSelectorDialog() override;

    void paint(juce::Graphics &g) override;
    void resized() override;

    juce::Image folderIcon;
    juce::Image bgImage; // Background image
    juce::Path folderPath;

    struct Node {
      juce::String name;
      juce::String fullPath;
      bool isFolder = false;
      juce::int64 size = 0;
      Node *parent = nullptr;
      juce::OwnedArray<Node> children;
      bool isSelected = false;

      void sortRecursive();
      void setSelectRecursive(bool select);
      void collectSelected(juce::StringArray &keys, juce::int64 &totalSize);
    };

    class KitItem : public juce::TreeViewItem {
    public:
      KitItem(Node *n, CloudKitSelectorDialog &o) : node(n), owner(o) {}
      bool mightContainSubItems() override {
        return node->isFolder && !node->children.isEmpty();
      }
      void itemOpennessChanged(bool isNowOpen) override;
      void paintItem(juce::Graphics &g, int w, int h) override;
      void itemClicked(const juce::MouseEvent &e) override;
      Node *node;
      CloudKitSelectorDialog &owner;
    };

  private:
    CloudflareAPI &api;
    juce::String authToken;
    std::function<void(const juce::StringArray &, juce::int64)> onConfirmed;
    std::function<void()> onCancelled;

    juce::Label titleLabel;
    juce::TextButton selectBtn;
    juce::TextButton cancelBtn;
    juce::Label statusLabel;

    juce::TreeView tree;
    std::unique_ptr<Node> rootNode;

    void loadFiles();
    void buildTree(const juce::Array<CloudflareAPI::CloudAsset> &assets);
  };

  // ==============================================================================
  // DIALOG: COTA DE RECEBIMENTO
  // ==============================================================================
  class ReceiveQuotaDialog : public juce::Component {
  public:
    struct PartnerItem {
      juce::String path;
      bool selected = true;
    };

    ReceiveQuotaDialog(
        const juce::StringArray &partnerFiles, float partnerTotalSizeMB,
        float userAvailableMB,
        std::function<void(const juce::StringArray &)> onConfirmed,
        std::function<void()> onCancelled);

    void paint(juce::Graphics &g) override;
    void resized() override;
    void calculate();

  private:
    std::vector<PartnerItem> items;
    float totalSizeMB;
    float limitMB;
    float estimatedSizePerFile;

    juce::Label titleLabel, infoLabel, usageLabel;
    juce::TextButton confirmBtn;
    juce::TextButton cancelBtn;
    juce::Viewport viewport;
    std::unique_ptr<juce::Component> listContainer;

    std::function<void(const juce::StringArray &)> onConfirmed;
    std::function<void()> onCancelled;
    bool isOverLimit = false;

    class ItemComp;
  };

  // ==============================================================================
  // OVERLAYS
  // ==============================================================================

  class SecurityBlockOverlay : public juce::Component {
  public:
    SecurityBlockOverlay();
    void paint(juce::Graphics &g) override;
    void setCustomImage(const juce::Image &img);
    juce::String appName;

  private:
    juce::Path iconPath;
    juce::Image customImage;
  };

  class SecurityWarningOverlay : public juce::Component {
  public:
    SecurityWarningOverlay();
    void paint(juce::Graphics &g) override;
    void resized() override;
    void setCustomImage(const juce::Image &img);
    juce::TextButton trustBtn;
    juce::String appName;
    bool isDiscord = false;

  private:
    juce::Path iconPath;
    juce::Image customImage;
  };

  class SuccessOverlay : public juce::Component {
  public:
    SuccessOverlay();
    std::function<void()> onOkClick;
    void paint(juce::Graphics &g) override;
    void resized() override;
    juce::TextButton okButton;
  };

  class PlanRestrictionOverlay : public juce::Component {
  public:
    PlanRestrictionOverlay();
    void paint(juce::Graphics &g) override;
    void resized() override;

    void setCustomImage(const juce::Image &img);
    juce::TextButton upgradeBtn;
    juce::TextButton closeBtn;

  private:
    juce::Image customImage;
    juce::Path lockIconPath;
  };

  class ErrorOverlay : public juce::Component {
  public:
    ErrorOverlay();
    void paint(juce::Graphics &g) override;
    void resized() override;
    void setMessage(const juce::String &title, const juce::String &msg);

    juce::TextButton okButton;

  private:
    juce::Image warningImage;
    juce::Label titleLabel;
    juce::Label messageLabel;
  };

  SecurityBlockOverlay blockOverlay;
  SecurityWarningOverlay warningOverlay;
  SuccessOverlay successOverlay;
  PlanRestrictionOverlay planRestrictionOverlay;
  ErrorOverlay errorOverlay;

  void showError(const juce::String &title, const juce::String &msg);

  // --- WEBVIEW INTEGRATION (GUI HÍBRIDA) ---
  std::unique_ptr<juce::WebBrowserComponent> webView;
  void setupWebView();
  void updateWebState(); // Envia estado atual para o JS

  // Bridge C++ <-> JS
  // Estrutura de dados para passar para o Frontend
  juce::var getTradeStateAsVar();

  // --- Helpers Lógicos ---
  std::unique_ptr<TradeFileListModel> myModel;
  std::unique_ptr<TradeFileListModel> partnerModel;

  void timerCallback() override;
  void changeListenerCallback(juce::ChangeBroadcaster *source) override;

  void createRoom();
  void joinRoom();
  // FIX: Adicionar parâmetro para evitar destruição da sala em caso de sucesso
  void leaveRoom(bool shouldDeleteRoom = true);
  void checkTradeConditions();
  void finalizeTrade(const juce::StringArray &filteredPartnerFiles);

  void refreshPartnerFiles();
  void previewPartnerFile(int index);
  void previewMyFile(int index);
  void createThumbnailsForMyFiles();
  void createThumbnailsForPartnerFiles();

  void updateUIState();

  // --- VARIÁVEIS PARA SELEÇÃO DE ARQUIVOS (NUVEM OU LOCAL) ---

  // Nuvem
  juce::StringArray selectedCloudKeys;
  bool isUsingCloudFiles = false;
  void linkCloudFilesToTrade();

  // Local (Drag & Drop do PC) - NEW: ThreadPool based
  std::unique_ptr<TradeUploadManager> uploadManager;
  void onUploadQueueChanged(); // Called when upload queue changes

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

/* --- END OF FILE TradeComponent.h --- */