/* --- START OF FILE CloudAssetBrowser.cpp --- */

#include "CloudAssetBrowser.h"
#include "AssetsHelper.h"
#include "AudioPlayerComponent.h"
#include "PluginProcessor.h"
#include <JuceHeader.h>
#include <algorithm>
#include <atomic>
#include <fstream>
#include <map>
#include <set>

#if defined(JUCE_WINDOWS) || defined(_WIN32)
#include <Windows.h>
#endif

// ==============================================================================
// HELPER: Limpeza rigorosa de strings
// ==============================================================================
static juce::String sanitizeStringForJUCE(const juce::String &input) {
  juce::String clean = "";
  // Adicionado '/' e caracteres seguros
  juce::String allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0"
                         "123456789 ._-()[]#@+,/";

  for (auto c : input) {
    if (allowed.contains(juce::String::charToString(c))) {
      clean += c;
    }
  }
  return clean.trim();
}

// ==============================================================================
// HELPER: Limpa nomes sujos para visualização
// ==============================================================================
static juce::String cleanPrettyName(const juce::String &text) {
  juce::String s = text;
  if (s.containsIgnoreCase("Cut") || s.containsIgnoreCase("Pitch")) {
    if (s.contains("."))
      return s.substring(0, s.lastIndexOfChar('.'));
    return s;
  }
  if (s.length() > 30 && !s.contains(" ")) {
    int cutIndex = s.indexOfIgnoreCase("Cut");
    if (cutIndex > 0)
      return s.substring(cutIndex);
    return s.substring(s.lastIndexOfChar('.') - 10);
  }
  if (s.contains(".")) {
    return s.substring(0, s.lastIndexOfChar('.'));
  }
  return s;
}

// ==============================================================================
// HELPER: Sanitização de URL para Segurança
// ==============================================================================
static bool isValidUpdateUrl(const juce::String &url) {
  if (!url.startsWithIgnoreCase("https://"))
    return false;

  juce::String lowerUrl = url.toLowerCase();
  bool hasValidExt = lowerUrl.endsWith(".vst3") || lowerUrl.endsWith(".exe") ||
                     lowerUrl.endsWith(".msi") || lowerUrl.endsWith(".zip");

  if (!hasValidExt)
    return false;

  // Bloqueia caracteres de injeção de comando
  juce::String forbidden = ";|&`$()<>\"";
  for (auto c : url) {
    if (forbidden.contains(juce::String::charToString(c)))
      return false;
  }

  return true;
}

// ==============================================================================
// IMPLEMENTAÇÃO DO QUOTA EXCEEDED DIALOG
// ==============================================================================

class QuotaExceededDialog::ItemComponent : public juce::Component {
public:
  ItemComponent(QuotaExceededDialog &owner, int index)
      : owner(owner), index(index) {
    toggleButton.setButtonText(owner.items[index].displayName);
    toggleButton.setToggleState(owner.items[index].selected,
                                juce::dontSendNotification);

    juce::String sizeStr =
        juce::File::descriptionOfSizeInBytes(owner.items[index].size);
    toggleButton.setTooltip(owner.items[index].isFolder
                                ? "Pasta: " + sizeStr
                                : "Arquivo: " + sizeStr);

    toggleButton.setColour(juce::ToggleButton::textColourId,
                           juce::Colours::white);

    toggleButton.onClick = [this]() {
      this->owner.items[this->index].selected = toggleButton.getToggleState();
      this->owner.calculateSizes();
    };
    addAndMakeVisible(toggleButton);

    sizeLabel.setText(sizeStr, juce::dontSendNotification);
    sizeLabel.setJustificationType(juce::Justification::centredRight);
    sizeLabel.setColour(juce::Label::textColourId, juce::Colours::grey);
    sizeLabel.setFont(14.0f);
    addAndMakeVisible(sizeLabel);
  }

  void resized() override {
    auto b = getLocalBounds();
    sizeLabel.setBounds(b.removeFromRight(100).reduced(5, 0));
    toggleButton.setBounds(b);
  }

private:
  QuotaExceededDialog &owner;
  int index;
  juce::ToggleButton toggleButton;
  juce::Label sizeLabel;
};

QuotaExceededDialog::QuotaExceededDialog(
    const juce::File &root, const juce::Array<juce::File> &inputItems,
    float used, float limit,
    std::function<void(const juce::Array<juce::File> &)> onConf,
    std::function<void()> onCanc)
    : rootFolder(root), currentUsedGB(used), limitGB(limit),
      onConfirmed(onConf), onCancelled(onCanc) {
  for (auto &f : inputItems) {
    Item item;
    item.file = f;
    item.displayName = f.getFileName();
    item.isFolder = f.isDirectory();

    if (item.isFolder) {
      item.size = 0;
      juce::Array<juce::File> sub;
      juce::File(f).findChildFiles(sub, juce::File::findFiles, true);
      for (auto &s : sub)
        item.size += s.getSize();
    } else {
      item.size = f.getSize();
    }

    item.selected = true;
    items.push_back(item);
  }

  setOpaque(true);

  addAndMakeVisible(titleLabel);
  titleLabel.setText("Limite Excedido", juce::dontSendNotification);
  titleLabel.setFont(juce::Font("Segoe UI", 20.0f, juce::Font::bold));
  titleLabel.setColour(juce::Label::textColourId, juce::Colours::white);

  addAndMakeVisible(infoLabel);
  infoLabel.setText(
      "Selecione quais subpastas deseja priorizar para este upload.",
      juce::dontSendNotification);
  infoLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
  infoLabel.setFont(14.0f);

  addAndMakeVisible(confirmButton);
  confirmButton.setButtonText("Fazer Upload");
  confirmButton.addListener(this);
  confirmButton.setColour(juce::TextButton::buttonColourId,
                          juce::Colour(0xff635bff));
  confirmButton.setColour(juce::TextButton::textColourOffId,
                          juce::Colours::white);

  addAndMakeVisible(cancelButton);
  cancelButton.setButtonText("Cancelar");
  cancelButton.addListener(this);
  cancelButton.setColour(juce::TextButton::buttonColourId,
                         juce::Colours::white.withAlpha(0.1f));
  cancelButton.setColour(juce::TextButton::textColourOffId,
                         juce::Colours::white);

  listContainer = std::make_unique<juce::Component>();

  int itemHeight = 40;
  int y = 0;
  for (size_t i = 0; i < items.size(); ++i) {
    auto *ic = new ItemComponent(*this, (int)i);
    listContainer->addAndMakeVisible(ic);
    ic->setBounds(10, y, 380, itemHeight);
    y += itemHeight + 5;
  }

  listContainer->setBounds(0, 0, 400, y);
  viewport.setViewedComponent(listContainer.get(), false);
  viewport.setScrollBarsShown(true, false);
  addAndMakeVisible(viewport);

  calculateSizes();
  setSize(350, 450);
}

QuotaExceededDialog::~QuotaExceededDialog() {}

void QuotaExceededDialog::calculateSizes() {
  float selectedBytes = 0;
  for (auto &i : items) {
    if (i.selected)
      selectedBytes += (float)i.size;
  }
  float selectedGB = selectedBytes / (1024.0f * 1024.0f * 1024.0f);
  predictedTotalGB = currentUsedGB + selectedGB;
  isOverLimit = predictedTotalGB > limitGB;

  updateLabels();
}

void QuotaExceededDialog::updateLabels() {
  confirmButton.setEnabled(!isOverLimit);
  confirmButton.setAlpha(isOverLimit ? 0.5f : 1.0f);

  if (isOverLimit) {
    infoLabel.setText("Limite do plano atingido! Remova itens para prosseguir.",
                      juce::dontSendNotification);
    infoLabel.setColour(juce::Label::textColourId, juce::Colour(0xffff4d4d));
  } else {
    infoLabel.setText("Limite do plano livre para upload",
                      juce::dontSendNotification);
    infoLabel.setColour(juce::Label::textColourId, juce::Colours::lightgreen);
  }
  repaint();
}

void QuotaExceededDialog::paint(juce::Graphics &g) {
  g.fillAll(juce::Colour(0xff1e2124));
  g.setColour(juce::Colours::white.withAlpha(0.1f));
  g.drawRect(getLocalBounds(), 1);

  auto b = getLocalBounds().toFloat();
  float barY = 90.0f;
  float barH = 12.0f;
  float margin = 20.0f;
  float totalW = b.getWidth() - margin * 2;

  g.setColour(juce::Colours::grey.withAlpha(0.2f));
  g.fillRoundedRectangle(margin, barY, totalW, barH, 6.0f);

  float currentRatio = juce::jlimit(
      0.0f, 1.0f, currentUsedGB / (limitGB < 0.001f ? 1.0f : limitGB));
  g.setColour(juce::Colour(0xff635bff));
  g.fillRoundedRectangle(margin, barY, totalW * currentRatio, barH, 6.0f);

  float selectedBytes = 0;
  for (auto &i : items)
    if (i.selected)
      selectedBytes += i.size;
  float selectedGB = selectedBytes / (1024.0f * 1024.0f * 1024.0f);

  float newRatio =
      juce::jlimit(0.0f, 1.0f, (currentUsedGB + selectedGB) / limitGB);
  float startX = margin + (totalW * currentRatio);
  float width = (totalW * newRatio) - (totalW * currentRatio);

  if (width > 0) {
    g.setColour(isOverLimit ? juce::Colour(0xffff4d4d)
                            : juce::Colours::lightgreen);
    juce::Path p;
    p.addRoundedRectangle(startX, barY, width, barH, 6.0f);
    g.fillPath(p);
  }

  g.setColour(juce::Colours::lightgrey);
  g.setFont(13.0f);

  // --- LÓGICA DE EXIBIÇÃO MB/GB ADAPTATIVA PARA O DIALOG ---
  juce::String statusText;
  float totalUsed = currentUsedGB + selectedGB;

  if (limitGB < 1.0f) {
    juce::String usedMB = juce::String(totalUsed * 1024.0f, 1);
    juce::String limitMB = juce::String(limitGB * 1024.0f, 0);
    statusText = "Usado: " + usedMB + " MB / Limite: " + limitMB + " MB";
  } else {
    statusText = "Usado: " + juce::String(totalUsed, 2) +
                 " GB / Limite: " + juce::String(limitGB, 1) + " GB";
  }

  g.drawText(statusText, margin, barY - 22.0f, totalW, 20.0f,
             juce::Justification::right, false);
}

void QuotaExceededDialog::resized() {
  auto b = getLocalBounds();
  titleLabel.setBounds(20, 20, b.getWidth() - 40, 30);
  infoLabel.setBounds(20, 115, b.getWidth() - 40, 20);
  viewport.setBounds(20, 145, b.getWidth() - 40, b.getHeight() - 220);
  if (listContainer)
    listContainer->setBounds(0, 0, viewport.getWidth() - 15,
                             listContainer->getHeight());
  confirmButton.setBounds(b.getWidth() - 160, b.getHeight() - 55, 140, 35);
  cancelButton.setBounds(20, b.getHeight() - 55, 100, 35);
}

void QuotaExceededDialog::buttonClicked(juce::Button *b) {
  if (b == &confirmButton) {
    juce::Array<juce::File> result;
    for (auto &i : items) {
      if (i.selected)
        result.add(i.file);
    }
    if (onConfirmed)
      onConfirmed(result);
  } else {
    if (onCancelled)
      onCancelled();
  }
}

// ==============================================================================
// NOTIFICATION OVERLAY (COM PAUSE/PLAY)
// ==============================================================================

NotificationOverlay::NotificationOverlay() {
  juce::File assetsDir = AssetsHelper::findAssetsDirectory();
  juce::File dotsFile = assetsDir.getChildFile("SVGFILES/dotsrotate.svg");
  if (dotsFile.existsAsFile())
    loadingIcon = std::unique_ptr<juce::Drawable>(
        juce::Drawable::createFromImageFile(dotsFile));
  else
    loadingIcon = nullptr;
  if (loadingIcon) {
    loadingIcon->replaceColour(juce::Colours::black, juce::Colour(0xff00d9ff));
    loadingIcon->replaceColour(juce::Colours::white, juce::Colour(0xff00d9ff));
  }
  setVisible(false);
  setAlwaysOnTop(true);
  setInterceptsMouseClicks(true, false);
}

void NotificationOverlay::showLoading(const juce::String &msg, float progress) {
  message = msg;
  currentProgress = progress;
  rotationAngle = 0.0f;
  isSpinning = true;
  isPausedState = false;
  setVisible(true);
  toFront(true);
  startTimerHz(60);
  repaint();
}

void NotificationOverlay::updateProgress(float progress,
                                         const juce::String &msg) {
  currentProgress = progress;
  if (msg.isNotEmpty())
    message = msg;
  repaint();
}

void NotificationOverlay::showTemporaryMessage(const juce::String &msg,
                                               int durationMs) {
  stopTimer();
  isSpinning = false;
  message = msg;
  currentProgress = -1.0f;
  isPausedState = false;

  setVisible(true);
  toFront(true);
  repaint();
  juce::Timer::callAfterDelay(durationMs, [this]() { hide(); });
}

void NotificationOverlay::hide() {
  stopTimer();
  setVisible(false);
}

void NotificationOverlay::drawPauseIcon(juce::Graphics &g,
                                        juce::Rectangle<float> area) {
  g.setColour(juce::Colour(0xff00d9ff));
  float w = area.getWidth();
  float h = area.getHeight();
  float barW = w * 0.25f;
  float gap = w * 0.2f;
  float x1 = area.getX() + (w - (2 * barW + gap)) / 2;
  float x2 = x1 + barW + gap;
  g.fillRect(x1, area.getY(), barW, h);
  g.fillRect(x2, area.getY(), barW, h);
}

void NotificationOverlay::drawPlayIcon(juce::Graphics &g,
                                       juce::Rectangle<float> area) {
  g.setColour(juce::Colour(0xff00d9ff));
  juce::Path p;
  p.addTriangle(area.getX(), area.getY(), area.getX(), area.getBottom(),
                area.getRight(), area.getCentreY());
  g.fillPath(p);
}

void NotificationOverlay::paint(juce::Graphics &g) {
  auto bounds = getLocalBounds().toFloat();
  g.setColour(juce::Colours::black.withAlpha(0.9f));
  g.fillRoundedRectangle(bounds, 6.0f);
  g.setColour(juce::Colour(0xff30363d));
  g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

  float iconSize = bounds.getHeight() * 0.40f;
  float margin = (bounds.getHeight() - iconSize) / 2.0f;
  if (currentProgress >= 0.0f)
    margin -= 2.0f;

  auto iconArea = juce::Rectangle<float>(bounds.getRight() - iconSize - 10.0f,
                                         margin, iconSize, iconSize);

  g.setColour(juce::Colours::white);
  g.setFont(juce::Font("Segoe UI", 14.0f, juce::Font::bold));

  auto textArea =
      bounds.withTrimmedRight(iconSize + 15.0f).reduced(10.0f, 0.0f);
  if (currentProgress >= 0.0f)
    textArea.removeFromBottom(6);

  juce::String displayMsg = message;
  if (isPausedState)
    displayMsg = "Pausado";

  g.drawText(displayMsg, textArea, juce::Justification::centredLeft, true);

  if (currentProgress >= 0.0f) {
    float barHeight = 4.0f;
    float barX = 10.0f;
    float barY = bounds.getBottom() - barHeight - 8.0f;
    g.setColour(juce::Colours::grey.withAlpha(0.3f));
    g.fillRoundedRectangle(barX, barY, bounds.getWidth() - 20.0f, barHeight,
                           2.0f);

    g.setColour(isPausedState ? juce::Colours::orange
                              : juce::Colour(0xff00d9ff));
    float fillW =
        (bounds.getWidth() - 20.0f) * juce::jlimit(0.0f, 1.0f, currentProgress);
    g.fillRoundedRectangle(barX, barY, fillW, barHeight, 2.0f);
  }

  if (isPausedState) {
    if (isHovering)
      drawPlayIcon(g, iconArea);
    else
      drawPauseIcon(g, iconArea);
  } else if (isSpinning) {
    if (isHovering) {
      drawPauseIcon(g, iconArea);
    } else if (loadingIcon) {
      g.saveState();
      auto center = iconArea.getCentre();
      g.addTransform(
          juce::AffineTransform::rotation(rotationAngle, center.x, center.y));
      loadingIcon->drawWithin(g, iconArea, juce::RectanglePlacement::centred,
                              1.0f);
      g.restoreState();
    }
  }
}

void NotificationOverlay::mouseEnter(const juce::MouseEvent &) {
  isHovering = true;
  repaint();
}

void NotificationOverlay::mouseExit(const juce::MouseEvent &) {
  isHovering = false;
  repaint();
}

void NotificationOverlay::mouseDown(const juce::MouseEvent &) {
  isPausedState = !isPausedState;
  if (onPauseToggle)
    onPauseToggle(isPausedState);
  repaint();
}

void NotificationOverlay::timerCallback() {
  if (isSpinning && !isPausedState) {
    rotationAngle += 0.15f;
    repaint();
  }
}

// ==============================================================================
// HELPER PREVIEW HEADER
// ==============================================================================
static void patchPreviewHeader(const juce::File &file) {
  if (!file.existsAsFile())
    return;
#ifdef JUCE_WINDOWS
  std::fstream stream(file.getFullPathName().toWideCharPointer(),
                      std::ios::in | std::ios::out | std::ios::binary);
#else
  std::fstream stream(file.getFullPathName().getCharPointer(),
                      std::ios::in | std::ios::out | std::ios::binary);
#endif
  if (!stream.is_open())
    return;

  char header[12];
  stream.read(header, 12);
  if (stream.gcount() != 12)
    return;
  if (memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0)
    return;

  juce::int64 fileSize = file.getSize();
  int riffSize = (int)(fileSize - 8);
  stream.seekp(4, std::ios::beg);
  stream.write(reinterpret_cast<char *>(&riffSize), 4);

  char chunkHeader[8];
  int pos = 12;
  int maxSearch = (int)juce::jmin((juce::int64)1024, fileSize);

  while (pos < maxSearch) {
    stream.seekg(pos, std::ios::beg);
    stream.read(chunkHeader, 8);
    if (stream.gcount() != 8)
      break;

    if (memcmp(chunkHeader, "data", 4) == 0) {
      int dataSize = (int)(fileSize - pos - 8);
      stream.seekp(pos + 4, std::ios::beg);
      stream.write(reinterpret_cast<char *>(&dataSize), 4);
      break;
    }
    int chunkSize = 0;
    memcpy(&chunkSize, chunkHeader + 4, 4);
    pos += 8 + chunkSize;
  }
  stream.close();
}

// ==============================================================================
// FILTER THREAD
// ==============================================================================

FilterThread::FilterThread(const juce::String &uid)
    : juce::Thread("FilterThread"), userUID(uid) {}

FilterThread::~FilterThread() {
  signalThreadShouldExit();
  startEvent.signal();
  stopThread(2000);
}

void FilterThread::triggerSearch(
    const juce::Array<CloudflareAPI::CloudAsset> &allAssets,
    const juce::String &query, const std::set<juce::String> &favs,
    bool onlyFavs) {
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    inputAssets = allAssets;
    inputQuery = query;
    inputFavorites = favs;
    inputOnlyFavs = onlyFavs;
  }
  startEvent.signal();
}

std::unique_ptr<FileNode> FilterThread::getResultRoot() {
  std::lock_guard<std::mutex> lock(outputMutex);
  return std::move(processedRoot);
}

void FilterThread::run() {
  while (!threadShouldExit()) {
    startEvent.wait();
    if (threadShouldExit())
      break;

    juce::Array<CloudflareAPI::CloudAsset> assets;
    juce::String rawQuery;
    std::set<juce::String> favs;
    bool onlyFavsMode;

    {
      std::lock_guard<std::mutex> lock(inputMutex);
      assets = inputAssets;
      rawQuery = inputQuery;
      favs = inputFavorites;
      onlyFavsMode = inputOnlyFavs;
    }

    juce::String extFilter = "";
    juce::String folderFilter = "";
    juce::String textFilter = "";

    juce::StringArray tokens;
    tokens.addTokens(rawQuery, " ", "\"");

    for (auto &t : tokens) {
      if (t.startsWith("."))
        extFilter = t;
      else if (t.startsWith("/"))
        folderFilter = t.substring(1);
      else
        textFilter += t + " ";
    }
    textFilter = textFilter.trim();

    bool hasExt = extFilter.isNotEmpty();
    bool hasFolder = folderFilter.isNotEmpty();
    bool hasText = textFilter.isNotEmpty();
    bool isSearchActive = hasExt || hasFolder || hasText;

    auto root = std::make_unique<FileNode>();
    root->name = "Root";
    root->isFolder = true;

    std::map<juce::String, FileNode *> pathCache;
    pathCache[""] = root.get();

    juce::String prefixToRemove = "users/" + userUID + "/Kits/";

    for (const auto &asset : assets) {
      if (threadShouldExit())
        return;

      // DEBUG LOGGING
      // juce::Logger::writeToLog("Asset: " + asset.key + " Prefix: " +
      // prefixToRemove);

      // STRICT FILTER: Only show items inside "users/{uid}/Kits/"
      if (!asset.key.startsWith(prefixToRemove)) {
        // juce::Logger::writeToLog("Skipping " + asset.key);
        continue;
      }

      // UX FIX: Hide "users" folder if it appears inside Kits (Ghost/Recursive
      // folder) This happens if a user accidentally uploads a 'users' folder or
      // backend bug created it.
      juce::String relativePathFullCheck =
          asset.key.substring(prefixToRemove.length());
      if (relativePathFullCheck.startsWith("users/") ||
          relativePathFullCheck == "users") {
        continue;
      }

      bool isKeepFile = asset.key.endsWith("/.keep");
      if (asset.key.contains("/.DS_Store"))
        continue;

      // STRIP PREFIX: The UI should see "Trocas/..." not
      // "users/uid/Kits/Trocas/..."
      juce::String relativePathFull =
          asset.key.substring(prefixToRemove.length());

      // If the file was exactly the prefix (unlikely for a file, maybe a folder
      // marker), skip
      if (relativePathFull.isEmpty())
        continue;

      if (onlyFavsMode) {
        bool isVisible = false;
        // Check using the full original key because favorites store the full
        // key
        if (favs.find(asset.key) != favs.end()) {
          isVisible = true;
        } else {
          juce::String tempPath = asset.key;
          while (tempPath.contains("/")) {
            tempPath = tempPath.substring(0, tempPath.lastIndexOfChar('/'));
            if (favs.find(tempPath) != favs.end() ||
                favs.find(tempPath + "/") != favs.end()) {
              isVisible = true;
              break;
            }
          }
        }
        if (!isVisible)
          continue;
      }

      juce::String rawFileName =
          asset.key.substring(asset.key.lastIndexOfChar('/') + 1);
      juce::String fileName = sanitizeStringForJUCE(rawFileName);

      if (!isKeepFile && fileName.isEmpty())
        continue;

      juce::String folderPathOnly = "";
      if (relativePathFull.contains("/"))
        folderPathOnly = relativePathFull.substring(
            0, relativePathFull.lastIndexOfChar('/'));

      bool match = true;
      if (!isKeepFile) {
        if (hasExt && !fileName.endsWithIgnoreCase(extFilter))
          match = false;
        if (match && hasFolder &&
            !folderPathOnly.containsIgnoreCase(folderFilter))
          match = false;
        if (match && hasText && !fileName.containsIgnoreCase(textFilter))
          match = false;
      } else {
        if (hasFolder && !folderPathOnly.containsIgnoreCase(folderFilter))
          match = false;
      }

      if (match) {
        if (isSearchActive && !isKeepFile) {
          auto fileNode = std::make_unique<FileNode>();
          fileNode->name = fileName;
          fileNode->fullCloudKey = asset.key;
          fileNode->isFolder = false;
          fileNode->fileSize = asset.size;
          fileNode->parent = root.get();
          root->children.push_back(std::move(fileNode));
        } else {
          juce::StringArray parts;
          parts.addTokens(relativePathFull, "/", "");

          FileNode *currentNode = root.get();
          juce::String currentPathStr = "";

          int loopEnd = isKeepFile ? parts.size() - 1 : parts.size() - 1;

          for (int i = 0; i < loopEnd; ++i) {
            juce::String partName = sanitizeStringForJUCE(parts[i]);
            if (partName.isEmpty())
              continue;

            currentPathStr += parts[i] + "/";

            auto it = pathCache.find(currentPathStr);
            if (it == pathCache.end()) {
              auto newFolder = std::make_unique<FileNode>();
              newFolder->name = partName;
              newFolder->isFolder = true;
              newFolder->fullCloudKey = prefixToRemove + currentPathStr;
              newFolder->parent = currentNode;

              FileNode *ptr = newFolder.get();
              currentNode->children.push_back(std::move(newFolder));
              pathCache[currentPathStr] = ptr;
              currentNode = ptr;
            } else {
              currentNode = it->second;
            }
          }

          if (!isKeepFile) {
            auto fileNode = std::make_unique<FileNode>();
            fileNode->name = fileName;
            fileNode->fullCloudKey = asset.key;
            fileNode->isFolder = false;
            fileNode->fileSize = asset.size;
            fileNode->parent = currentNode;
            currentNode->children.push_back(std::move(fileNode));
          }
        }
      }
    }

    if (root)
      root->sortRecursive();

    {
      std::lock_guard<std::mutex> lock(outputMutex);
      processedRoot = std::move(root);
    }

    if (onSearchFinished && !threadShouldExit())
      onSearchFinished();
  }
}

// ==============================================================================
// ASSET TREE ITEM
// ==============================================================================

class AssetTreeItem : public juce::TreeViewItem {
public:
  AssetTreeItem(CloudAssetBrowser &owner, FileNode *node)
      : browser(owner), fileNode(node) {}

  bool mightContainSubItems() override {
    return fileNode->isFolder && !fileNode->children.empty();
  }

  void itemOpennessChanged(bool isNowOpen) override {
    if (isNowOpen) {
      clearSubItems();
      for (auto &child : fileNode->children)
        addSubItem(new AssetTreeItem(browser, child.get()));
    }
  }

  void paintItem(juce::Graphics &g, int width, int height) override {
    if (isSelected()) {
      g.setColour(juce::Colour(0xff7e8789).withAlpha(0.2f));
      g.fillRoundedRectangle(4.0f, 2.0f, (float)width - 14.0f,
                             (float)height - 4.0f, 3.0f);
    }

    if (isDragOver && fileNode->isFolder) {
      g.setColour(juce::Colours::grey.withAlpha(0.3f));
      g.drawRoundedRectangle(2.0f, 2.0f, (float)width - 4.0f,
                             (float)height - 4.0f, 6.0f, 2.0f);
    }

    if (fileNode->isFolder && browser.imgFolder.isValid()) {
      g.setOpacity(1.0f);
      g.drawImage(browser.imgFolder, juce::Rectangle<float>(4, 0, 18, height),
                  juce::RectanglePlacement::centred);
      g.setOpacity(1.0f);
    }

    g.setColour(juce::Colour(0xfff0f6fc));
    g.setFont(juce::Font(14.0f));

    juce::String displayName =
        fileNode->isFolder ? fileNode->name : cleanPrettyName(fileNode->name);

    g.drawText(displayName, 32, 0, width - 70, height,
               juce::Justification::centredLeft, true);

    bool isFav = browser.isFavorite(fileNode->fullCloudKey);
    auto &iconToDraw = isFav ? browser.imgFavActive : browser.imgFavInactive;

    if (iconToDraw.isValid()) {
      g.setOpacity(1.0f);
      float iconSize = 15.0f;
      float xPos = (float)width - iconSize - 8.0f;
      g.drawImage(iconToDraw,
                  juce::Rectangle<float>(xPos,
                                         (float)(height - iconSize) / 2.0f,
                                         iconSize, iconSize),
                  juce::RectanglePlacement::centred);
    }
  }

  void itemClicked(const juce::MouseEvent &e) override {
    int rowWidth = getOwnerView()->getWidth();
    if (e.x > (rowWidth - 60)) {
      browser.toggleFavorite(fileNode->fullCloudKey);
      repaintItem();
      return;
    }

    if (e.mods.isPopupMenu()) {
      if (!isSelected())
        setSelected(true, true);
      browser.handleItemRightClicked();
      return;
    }

    if (!fileNode->isFolder) {
      browser.handleItemSelected(fileNode->fullCloudKey);
    } else {
      setOpen(!isOpen());
    }
  }

  void setDragOver(bool isOver) {
    if (isDragOver != isOver) {
      isDragOver = isOver;
      repaintItem();
    }
  }
  FileNode *getFileNode() { return fileNode; }

private:
  CloudAssetBrowser &browser;
  FileNode *fileNode;
  bool isDragOver = false;
};

// ==============================================================================
// TREE VIEW
// ==============================================================================

class AssetTreeView : public juce::TreeView,
                      public juce::FileDragAndDropTarget {
public:
  AssetTreeView(CloudAssetBrowser &owner) : ownerBrowser(owner) {
    setIndentSize(15);
    setMultiSelectEnabled(true);
  }

  bool keyPressed(const juce::KeyPress &key) override {
    // Verifica se é Delete ou Backspace
    if (key.isKeyCode(juce::KeyPress::deleteKey) ||
        key.isKeyCode(juce::KeyPress::backspaceKey)) {
      if (getNumSelectedItems() > 0) {
        ownerBrowser.deleteSelectedItems();
        return true;
      }
    }
    return juce::TreeView::keyPressed(key);
  }

  bool isInterestedInFileDrag(const juce::StringArray &files) override {
    return ownerBrowser.isInterestedInFileDrag(files);
  }
  void fileDragEnter(const juce::StringArray &files, int x, int y) override {
    juce::Point<int> p = getBounds().getPosition() + juce::Point<int>(x, y);
    ownerBrowser.fileDragEnter(files, p.x, p.y);
  }
  void fileDragMove(const juce::StringArray &files, int x, int y) override {
    juce::Point<int> p = getBounds().getPosition() + juce::Point<int>(x, y);
    ownerBrowser.fileDragMove(files, p.x, p.y);
  }
  void fileDragExit(const juce::StringArray &files) override {
    ownerBrowser.fileDragExit(files);
  }
  void filesDropped(const juce::StringArray &files, int x, int y) override {
    juce::Point<int> p = getBounds().getPosition() + juce::Point<int>(x, y);
    ownerBrowser.filesDropped(files, p.x, p.y);
  }

  void mouseDown(const juce::MouseEvent &e) override {
    if (e.mods.isPopupMenu()) {
      if (getItemAt(e.y) == nullptr) {
        ownerBrowser.handleBackgroundRightClick();
        return;
      }
    }
    juce::TreeView::mouseDown(e);
    if (getItemAt(e.y) == nullptr)
      clearSelectedItems();
  }

  class TreeDragHandle : public juce::Component {
  public:
    TreeDragHandle(CloudAssetBrowser &b, AssetTreeView *v)
        : browser(b), view(v) {
      setInterceptsMouseClicks(false, false);
    }
    void mouseDrag(const juce::MouseEvent &e) override {
      if (e.mods.isPopupMenu())
        return;
      if (!dragStarted && e.getDistanceFromDragStart() > 5) {
        int numSelected = view->getNumSelectedItems();
        if (numSelected > 0) {
          juce::StringArray keysToDrag;
          juce::Array<juce::int64> sizesToDrag;
          for (int i = 0; i < numSelected; ++i) {
            if (auto *item =
                    dynamic_cast<AssetTreeItem *>(view->getSelectedItem(i))) {
              keysToDrag.add(item->getFileNode()->fullCloudKey);
              sizesToDrag.add(item->getFileNode()->fileSize);
            }
          }
          if (keysToDrag.size() > 0) {
            dragStarted = true;
            browser.startDragForSelectedFiles(keysToDrag, sizesToDrag);
          }
        }
      }
    }
    void mouseUp(const juce::MouseEvent &) override { dragStarted = false; }

  private:
    CloudAssetBrowser &browser;
    AssetTreeView *view;
    bool dragStarted = false;
  };

  void parentHierarchyChanged() override {
    if (!dragHandle) {
      dragHandle = std::make_unique<TreeDragHandle>(ownerBrowser, this);
      addAndMakeVisible(dragHandle.get());
      addMouseListener(dragHandle.get(), true);
    }
  }
  void resized() override {
    juce::TreeView::resized();
    if (dragHandle)
      dragHandle->setBounds(getLocalBounds());
  }

private:
  CloudAssetBrowser &ownerBrowser;
  std::unique_ptr<TreeDragHandle> dragHandle;
};

// ==============================================================================
// CLOUD ASSET BROWSER CONSTRUCTOR
// ==============================================================================

CloudAssetBrowser::CloudAssetBrowser(CloudflareAPI &apiRef,
                                     const juce::String &token,
                                     juce::AudioDeviceManager &deviceManager)
    : api(apiRef), authToken(token), audioDeviceManager(deviceManager),
      showFavoritesButton("Favorites", juce::DrawableButton::ImageFitted) {
  // Load BGKITS.png from file (avoiding BinaryData heap issues)
  juce::File assetsDir;
  juce::File explicitPath = AssetsHelper::findAssetsDirectory();
  if (explicitPath.isDirectory()) {
    assetsDir = explicitPath;
  } else {
    assetsDir = juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
                    .getChildFile("KTSK1/Source/assets");
  }

  juce::File bgFile = assetsDir.getChildFile("BGKITS.png");
  if (bgFile.existsAsFile()) {
    backgroundImage = juce::ImageCache::getFromFile(bgFile);
  }

  // Pega info inicial do user
  currentUserInfo = api.getUserInfoFromToken(authToken);
  currentUID = currentUserInfo.uid;

  auto rasterize = [&](const juce::String &fileName,
                       juce::Colour col) -> juce::Image {
    juce::File assetsDir = AssetsHelper::findAssetsDirectory();
    auto svgFile = assetsDir.getChildFile(fileName);
    if (!svgFile.existsAsFile())
      return {};

    auto svg = std::unique_ptr<juce::Drawable>(
        juce::Drawable::createFromImageFile(svgFile));
    if (!svg)
      return {};

    if (col != juce::Colours::transparentBlack) {
      svg->replaceColour(juce::Colours::black, col);
      svg->replaceColour(juce::Colours::white, col);
      svg->replaceColour(juce::Colour(0xff000000), col);
    }

    juce::Image cache(juce::Image::ARGB, 20, 20, true);
    juce::Graphics g(cache);
    svg->drawWithin(g, juce::Rectangle<float>(0, 0, 20, 20),
                    juce::RectanglePlacement::centred, 1.0f);
    return cache;
  };

  imgFile = rasterize("logo.svg", juce::Colours::white);

  {
    juce::DrawablePath dp;
    juce::Path p;
    p.startNewSubPath(10, 10);
    p.lineTo(40, 10);
    p.lineTo(45, 18);
    p.lineTo(90, 18);
    p.lineTo(90, 70);
    p.lineTo(10, 70);
    p.closeSubPath();
    dp.setPath(p);
    dp.setFill(juce::Colours::white);

    juce::Image cache(juce::Image::ARGB, 20, 20, true);
    juce::Graphics g(cache);
    dp.drawWithin(g, juce::Rectangle<float>(0, 0, 20, 20),
                  juce::RectanglePlacement::centred, 1.0f);
    imgFolder = cache;
  }

  imgFavInactive = rasterize("logo.svg", juce::Colours::white.withAlpha(0.9f));
  imgFavActive =
      rasterize("logo.svg", juce::Colour(0xff00d9ff).withAlpha(0.8f));

  auto folderPngImg =
      juce::ImageCache::getFromFile(assetsDir.getChildFile("Folder.png"));
  auto dwFolder = std::make_unique<juce::DrawableImage>();
  dwFolder->setImage(folderPngImg);

  showFavoritesButton.setImages(dwFolder.get(), nullptr, nullptr, nullptr,
                                dwFolder.get());
  showFavoritesButton.setClickingTogglesState(true);
  showFavoritesButton.setTooltip("Filtrar por Favoritos / Pastas");

  // Custom background for favorite button: black with 0.1 opacity (almost
  // imperceptible) when toggled Also transparent when not toggled.
  showFavoritesButton.setColour(
      juce::DrawableButton::backgroundOnColourId,
      juce::Colours::transparentBlack.withAlpha(0.2f));
  showFavoritesButton.setColour(juce::DrawableButton::backgroundColourId,
                                juce::Colours::transparentBlack);

  // Important: Apply the LookAndFeel to get the rounded/reduced drawing logic
  showFavoritesButton.setLookAndFeel(&customLookAndFeel);

  showFavoritesButton.onClick = [this] {
    isFavoritesMode = showFavoritesButton.getToggleState();
    scheduleFilter();
  };
  addAndMakeVisible(showFavoritesButton);

  auto searchD = std::make_unique<juce::DrawablePath>();
  juce::Path pSearch;
  pSearch.addEllipse(0, 0, 14, 14);
  pSearch.startNewSubPath(11, 11);
  pSearch.lineTo(17, 17);
  searchD->setPath(pSearch);
  searchD->setStrokeFill(juce::Colours::grey);
  searchD->setStrokeThickness(2.0f);
  searchIcon = std::move(searchD);

  searchField.setTextToShowWhenEmpty("", juce::Colours::grey);
  // CustomSearchField handles background colour (transparent -> dark on focus)
  searchField.setColour(juce::TextEditor::textColourId, juce::Colours::white);
  // Fix: caretColourId identifier not found in this JUCE version/header, using
  // raw ID 0x1000207
  searchField.setColour(0x1000207, juce::Colours::white);
  searchField.setJustification(juce::Justification::centred);
  // Padding: Left=45 (pushes text Right), Right=45 (Centers caret), Bottom=2
  // (Moves text Up)
  searchField.setBorder(juce::BorderSize<int>(0, 45, 2, 45));
  searchField.onTextChange = [this] { scheduleFilter(); };
  searchField.onReturnKey = [this] { startTimer(1); };
  addAndMakeVisible(searchField);

  // --- UPDATE CHECKER ---
  // Verifica atualização silenciosamente ao iniciar
  api.checkPluginUpdates(
      "0.1.0", [this](bool updateAvailable, juce::String downloadUrl,
                      juce::String newVersion, juce::String successUrl) {
        if (updateAvailable) {
          // Use a SafePointer to ensure we don't try to access this if
          // CloudAssetBrowser is destroyed
          juce::Component::SafePointer<CloudAssetBrowser> safeThis(this);

          juce::MessageManager::callAsync([safeThis, downloadUrl, newVersion,
                                           successUrl]() {
            if (safeThis == nullptr)
              return; // Component was already destroyed

            juce::Component *topParent = safeThis->getTopLevelComponent();
            if (!topParent)
              topParent = safeThis.getComponent();

            // Create dialog and add to topParent.
            // We DO NOT use unique_ptr here because topParent takes ownership
            // of the child.
            auto *dialog =
                new UpdateRequiredDialog(downloadUrl, newVersion, successUrl);
            topParent->addChildComponent(dialog);
            dialog->setBounds(topParent->getLocalBounds());
            dialog->setVisible(true);
            dialog->toFront(true);

            // We let topParent clean it up, or if the user clicks "No", the
            // dialog deletes itself.
          });
        }
      });

  treeView = std::make_unique<AssetTreeView>(*this);
  treeView->setLookAndFeel(&customLookAndFeel);
  treeView->setColour(juce::TreeView::backgroundColourId,
                      juce::Colours::transparentBlack);

  // LINHA NOVA AQUI:
  treeView->getViewport()->getVerticalScrollBar().setColour(
      juce::ScrollBar::thumbColourId, juce::Colours::white.withAlpha(0.3f));

  treeView->setRootItemVisible(false);

  treeView->setRootItemVisible(false);
  addAndMakeVisible(treeView.get());

  addAndMakeVisible(statusLabel);
  statusLabel.setJustificationType(juce::Justification::centred);
  statusLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);

  // CONFIGURA OVERLAY
  notificationOverlay.onPauseToggle = [this](bool paused) {
    isUploadPaused = paused;
  };
  addChildComponent(notificationOverlay);

  audioPlayer = std::make_unique<AudioPlayerComponent>(audioDeviceManager);
  addAndMakeVisible(audioPlayer.get());

  filterThread = std::make_unique<FilterThread>(currentUID);
  filterThread->onSearchFinished = [this]() {
    juce::MessageManager::callAsync([this]() {
      auto result = filterThread->getResultRoot();
      updateTreeView(std::move(result));
    });
  };
  filterThread->startThread(juce::Thread::Priority::normal);

  loadAssetList();
}

CloudAssetBrowser::~CloudAssetBrowser() {
  // 1. Oculta os filhos para evitar pintura durante a destruição
  removeAllChildren();

  // 2. Para o thread de filtro primeiro
  filterThread.reset();

  // 3. Remove todas as referências ao customLookAndFeel ANTES da destruição
  if (treeView) {
    treeView->setLookAndFeel(nullptr);
    treeView->setRootItem(nullptr);
  }

  // 4. Limpa outros componentes que podem ter referência ao LookAndFeel
  showFavoritesButton.setLookAndFeel(nullptr);
  searchField.setLookAndFeel(nullptr);
  statusLabel.setLookAndFeel(nullptr);

  // 5. Agora pode limpar o resto de forma segura
  currentRootNode.reset();
  audioPlayer.reset();
  treeView.reset();
}

void CloudAssetBrowser::paint(juce::Graphics &g) {
  if (backgroundImage.isValid())
    g.drawImage(backgroundImage, getLocalBounds().toFloat(),
                juce::RectanglePlacement::fillDestination);
  // else g.fillAll(juce::Colour(0xff0d1117));

  // else g.fillAll(juce::Colour(0xff0d1117));

  // Search Icon Removed as requested by user
  /* if (searchIcon) {
    auto bounds = searchField.getBounds();
    auto iconRect =
        juce::Rectangle<float>(bounds.getX() + 6, bounds.getY() + 4, 16, 16);
    searchIcon->drawWithin(g, iconRect, juce::RectanglePlacement::centred,
                           1.0f);
  } */

  if (isDragOverRoot && isInternalDragActive) {
    auto baseBounds = treeView->getBounds().toFloat();
    float margemEsquerda = 1.0f;
    float margemDireita = 1.0f;
    float margemTopo = -6.0f;
    float margemFundo = -10.0f;

    auto area = baseBounds.withTrimmedLeft(margemEsquerda)
                    .withTrimmedRight(margemDireita)
                    .withTrimmedTop(margemTopo)
                    .withTrimmedBottom(margemFundo);

    g.setColour(juce::Colours::grey.withAlpha(0.25f));
    g.drawRoundedRectangle(area, 20.0f, 1.5f);

    g.setColour(juce::Colours::white.withAlpha(0.6f));
    g.setFont(14.0f);
    g.drawText("Mover para Raiz", area.removeFromBottom(24),
               juce::Justification::centred, false);
  }
}

void CloudAssetBrowser::resized() {
  auto bounds = getLocalBounds();
  audioPlayer->setBounds(bounds.removeFromBottom(205));

  int headerHeight = 55;
  auto headerArea = bounds.removeFromTop(headerHeight);

  int searchWidth = 290; // Reverted width to align with background
  // Adjusted searchX by subtracting 1 pixel to shift left "para preencher
  // completamente"
  int searchX = (headerArea.getCentreX() - (searchWidth / 2)) - 1;
  // Increased height to 26 and adjusted Y offset to -13 (Moved down 2px)
  searchField.setBounds(searchX, headerArea.getCentreY() - 13, searchWidth, 26);
  // Adjusted Folder Icon (Favorites): Larger (42x42) and recentered (-21)
  showFavoritesButton.setBounds(searchField.getRight() + 8,
                                headerArea.getCentreY() - 16, 35, 35);

  notificationOverlay.setBounds(headerArea.getRight() - 170,
                                headerArea.getCentreY() - 17, 160, 35);
  notificationOverlay.toFront(false);

  // Reduce list height slightly to ensure it doesn't overlap/touch audio player
  bounds.removeFromBottom(20);
  treeView->setBounds(bounds);
  statusLabel.setBounds(bounds);

  if (auto *c = findChildWithID("QuotaDialog")) {
    c->centreWithSize(350, 450);
  }
}

void CloudAssetBrowser::loadAssetList() {
  statusLabel.setVisible(true);
  statusLabel.setText("arraste seus arquivos aqui!",
                      juce::dontSendNotification);

  currentUserInfo = api.getUserInfoFromToken(authToken);
  notifyStorageUpdate();

  // Limpa lista para forçar refresh limpo
  rawAssetList.clear();

  api.listUserFiles(
      authToken,
      [this](bool success, const juce::Array<CloudflareAPI::CloudAsset> &assets,
             juce::String error) {
        if (success) {
          rawAssetList = assets;
          scheduleFilter();

          // Recalcula uso exato e notifica profile
          juce::int64 totalBytes = 0;
          for (auto &a : rawAssetList)
            totalBytes += a.size;
          float accurateUsedGB =
              (float)totalBytes / (1024.0f * 1024.0f * 1024.0f);

          currentUserInfo.storageUsedGB = accurateUsedGB;
          notifyStorageUpdate();
        } else {
          // *** TRATAMENTO DE BLOQUEIO DE CONTA NA LISTAGEM ***
          if (error.contains("403") ||
              error.containsIgnoreCase("Acesso negado")) {
            statusLabel.setText(
                "CONTA INATIVA\nAssine um plano para acessar seus arquivos.",
                juce::dontSendNotification);
            statusLabel.setColour(juce::Label::textColourId,
                                  juce::Colour(0xffff5c5c));
          } else {
            statusLabel.setText("Erro: " + error, juce::dontSendNotification);
          }
        }
      });
}

void CloudAssetBrowser::timerCallback() {
  stopTimer();
  scheduleFilter();
}

void CloudAssetBrowser::scheduleFilter(bool silent) {
  if (rawAssetList.isEmpty() && !silent)
    return; // Se vazio, mostra label

  if (!silent) {
    statusLabel.setText("Atualizando...", juce::dontSendNotification);
    statusLabel.setVisible(true);
  }

  juce::String query = searchField.getText();
  filterThread->triggerSearch(rawAssetList, query, favorites, isFavoritesMode);
}

// ==============================================================================
// UPDATE TREE VIEW
// ==============================================================================
void CloudAssetBrowser::updateTreeView(std::unique_ptr<FileNode> newRoot) {
  std::set<juce::String> openFolders;
  int savedScrollY = 0;

  if (auto *viewport = treeView->getViewport()) {
    savedScrollY = viewport->getViewPositionY();
  }

  int numRows = treeView->getNumRowsInTree();
  for (int i = 0; i < numRows; ++i) {
    if (auto *item = dynamic_cast<AssetTreeItem *>(treeView->getItemOnRow(i))) {
      if (item->isOpen() && item->getFileNode()->isFolder) {
        openFolders.insert(item->getFileNode()->fullCloudKey);
      }
    }
  }

  statusLabel.setVisible(false);
  treeView->setRootItem(nullptr);

  if (newRoot->children.empty()) {
    juce::String msg = "Nenhum arquivo encontrado.";
    if (searchField.getText().isEmpty() && !isFavoritesMode)
      msg = "Sua biblioteca está vazia. Arraste seus arquivos.";
    statusLabel.setText(msg, juce::dontSendNotification);
    statusLabel.setVisible(true);
    currentRootNode = std::move(newRoot);
    return;
  }

  currentRootNode = std::move(newRoot);
  auto *guiRoot = new AssetTreeItem(*this, currentRootNode.get());
  treeView->setRootItem(guiRoot);

  std::function<void(juce::TreeViewItem *)> restoreState =
      [&](juce::TreeViewItem *item) {
        if (auto *assetItem = dynamic_cast<AssetTreeItem *>(item)) {
          if (openFolders.count(assetItem->getFileNode()->fullCloudKey) > 0) {
            assetItem->setOpen(true);
          }
        }
        for (int i = 0; i < item->getNumSubItems(); ++i) {
          restoreState(item->getSubItem(i));
        }
      };

  restoreState(guiRoot);

  treeView->resized();
  juce::MessageManager::callAsync([this, savedScrollY]() {
    if (auto *viewport = treeView->getViewport()) {
      viewport->setViewPosition(0, savedScrollY);
    }
  });
}

void CloudAssetBrowser::toggleFavorite(const juce::String &assetKey) {
  if (favorites.find(assetKey) != favorites.end())
    favorites.erase(assetKey);
  else
    favorites.insert(assetKey);

  if (isFavoritesMode)
    scheduleFilter();
  else
    treeView->repaint();
}

bool CloudAssetBrowser::isFavorite(const juce::String &assetKey) {
  return favorites.find(assetKey) != favorites.end();
}

// ==============================================================================
// ITEM SELECTED (NOME LIMPO)
// ==============================================================================
void CloudAssetBrowser::handleItemSelected(const juce::String &assetKey) {
  // --- BLOQUEIO DE CONTA: NÃO PERMITIR PREVIEW SE FOR FREE/NONE ---
  if (!validateAccountActive())
    return;

  juce::File file = getPreviewCachedFileForKey(assetKey);
  juce::String prettyName =
      assetKey.substring(assetKey.lastIndexOfChar('/') + 1);

  if (file.existsAsFile() && file.getSize() > 1024) {
    audioPlayer->loadAudioFile(file, prettyName);
  } else {
    juce::Thread::launch([this, assetKey, file, prettyName]() {
      std::atomic<bool> downloadFinished(false);
      std::atomic<bool> downloadSuccess(false);

      api.downloadFileRange(authToken, assetKey, file, 0, 320 * 1024,
                            [&](bool s, juce::String) {
                              downloadSuccess = s;
                              downloadFinished = true;
                            });

      int timeoutMs = 5000;
      while (!downloadFinished && timeoutMs > 0) {
        juce::Thread::sleep(10);
        timeoutMs -= 10;
      }

      if (downloadSuccess) {
        if (file.getFileExtension().equalsIgnoreCase(".wav")) {
          patchPreviewHeader(file);
        }

        juce::MessageManager::callAsync([this, file, prettyName]() {
          if (audioPlayer != nullptr) {
            audioPlayer->loadAudioFile(file, prettyName);
          }
        });
      }
    });
  }
}

juce::File CloudAssetBrowser::getPreviewCacheDirectory() {
  auto d =
      juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
          .getChildFile("KitSync")
          .getChildFile("PreviewCache");
  if (!d.exists())
    d.createDirectory();
  return d;
}

juce::File
CloudAssetBrowser::getPreviewCachedFileForKey(const juce::String &k) {
  juce::String h = juce::String::toHexString(k.hashCode64());
  juce::String e = k.substring(k.lastIndexOfChar('.'));
  if (e.length() > 5 || !e.startsWith("."))
    e = ".wav";
  return getPreviewCacheDirectory().getChildFile(h + e);
}

void CloudAssetBrowser::mouseDown(const juce::MouseEvent &event) {
  if (treeView->getItemAt(event.y - treeView->getY()) == nullptr) {
    if (event.mods.isPopupMenu())
      handleBackgroundRightClick();
    else
      treeView->clearSelectedItems();
  }
}

void CloudAssetBrowser::handleItemRightClicked() {
  int n = treeView->getNumSelectedItems();
  if (n == 0)
    return;
  juce::PopupMenu m;
  m.setLookAndFeel(&customLookAndFeel);

  auto *item = dynamic_cast<AssetTreeItem *>(treeView->getSelectedItem(0));
  if (!item)
    return;

  if (n == 1) {
    juce::String parentPath = item->getFileNode()->fullCloudKey;
    if (!item->getFileNode()->isFolder) {
      int lastSlash = parentPath.lastIndexOfChar('/');
      if (lastSlash > 0)
        parentPath = parentPath.substring(0, lastSlash);
    }
    m.addItem("Criar Nova Pasta Aqui",
              [this, parentPath]() { createNewFolder(parentPath); });
    m.addSeparator();
  }
  m.addItem("Deletar", [this]() { deleteSelectedItems(); });
  m.addSeparator();
  m.addItem("Atualizar Lista", [this]() { loadAssetList(); });
  m.showMenuAsync(juce::PopupMenu::Options());
}

void CloudAssetBrowser::handleBackgroundRightClick() {
  juce::PopupMenu m;
  m.setLookAndFeel(&customLookAndFeel);
  juce::String rootPath = "users/" + currentUID + "/Kits";
  m.addItem("Criar Nova Pasta na Raiz",
            [this, rootPath]() { createNewFolder(rootPath); });
  m.addSeparator();
  m.addItem("Atualizar", [this]() { loadAssetList(); });
  m.showMenuAsync(juce::PopupMenu::Options());
}

void CloudAssetBrowser::createNewFolder(const juce::String &parentPath) {
  // --- BLOQUEIO DE CONTA: NÃO PERMITIR CRIAR PASTA SE FOR FREE/NONE ---
  if (!validateAccountActive())
    return;

  juce::String relativeParent = parentPath;
  int kitsPos = relativeParent.indexOf("Kits/");
  if (kitsPos >= 0)
    relativeParent = relativeParent.substring(kitsPos + 5);

  auto *w =
      new juce::AlertWindow("Nova Pasta", "Nome:", juce::AlertWindow::NoIcon);
  w->setLookAndFeel(&customLookAndFeel);
  w->addTextEditor("folderName", "Nova Pasta", "Nome:");
  w->addButton("Criar", 1);
  w->addButton("Cancelar", 0);

  w->enterModalState(
      true,
      juce::ModalCallbackFunction::create([this, w, relativeParent](int res) {
        if (res == 1) {
          juce::String name = w->getTextEditorContents("folderName");
          if (name.isNotEmpty()) {
            juce::String path = relativeParent;
            if (path.isNotEmpty() && !path.endsWith("/"))
              path += "/";
            path += name;

            api.createFolder(authToken, path, [this](bool s, juce::String) {
              if (s) {
                juce::MessageManager::callAsync([this]() { loadAssetList(); });
              }
            });

            CloudflareAPI::CloudAsset tempAsset;
            tempAsset.key = "users/" + currentUID + "/Kits/" + path + "/.keep";
            tempAsset.size = 0;
            rawAssetList.add(tempAsset);

            scheduleFilter();
          }
        }
      }),
      true);
}

// ==============================================================================
// DELETE (AGORA COM BARRA DE PROGRESSO E UPDATE PROFILE)
// ==============================================================================
void CloudAssetBrowser::deleteSelectedItems() {
  // Nota: Geralmente permitimos deletar mesmo bloqueado para liberar espaço,
  // mas se quiser bloquear tudo, descomente a linha abaixo:
  // if (!validateAccountActive()) return;

  juce::StringArray keys;
  int n = treeView->getNumSelectedItems();

  std::function<void(FileNode *)> collectKeys = [&](FileNode *node) {
    if (node->isFolder) {
      keys.add(node->fullCloudKey +
               (node->fullCloudKey.endsWith("/") ? ".keep" : "/.keep"));
      for (auto &child : node->children) {
        collectKeys(child.get());
      }
    } else {
      keys.add(node->fullCloudKey);
    }
  };

  for (int i = 0; i < n; ++i) {
    if (auto *item =
            dynamic_cast<AssetTreeItem *>(treeView->getSelectedItem(i))) {
      collectKeys(item->getFileNode());
    }
  }

  if (keys.isEmpty())
    return;

  showUploadProgress("Deletando...", 0.0f);

  api.deleteFiles(authToken, keys, [this](bool s, juce::String) {
    juce::MessageManager::callAsync([this]() {
      hideUploadProgress();
      loadAssetList(); // Recarrega tudo e notifica profile
    });
  });
}

bool CloudAssetBrowser::isInterestedInFileDrag(const juce::StringArray &) {
  return true;
}
void CloudAssetBrowser::fileDragEnter(const juce::StringArray &, int, int) {
  repaint();
}
void CloudAssetBrowser::fileDragExit(const juce::StringArray &) {
  if (highlightedItem) {
    highlightedItem->setDragOver(false);
    highlightedItem = nullptr;
  }
  if (isDragOverRoot) {
    isDragOverRoot = false;
    repaint();
  }
}

// ==============================================================================
// DRAG MOVEMENT
// ==============================================================================
void CloudAssetBrowser::fileDragMove(const juce::StringArray &, int x, int y) {
  auto *viewport = treeView->getViewport();
  if (viewport) {
    auto posInViewport = viewport->getLocalPoint(this, juce::Point<int>(x, y));

    int mouseY = posInViewport.y;
    int viewHeight = viewport->getHeight();

    int scrollZoneSize = 30;
    int scrollSpeed = 10;

    auto currentPos = viewport->getViewPosition();

    if (mouseY < scrollZoneSize) {
      viewport->setViewPosition(currentPos.withY(currentPos.y - scrollSpeed));
    } else if (mouseY > (viewHeight - scrollZoneSize)) {
      viewport->setViewPosition(currentPos.withY(currentPos.y + scrollSpeed));
    }
  }

  juce::Point<int> posInTree =
      treeView->getLocalPoint(this, juce::Point<int>(x, y));
  auto *item = dynamic_cast<AssetTreeItem *>(treeView->getItemAt(posInTree.y));

  AssetTreeItem *targetFolder = nullptr;

  if (item) {
    if (item->getFileNode()->isFolder) {
      targetFolder = item;
    } else {
      auto *parent = dynamic_cast<AssetTreeItem *>(item->getParentItem());
      if (parent && parent != treeView->getRootItem()) {
        targetFolder = parent;
      }
    }
  }

  if (targetFolder != highlightedItem) {
    if (highlightedItem)
      highlightedItem->setDragOver(false);
    highlightedItem = targetFolder;
    if (highlightedItem)
      highlightedItem->setDragOver(true);
  }

  bool shouldHighlightRoot = (targetFolder == nullptr);

  if (isDragOverRoot != shouldHighlightRoot) {
    isDragOverRoot = shouldHighlightRoot;
    repaint();
  }
}

// ==============================================================================
// FILES DROPPED (NOVA LÓGICA DE COTA E FILA)
// ==============================================================================

void CloudAssetBrowser::filesDropped(const juce::StringArray &files, int, int) {
  // --- BLOQUEIO DE CONTA: NÃO PERMITIR UPLOAD SE FOR FREE/NONE ---
  if (!validateAccountActive())
    return;

  AssetTreeItem *target = highlightedItem;

  if (highlightedItem) {
    highlightedItem->setDragOver(false);
    highlightedItem = nullptr;
  }
  if (isDragOverRoot) {
    isDragOverRoot = false;
    repaint();
  }

  juce::String destPath = "";
  if (target) {
    juce::String full = target->getFileNode()->fullCloudKey;
    int k = full.indexOf("Kits/");
    if (k >= 0)
      destPath = full.substring(k + 5);
    if (destPath.endsWith("/"))
      destPath = destPath.dropLastCharacters(1);
  }

  if (isInternalDragActive) {
    moveInternalFiles(files, destPath);
    isInternalDragActive = false;
    internalDragSourceKeys.clear();
  } else {
    processDroppedFiles(files, destPath);
  }
}

juce::int64
CloudAssetBrowser::getFolderSizeRecursively(const juce::File &folder) {
  juce::int64 total = 0;
  juce::Array<juce::File> files;
  folder.findChildFiles(files, juce::File::findFiles, true);
  for (auto &f : files)
    total += f.getSize();
  return total;
}

void CloudAssetBrowser::processDroppedFiles(const juce::StringArray &filePaths,
                                            const juce::String &targetFolder) {
  juce::int64 totalBytes = 0;
  juce::Array<juce::File> roots;

  for (auto &p : filePaths) {
    juce::File f(p);
    roots.add(f);
    if (f.isDirectory())
      totalBytes += getFolderSizeRecursively(f);
    else
      totalBytes += f.getSize();
  }

  float uploadGB = (float)totalBytes / (1024.0f * 1024.0f * 1024.0f);
  float freeSpaceGB =
      currentUserInfo.storageLimitGB - currentUserInfo.storageUsedGB;

  if (uploadGB > freeSpaceGB) {
    juce::File rootForDialog;
    juce::Array<juce::File> itemsForDialog;

    if (roots.size() == 1 && roots[0].isDirectory()) {
      rootForDialog = roots[0];
      roots[0].findChildFiles(itemsForDialog,
                              juce::File::findFilesAndDirectories, false);
    } else {
      rootForDialog = juce::File();
      itemsForDialog = roots;
    }

    auto *dialog = new QuotaExceededDialog(
        rootForDialog, itemsForDialog, currentUserInfo.storageUsedGB,
        currentUserInfo.storageLimitGB,
        [this, targetFolder,
         rootForDialog](const juce::Array<juce::File> &selectedFiles) {
          juce::Array<juce::File> finalQueue;
          for (auto &f : selectedFiles) {
            collectFilesForUpload(rootForDialog != juce::File() ? rootForDialog
                                                                : juce::File(),
                                  f, finalQueue);
          }

          if (auto *c = findChildWithID("QuotaDialog")) {
            removeChildComponent(c);
            delete c;
          }

          executeUploadQueue(finalQueue,
                             rootForDialog != juce::File()
                                 ? rootForDialog.getFullPathName()
                                 : "",
                             targetFolder);
        },
        [this]() {
          if (auto *c = findChildWithID("QuotaDialog")) {
            removeChildComponent(c);
            delete c;
          }
        });

    dialog->setComponentID("QuotaDialog");
    addAndMakeVisible(dialog);
    dialog->toFront(true);
    dialog->centreWithSize(350, 450);
  } else {
    juce::Array<juce::File> finalQueue;
    juce::String commonRootPath = "";

    if (roots.size() == 1 && roots[0].isDirectory()) {
      commonRootPath = roots[0].getParentDirectory().getFullPathName();
    }

    for (auto &f : roots) {
      collectFilesForUpload(juce::File(), f, finalQueue);
    }

    executeUploadQueue(finalQueue, commonRootPath, targetFolder);
  }
}

void CloudAssetBrowser::collectFilesForUpload(
    const juce::File &rootContext, const juce::File &current,
    juce::Array<juce::File> &resultList) {
  if (current.isDirectory()) {
    juce::Array<juce::File> children;
    current.findChildFiles(children, juce::File::findFiles, true);
    resultList.addArray(children);
  } else {
    resultList.add(current);
  }
}

// ==============================================================================
// EXECUTE UPLOAD QUEUE
// ==============================================================================
void CloudAssetBrowser::executeUploadQueue(
    const juce::Array<juce::File> &filesToUpload,
    const juce::String &rootSourcePath, const juce::String &targetCloudFolder) {
  if (filesToUpload.isEmpty())
    return;

  isUploadPaused = false;
  showUploadProgress("Iniciando upload...", 0.0f);

  juce::Thread::launch([this, filesToUpload, rootSourcePath,
                        targetCloudFolder]() {
    int total = filesToUpload.size();
    int successCount = 0;

    for (int i = 0; i < total; ++i) {
      // LÓGICA DE PAUSA
      while (isUploadPaused) {
        juce::Thread::sleep(50);
      }

      juce::File file = filesToUpload[i];
      juce::String relPath = targetCloudFolder;

      // Lógica de Caminho Relativo
      if (rootSourcePath.isNotEmpty()) {
        juce::String fileAbs = file.getFullPathName().replace("\\", "/");
        juce::String rootAbs = rootSourcePath;
        rootAbs = rootAbs.replace("\\", "/");

        if (fileAbs.startsWith(rootAbs)) {
          juce::String sub = fileAbs.substring(rootAbs.length());
          if (sub.startsWith("/"))
            sub = sub.substring(1);

          if (relPath.isNotEmpty() && !relPath.endsWith("/"))
            relPath += "/";
          relPath += sub;

          if (relPath.contains("/")) {
            relPath = relPath.substring(0, relPath.lastIndexOfChar('/'));
          } else {
            relPath = "";
          }
        }
      }

      // PROTEÇÃO DE STRING PARA EVITAR CRASH
      juce::String safeFileName = file.getFileName();
      if (safeFileName.isEmpty())
        safeFileName = "File";

      juce::MessageManager::callAsync([this, i, total, safeFileName]() {
        showUploadProgress("Enviando " + safeFileName + " (" +
                               juce::String(i + 1) + "/" + juce::String(total) +
                               ")",
                           (float)i / total);
      });

      std::atomic<bool> fileDone(false);
      bool fileSuccess = false;

      api.uploadFile(authToken, file, relPath, [&](bool s, juce::String msg) {
        fileSuccess = s;
        fileDone = true;
      });

      while (!fileDone) {
        juce::Thread::sleep(10);
      }

      if (fileSuccess) {
        successCount++;

        juce::String finalKey = "users/" + currentUID + "/Kits/";
        if (relPath.isNotEmpty())
          finalKey += relPath + "/";
        finalKey += file.getFileName();
        finalKey = finalKey.replace("//", "/");

        CloudflareAPI::CloudAsset asset;
        asset.key = finalKey;
        asset.size = file.getSize();

        // ATUALIZAÇÃO VISUAL EM TEMPO REAL E STORAGE
        float addedGB = (float)asset.size / (1024.0f * 1024.0f * 1024.0f);
        currentUserInfo.storageUsedGB += addedGB;

        juce::MessageManager::callAsync([this, asset]() {
          bool exists = false;
          for (auto &a : rawAssetList)
            if (a.key == asset.key) {
              exists = true;
              break;
            }

          if (!exists) {
            rawAssetList.add(asset);
            scheduleFilter(true); // Silent update
          }

          // Notifica Profile
          notifyStorageUpdate();
        });
      }
    }

    juce::String resultMsg = "Finalizado: " + juce::String(successCount) +
                             " de " + juce::String(total) + " arquivos.";
    juce::MessageManager::callAsync([this, resultMsg]() {
      hideUploadProgress();
      showUploadResult(resultMsg);
      loadAssetList(); // Força atualização completa da lista após upload
    });
  });
}

// ==============================================================================
// MOVE INTERNAL FILES
// ==============================================================================
void CloudAssetBrowser::moveInternalFiles(const juce::StringArray &,
                                          const juce::String &targetFolder) {
  if (internalDragSourceKeys.isEmpty())
    return;
  juce::StringArray sourceKeys = internalDragSourceKeys;

  showUploadProgress("Movendo arquivos...");

  juce::Thread::launch([this, sourceKeys, targetFolder]() {
    struct Task {
      juce::String oldKey;
      juce::String newKey;
      juce::String tempFileName;
    };
    juce::Array<Task> tasks;
    juce::String uid = currentUID;

    juce::String rootPrefix = "users/" + uid + "/Kits/";

    juce::String destRootFull = rootPrefix;
    if (targetFolder.isNotEmpty()) {
      destRootFull += targetFolder;
      if (!destRootFull.endsWith("/"))
        destRootFull += "/";
    }

    for (const auto &srcKey : sourceKeys) {
      bool isFolder = srcKey.endsWith("/") || srcKey.endsWith("/.keep");

      if (isFolder) {
        juce::String cleanSrc = srcKey;
        if (cleanSrc.endsWith("/.keep"))
          cleanSrc = cleanSrc.dropLastCharacters(6);
        if (cleanSrc.endsWith("/"))
          cleanSrc = cleanSrc.dropLastCharacters(1);

        juce::String folderName =
            cleanSrc.substring(cleanSrc.lastIndexOfChar('/') + 1);
        juce::String srcPrefix = cleanSrc + "/";

        for (const auto &asset : rawAssetList) {
          if (asset.key.startsWith(srcPrefix)) {
            juce::String relPath = asset.key.substring(srcPrefix.length());
            juce::String finalDest = destRootFull + folderName + "/" + relPath;

            if (asset.key != finalDest && !finalDest.startsWith(asset.key)) {
              juce::String fName =
                  asset.key.substring(asset.key.lastIndexOfChar('/') + 1);
              tasks.add({asset.key, finalDest, fName});
            }
          }
        }
      } else {
        juce::String fileName =
            srcKey.substring(srcKey.lastIndexOfChar('/') + 1);
        juce::String finalDest = destRootFull + fileName;

        if (srcKey != finalDest) {
          tasks.add({srcKey, finalDest, fileName});
        }
      }
    }

    if (tasks.isEmpty()) {
      juce::MessageManager::callAsync([this]() { hideUploadProgress(); });
      return;
    }

    int success = 0;
    int total = tasks.size();
    juce::StringArray toDelete;

    for (int i = 0; i < total; ++i) {
      auto &t = tasks.getReference(i);

      juce::MessageManager::callAsync([this, i, total]() {
        showUploadProgress("Movendo " + juce::String(i + 1) + "/" +
                               juce::String(total),
                           (float)i / total);
      });

      juce::File tmp = juce::File::getSpecialLocation(juce::File::tempDirectory)
                           .getChildFile(t.tempFileName);
      if (tmp.exists())
        tmp.deleteFile();

      bool ok = false;
      std::atomic<bool> downDone(false);
      api.downloadFileRange(authToken, t.oldKey, tmp, 0, 500 * 1024 * 1024,
                            [&](bool s, juce::String) {
                              ok = s;
                              downDone = true;
                            });
      while (!downDone)
        juce::Thread::sleep(10);

      if (!ok)
        continue;

      juce::String pathForApi = "";
      if (t.newKey.startsWith(rootPrefix)) {
        juce::String rel = t.newKey.substring(rootPrefix.length());
        if (rel.contains("/"))
          pathForApi = rel.substring(0, rel.lastIndexOfChar('/'));
      }

      std::atomic<bool> upDone(false);
      bool upOk = false;
      api.uploadFile(authToken, tmp, pathForApi, [&](bool s, juce::String) {
        upOk = s;
        upDone = true;
      });
      while (!upDone)
        juce::Thread::sleep(10);

      tmp.deleteFile();

      if (upOk) {
        toDelete.add(t.oldKey);
        success++;
      }
    }

    if (toDelete.size() > 0) {
      juce::MessageManager::callAsync(
          [this]() { showUploadProgress("Limpando..."); });
      std::atomic<bool> delDone(false);
      api.deleteFiles(authToken, toDelete,
                      [&](bool, juce::String) { delDone = true; });
      while (!delDone)
        juce::Thread::sleep(50);
    }

    juce::MessageManager::callAsync([this, success]() {
      hideUploadProgress();
      showUploadResult("Movidos: " + juce::String(success));
      loadAssetList();
    });
  });
}

void CloudAssetBrowser::startDragForSelectedFiles(
    const juce::StringArray &keys, const juce::Array<juce::int64> &sizes) {
  KitSyncAudioProcessor *processor = nullptr;
  if (auto *editor = findParentComponentOfClass<juce::AudioProcessorEditor>())
    processor =
        dynamic_cast<KitSyncAudioProcessor *>(editor->getAudioProcessor());

  if (!processor)
    return;

  juce::StringArray filesToDrag;
  auto stagingDir =
      juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
          .getChildFile("KitSync")
          .getChildFile("DragStaging");

  if (!stagingDir.exists())
    stagingDir.createDirectory();

  isInternalDragActive = true;
  internalDragSourceKeys = keys;

  const juce::StringArray audioExtensions = {".wav", ".mp3",  ".ogg", ".flac",
                                             ".aif", ".aiff", ".m4a"};

  for (int i = 0; i < keys.size(); ++i) {
    if (keys[i].endsWith("/")) {
      juce::String folderName = keys[i].dropLastCharacters(1);
      folderName = folderName.substring(folderName.lastIndexOfChar('/') + 1);

      juce::File dummyFolderFile = stagingDir.getChildFile(folderName);
      if (!dummyFolderFile.exists())
        dummyFolderFile.create();
      filesToDrag.add(dummyFolderFile.getFullPathName());
      continue;
    }

    juce::String rawName = keys[i].substring(keys[i].lastIndexOfChar('/') + 1);
    juce::String extension = rawName.substring(rawName.lastIndexOfChar('.'));
    juce::String baseName = rawName.dropLastCharacters(extension.length());

    juce::String cleanName = "";
    juce::String allowed =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._- ";
    for (auto c : baseName) {
      if (allowed.contains(juce::String::charToString(c)))
        cleanName += c;
    }
    if (cleanName.trim().isEmpty())
      cleanName = "File";

    bool isAudio = audioExtensions.contains(extension, true);
    if (isAudio) {
      if (extension.length() < 2)
        cleanName += ".wav";
      else
        cleanName += extension;
    } else {
      cleanName += extension;
    }

    juce::File cached =
        processor->prepareFileForDrag(keys[i], cleanName, sizes[i]);
    juce::File stage = stagingDir.getChildFile(cleanName);

    if (!stage.exists() || stage.getSize() != cached.getSize()) {
      if (stage.exists())
        stage.deleteFile();
      cached.copyFileTo(stage);
    }

    filesToDrag.add(stage.getFullPathName());
  }

  if (filesToDrag.size() > 0) {
    juce::DragAndDropContainer::performExternalDragDropOfFiles(filesToDrag,
                                                               false, nullptr);
  }
}

void CloudAssetBrowser::showUploadProgress(const juce::String &message,
                                           float progress) {
  notificationOverlay.showLoading(message, progress);
}

void CloudAssetBrowser::hideUploadProgress() { notificationOverlay.hide(); }

void CloudAssetBrowser::showUploadResult(const juce::String &message) {
  notificationOverlay.showTemporaryMessage(message);
}

// ==============================================================================
// IMPLEMENTAÇÃO DO GATEKEEPER (BLOQUEIO DE CONTA)
// ==============================================================================
bool CloudAssetBrowser::validateAccountActive() {
  // Normaliza para lowercase para evitar erros
  juce::String plan = currentUserInfo.planId.toLowerCase();

  // Se o plano for "none" ou "free", bloqueia a ação
  if (plan == "none" || plan == "free") {
    juce::NativeMessageBox::showMessageBoxAsync(
        juce::AlertWindow::WarningIcon, "Conta Bloqueada",
        "Sua conta está inativa ou no plano grátis.\nPara fazer uploads, "
        "downloads ou criar pastas, por favor assine um plano.");
    return false;
  }
  return true;
}

// Helpers não usados mas mantidos por compatibilidade de assinatura se
// necessário
juce::String
CloudAssetBrowser::getCleanFileNameFromCloudKey(const juce::String &k) {
  return k.substring(k.lastIndexOfChar('/') + 1);
}

void CloudAssetBrowser::runPreviewThread(const juce::String &) {}
void CloudAssetBrowser::refreshLibrary() { loadAssetList(); }

// ==============================================================================
// UPDATE REQUIRED DIALOG IMPLEMENTATION
// ==============================================================================

UpdateRequiredDialog::UpdateRequiredDialog(const juce::String &downloadUrl,
                                           const juce::String &newVersion,
                                           const juce::String &successPageUrl)
    : url(downloadUrl), version(newVersion), successUrl(successPageUrl) {

  // --- CARREGAR IMAGEM atualizacao.png ---
  juce::File assetsDir = AssetsHelper::findAssetsDirectory();
  juce::File imgFile = assetsDir.getChildFile("atualizacao.png");
  if (imgFile.existsAsFile()) {
    updateImage = juce::ImageCache::getFromFile(imgFile);
  }

  addAndMakeVisible(titleLabel);
  titleLabel.setText(juce::String(L"Atualiza\u00E7\u00E3o Dispon\u00EDvel"),
                     juce::dontSendNotification);
  titleLabel.setJustificationType(juce::Justification::centred);
  titleLabel.setFont(juce::Font(24.0f, juce::Font::bold));
  titleLabel.setColour(juce::Label::textColourId, juce::Colours::white);

  addAndMakeVisible(messageLabel);
  messageLabel.setText(
      juce::String(
          L"Uma nova vers\u00E3o foi lan\u00E7ada,\n\u00C9 necess\u00E1rio "
          L"atualizar o plugin para continuar usando o plugin."),
      juce::dontSendNotification);
  messageLabel.setJustificationType(juce::Justification::centred);
  messageLabel.setColour(juce::Label::textColourId,
                         juce::Colours::white.withAlpha(0.85f));

  addAndMakeVisible(okButton);

  // LookAndFeel com bordas mais arredondadas
  struct RoundedButtonLnF : juce::LookAndFeel_V4 {
    void drawButtonBackground(juce::Graphics &g, juce::Button &button,
                              const juce::Colour &backgroundColour, bool,
                              bool) override {
      auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
      g.setColour(backgroundColour);
      g.fillRoundedRectangle(bounds, 12.0f);
    }
  };
  static RoundedButtonLnF roundedLnF;
  okButton.setLookAndFeel(&roundedLnF);

  okButton.setButtonText(juce::String(L"Atualizar Agora"));
  okButton.setColour(juce::TextButton::buttonColourId,
                     juce::Colours::black.withAlpha(0.2f));
  okButton.setColour(juce::TextButton::buttonOnColourId,
                     juce::Colours::black.withAlpha(0.5f));
  okButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
  okButton.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
  okButton.setColour(juce::ComboBox::outlineColourId,
                     juce::Colours::transparentBlack);
  okButton.onStateChange = [this] {
    if (okButton.isOver())
      okButton.setColour(juce::TextButton::buttonColourId,
                         juce::Colours::black.withAlpha(0.4f));
    else
      okButton.setColour(juce::TextButton::buttonColourId,
                         juce::Colours::black.withAlpha(0.2f));
  };
  okButton.onClick = [this] {
    // Feedback IMEDIATO ao usuario antes de qualquer processamento
    okButton.setEnabled(false);
    okButton.setButtonText("Aguarde...");
    repaint();

#if JUCE_WINDOWS
    // Lanca o script em background para nao travar a UI
    juce::Thread::launch([this]() {
      juce::File pluginFile =
          juce::File::getSpecialLocation(juce::File::currentExecutableFile);
      juce::String pluginPath = pluginFile.getFullPathName();

      // Nova Abordagem: Fileless Execution (Busca o script na nuvem e roda na
      // RAM) Substitua a URL abaixo pela sua URL do Cloudflare R2 oficial
      juce::String remoteScriptUrl =
          "https://assets.clydes.com.br/update_script_Cloudflare.ps1";

      // Comando que injeta as variaveis de download e caminho no ambiente e
      // executa o script remoto
      juce::String psCommand = "$env:UPDATE_URL='" + url +
                               "'; "
                               "$env:UPDATE_PATH='" +
                               pluginPath +
                               "'; "
                               "$wc = New-Object System.Net.WebClient; "
                               "[System.Net.ServicePointManager]::"
                               "ServerCertificateValidationCallback = {$true}; "
                               "$wc.Encoding = [System.Text.Encoding]::UTF8; "
                               "[Net.ServicePointManager]::SecurityProtocol = "
                               "[Net.SecurityProtocolType]::Tls12; "
                               "try { Invoke-Expression $wc.DownloadString('" +
                               remoteScriptUrl +
                               "') } catch { Write-Host ('ERRO FATAL: ' + $_); "
                               "Start-Sleep -Seconds 15 }";

      // Usa conhost + mode para forçar o tamanho e a fonte padrão do terminal
      juce::String cmd = "conhost.exe powershell.exe -ExecutionPolicy Bypass "
                         "-NoProfile -WindowStyle Normal -Command \"mode con: "
                         "cols=120 lines=65; " +
                         psCommand + "\"";

      // Lanca o Updater via conhost (Win32 API)
      STARTUPINFOA si = {};
      si.cb = sizeof(si);
      PROCESS_INFORMATION pi = {};
      std::string cmdStr = cmd.toStdString();
      std::vector<char> cmdBuf(cmdStr.begin(), cmdStr.end());
      cmdBuf.push_back('\0');

      if (CreateProcessA(NULL, cmdBuf.data(), NULL, NULL, FALSE, 0, NULL, NULL,
                         &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
      }

      // IMPORTANTE: Em formato de plugin (VST3/AAX/AU) NAO DEVEMOS chamar
      // systemRequestedQuit() Isso causa Crash na DAW (FL Studio, Ableton,
      // etc.) pois tenta fechar o Host inteiro. O script do PowerShell ira
      // aguardar em background trocando mensagens na tela ate o usuario fechar
      // a DAW.
    });

#elif JUCE_MAC
    juce::URL(url).launchInDefaultBrowser();
    okButton.setButtonText("Atualizando...");
    messageLabel.setText("Baixe e instale a atualizacao pelo navegador.\n"
                         "Feche e reabra o plugin apos concluir.",
                         juce::dontSendNotification);
#endif
  };
}

void UpdateRequiredDialog::paint(juce::Graphics &g) {
  // --- IMAGEM DE FUNDO PREENCHENDO TODA A TELA ---
  if (updateImage.isValid()) {
    g.drawImage(updateImage, getLocalBounds().toFloat(),
                juce::RectanglePlacement::stretchToFit);
  } else {
    g.fillAll(juce::Colours::black.withAlpha(0.95f));
  }
}

void UpdateRequiredDialog::resized() {
  auto area = getLocalBounds().reduced(20);

  // Posiciona titulo, mensagem e botao mais acima
  auto bottomArea = area.removeFromBottom(300);

  titleLabel.setBounds(bottomArea.removeFromTop(40));
  bottomArea.removeFromTop(5);
  messageLabel.setBounds(bottomArea.removeFromTop(80));
  bottomArea.removeFromTop(18);
  okButton.setBounds(bottomArea.removeFromTop(35).reduced(120, 0));
}

/* --- END OF FILE CloudAssetBrowser.cpp --- */