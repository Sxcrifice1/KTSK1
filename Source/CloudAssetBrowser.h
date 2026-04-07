/* --- START OF FILE CloudAssetBrowser.h --- */

#pragma once

#include "AssetsHelper.h"
#include "CloudflareAPI.h"
#include "FlatButtonLookAndFeel.h"
#include <JuceHeader.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <vector>

// ==============================================================================
// FORWARD DECLARATIONS
// ==============================================================================
class AudioPlayerComponent;

// ==============================================================================
// ESTRUTURA DE DADOS LEVE (High Performance Strategy)
// ==============================================================================
struct FileNode {
  juce::String name;
  juce::String fullCloudKey; // Caminho completo no R2
  bool isFolder = false;
  juce::int64 fileSize = 0;

  // Estrutura de árvore
  FileNode *parent = nullptr;
  std::vector<std::unique_ptr<FileNode>> children;

  // --- MÉTODO DE ORDENAÇÃO RÁPIDA (Background Sort) ---
  void sortRecursive() {
    if (!children.empty()) {
      // Ordena: Pastas primeiro, depois arquivos (A-Z)
      std::sort(children.begin(), children.end(),
                [](const std::unique_ptr<FileNode> &a,
                   const std::unique_ptr<FileNode> &b) {
                  if (a->isFolder != b->isFolder)
                    return a->isFolder > b->isFolder;
                  return a->name.compareIgnoreCase(b->name) < 0;
                });

      // Ordena subpastas automaticamente
      for (auto &child : children) {
        if (child->isFolder)
          child->sortRecursive();
      }
    }
  }
};

// ==============================================================================
// THREAD DE PESQUISA (Background Processing)
// ==============================================================================
class FilterThread : public juce::Thread {
public:
  FilterThread(const juce::String &uid);
  ~FilterThread() override;

  // Inicia uma nova pesquisa sem travar a UI
  void triggerSearch(const juce::Array<CloudflareAPI::CloudAsset> &allAssets,
                     const juce::String &query,
                     const std::set<juce::String> &favs, bool onlyFavs);

  // Recupera o resultado de forma Thread-Safe
  std::unique_ptr<FileNode> getResultRoot();

  // Callback para avisar a UI que terminou
  std::function<void()> onSearchFinished;

private:
  void run() override;

  // Dados de entrada (Protegidos por Mutex)
  juce::Array<CloudflareAPI::CloudAsset> inputAssets;
  juce::String inputQuery;
  std::set<juce::String> inputFavorites;
  bool inputOnlyFavs;
  juce::String userUID;

  // Saída
  std::unique_ptr<FileNode> processedRoot;

  // Sincronização
  std::mutex inputMutex;
  std::mutex outputMutex;
  juce::WaitableEvent startEvent;
};

// ==============================================================================
// OVERLAY DE NOTIFICAÇÃO (INTERATIVO COM PAUSE/PLAY)
// ==============================================================================
class NotificationOverlay : public juce::Component, private juce::Timer {
public:
  NotificationOverlay();

  // Callback para notificar mudança de estado (Pause/Resume)
  std::function<void(bool isPaused)> onPauseToggle;

  void showLoading(const juce::String &msg, float progress = -1.0f);
  void updateProgress(float progress, const juce::String &msg = "");
  void showTemporaryMessage(const juce::String &msg, int durationMs = 2000);
  void hide();

  void paint(juce::Graphics &g) override;

  // Métodos de interação do mouse
  void mouseEnter(const juce::MouseEvent &e) override;
  void mouseExit(const juce::MouseEvent &e) override;
  void mouseDown(const juce::MouseEvent &e) override;

  void timerCallback() override;

  bool isPaused() const { return isPausedState; }

private:
  std::unique_ptr<juce::Drawable> loadingIcon;
  juce::String message;
  float rotationAngle = 0.0f;
  float currentProgress = -1.0f;
  bool isSpinning = false;

  // Controle de interação
  bool isHovering = false;
  bool isPausedState = false;

  // Ícones desenhados via Path
  void drawPauseIcon(juce::Graphics &g, juce::Rectangle<float> area);
  void drawPlayIcon(juce::Graphics &g, juce::Rectangle<float> area);
};

// ==============================================================================
// DIALOG DE COTA EXCEDIDA
// ==============================================================================
class QuotaExceededDialog : public juce::Component,
                            public juce::Button::Listener {
public:
  struct Item {
    juce::File file;
    juce::int64 size;
    bool isFolder;
    bool selected = true;
    juce::String displayName;
  };

  QuotaExceededDialog(
      const juce::File &rootFolder, const juce::Array<juce::File> &items,
      float currentUsedGB, float limitGB,
      std::function<void(const juce::Array<juce::File> &)> onConfirmed,
      std::function<void()> onCancelled);

  ~QuotaExceededDialog() override;

  void paint(juce::Graphics &g) override;
  void resized() override;
  void buttonClicked(juce::Button *b) override;

  // Métodos internos públicos para acesso pelos subcomponentes
  void calculateSizes();
  void updateLabels();

  // Acesso aos itens para o ItemComponent
  std::vector<Item> items;

private:
  juce::File rootFolder;
  float currentUsedGB;
  float limitGB;
  std::function<void(const juce::Array<juce::File> &)> onConfirmed;
  std::function<void()> onCancelled;

  juce::Label titleLabel;
  juce::Label infoLabel;
  juce::TextButton confirmButton;
  juce::TextButton cancelButton;

  // Lista de itens com checkbox
  class ItemComponent;
  juce::Viewport viewport;
  std::unique_ptr<juce::Component> listContainer;

  // Barra de progresso visual
  float predictedTotalGB = 0.0f;
  bool isOverLimit = false;
};

// ==============================================================================
// DIALOGO DE ATUALIZAÇÃO OBRIGATÓRIA
// ==============================================================================
class UpdateRequiredDialog : public juce::Component {
public:
  UpdateRequiredDialog(const juce::String &downloadUrl,
                       const juce::String &newVersion,
                       const juce::String &successPageUrl);
  void paint(juce::Graphics &g) override;
  void resized() override;

  juce::TextButton okButton;
  juce::String url;
  juce::String version;
  juce::String successUrl;

private:
  juce::Label titleLabel;
  juce::Label messageLabel;
  juce::Image updateImage;
};

// ==============================================================================
// CLASSE PRINCIPAL
// ==============================================================================

class AssetTreeView;
class AssetTreeItem;

// ==============================================================================
// CUSTOM SEARCH FIELD (Hover/Focus Effects)
// ==============================================================================
class CustomSearchField : public juce::TextEditor {
public:
  CustomSearchField() {
    // Transparent default background so we can draw rounded rect manually
    setColour(juce::TextEditor::backgroundColourId,
              juce::Colours::transparentBlack);
    setColour(juce::TextEditor::outlineColourId,
              juce::Colours::transparentBlack);
    setColour(juce::TextEditor::focusedOutlineColourId,
              juce::Colours::transparentBlack);
    // Force vertical centering and left alignment
    setJustification(juce::Justification::centredLeft);
    // Padding: Left=35 (pushes text right), Top/Bottom=0 (lets it center
    // vertically)
    setBorder(juce::BorderSize<int>(0, 35, 0, 10));
  }

  void paint(juce::Graphics &g) override {
    // 1. Draw Rounded Background
    auto bounds = getLocalBounds().toFloat();
    bool active = hasKeyboardFocus(true) || isMouseOver(true);

    // "Preto MUITO fraco"
    // Active 0.25, Inactive 0.05 (barely visible)
    float alpha = active ? 0.25f : 0.05f;

    g.setColour(juce::Colours::black.withAlpha(alpha));
    g.fillRoundedRectangle(bounds, 12.0f); // "mais arredondado" (radius 12)

    // 2. Draw TextEditor content (caret, text, etc.)
    // We call the base class paint, but we need to ensure it doesn't draw a
    // rect over ours. Since we set backgroundColourId to transparent, it should
    // be fine.
    juce::TextEditor::paint(g);
  }

  void updateAppearance() {
    repaint(); // Force repaint to update background alpha
  }

  void focusGained(juce::Component::FocusChangeType cause) override {
    juce::TextEditor::focusGained(cause);
    updateAppearance();
  }

  void focusLost(juce::Component::FocusChangeType cause) override {
    juce::TextEditor::focusLost(cause);
    updateAppearance();
  }

  void mouseEnter(const juce::MouseEvent &e) override {
    juce::TextEditor::mouseEnter(e);
    updateAppearance();
  }

  void mouseExit(const juce::MouseEvent &e) override {
    juce::TextEditor::mouseExit(e);
    updateAppearance();
  }
};

class CloudAssetBrowser : public juce::Component,
                          public juce::FileDragAndDropTarget,
                          private juce::Timer {
public:
  CloudAssetBrowser(CloudflareAPI &api, const juce::String &authToken,
                    juce::AudioDeviceManager &deviceManager);
  ~CloudAssetBrowser() override;
  void refreshLibrary();

  // --- NOVO CALLBACK PARA ATUALIZAR O PERFIL ---
  std::function<void(float usedGB, float limitGB)> onStorageUsageChanged;

  void paint(juce::Graphics &g) override;
  void resized() override;
  void mouseDown(const juce::MouseEvent &event) override;

  void handleItemSelected(const juce::String &assetKey);
  void handleItemRightClicked();
  void handleBackgroundRightClick();
  void updateTreeView(std::unique_ptr<FileNode> newRoot);

  void toggleFavorite(const juce::String &assetKey);
  bool isFavorite(const juce::String &assetKey);

  void createNewFolder(const juce::String &parentPath);
  void deleteSelectedItems();
  void startDragForSelectedFiles(const juce::StringArray &assetKeys,
                                 const juce::Array<juce::int64> &fileSizes);

  bool isInterestedInFileDrag(const juce::StringArray &files) override;
  void fileDragEnter(const juce::StringArray &files, int x, int y) override;
  void fileDragMove(const juce::StringArray &files, int x, int y) override;
  void fileDragExit(const juce::StringArray &files) override;
  void filesDropped(const juce::StringArray &files, int x, int y) override;

  juce::Image imgFile;
  juce::Image imgFolder;
  juce::Image imgFavActive;
  juce::Image imgFavInactive;
  std::unique_ptr<juce::Drawable> searchIcon;

private:
  void loadAssetList();

  // scheduleFilter atualizado com parâmetro silent para evitar piscar na
  // atualização um-a-um
  void scheduleFilter(bool silent = false);
  void timerCallback() override;

  // Helper para notificar o callback de storage
  void notifyStorageUpdate() {
    if (onStorageUsageChanged) {
      onStorageUsageChanged(currentUserInfo.storageUsedGB,
                            currentUserInfo.storageLimitGB);
    }
  }

  // --- NOVO: GATEKEEPER LOCAL (TRAVA DE SEGURANÇA) ---
  // Retorna true se a conta puder usar o recurso, false se bloqueada (mostra
  // alert)
  bool validateAccountActive();

  // Preview Helpers
  void runPreviewThread(const juce::String &key);
  juce::File getPreviewCacheDirectory();
  juce::File getPreviewCachedFileForKey(const juce::String &assetKey);

  // --- MÉTODOS DE UPLOAD (ATUALIZADOS) ---
  void processDroppedFiles(const juce::StringArray &filePaths,
                           const juce::String &targetFolder);
  void executeUploadQueue(const juce::Array<juce::File> &filesToUpload,
                          const juce::String &rootSourcePath,
                          const juce::String &targetCloudFolder);

  juce::int64 getFolderSizeRecursively(const juce::File &folder);
  void collectFilesForUpload(const juce::File &rootContext,
                             const juce::File &current,
                             juce::Array<juce::File> &resultList);

  // Lógica de movimentação interna
  void moveInternalFiles(const juce::StringArray &filePaths,
                         const juce::String &targetFolder);

  // UI Helpers
  void showUploadProgress(const juce::String &message, float progress = -1.0f);
  void hideUploadProgress();
  void showUploadResult(const juce::String &message);

  juce::String getCleanFileNameFromCloudKey(const juce::String &cloudKey);

  CloudflareAPI &api;
  juce::String authToken;
  juce::AudioDeviceManager &audioDeviceManager;
  juce::String currentUID;

  // Cache de informações do usuário (incluindo Storage Limit/Used e PLAN ID)
  CloudflareAPI::UserInfo currentUserInfo;

  std::unique_ptr<AssetTreeView> treeView;
  juce::Label statusLabel;
  CustomSearchField searchField;
  juce::DrawableButton showFavoritesButton;
  NotificationOverlay notificationOverlay;
  std::unique_ptr<AudioPlayerComponent> audioPlayer;
  FlatButtonLookAndFeel customLookAndFeel;

  juce::Image backgroundImage;
  bool isFavoritesMode = false;
  std::set<juce::String> favorites;
  juce::Array<CloudflareAPI::CloudAsset> rawAssetList;
  std::unique_ptr<FilterThread> filterThread;

  bool isInternalDragActive = false;
  juce::StringArray internalDragSourceKeys;
  AssetTreeItem *highlightedItem = nullptr;
  bool isDragOverRoot = false;

  // CONTROLE DE PAUSA
  std::atomic<bool> isUploadPaused{false};

  std::unique_ptr<FileNode> currentRootNode;

  std::unique_ptr<UpdateRequiredDialog> updateDialog;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CloudAssetBrowser)
};

/* --- END OF FILE CloudAssetBrowser.h --- */