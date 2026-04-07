/* --- START OF FILE TradeComponent.cpp --- */

#include "TradeComponent.h"
#include "AssetsHelper.h"
#include <algorithm>
#include <map>

// ==============================================================================
// HELPER: Formatação de Bytes
// ==============================================================================
juce::String TradeComponent::formatBytes(juce::int64 bytes) {
  if (bytes <= 0)
    return "0 MB";
  double dBytes = (double)bytes;
  if (dBytes < 1024.0)
    return juce::String(bytes) + " B";
  if (dBytes < 1024.0 * 1024.0)
    return juce::String(dBytes / 1024.0, 1) + " KB";
  if (dBytes < 1024.0 * 1024.0 * 1024.0)
    return juce::String(dBytes / (1024.0 * 1024.0), 1) + " MB";
  return juce::String(dBytes / (1024.0 * 1024.0 * 1024.0), 2) + " GB";
}

// ==============================================================================
// IMPLEMENTAÇÃO: TradeLookAndFeel
// ==============================================================================

void TradeLookAndFeel::drawRotarySlider(juce::Graphics &g, int x, int y,
                                        int width, int height, float sliderPos,
                                        const float rotaryStartAngle,
                                        const float rotaryEndAngle,
                                        juce::Slider &slider) {
  if (knobImage.isValid()) {
    auto radius = (float)juce::jmin(width / 2, height / 2);
    auto centreX = x + width * 0.5f;
    auto centreY = y + height * 0.5f;
    auto rw = radius * 2.0f;

    auto angle =
        rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    // Image dimensions
    auto imgW = (float)knobImage.getWidth();
    auto imgH = (float)knobImage.getHeight();

    // Scale to fit
    float scale = juce::jmin((float)width / imgW, (float)height / imgH);

    // Transform: Origin -> Rotate -> Scale -> Translate
    auto transform =
        juce::AffineTransform::translation(-imgW * 0.5f, -imgH * 0.5f)
            .rotated(angle)
            .scaled(scale)
            .translated(centreX, centreY);

    g.drawImageTransformed(knobImage, transform);
  } else {
    // Fallback visual se não houver Imagem
    auto radius = (float)juce::jmin(width / 2, height / 2) - 4.0f;
    auto centreX = (float)x + (float)width * 0.5f;
    auto centreY = (float)y + (float)height * 0.5f;
    auto rx = centreX - radius;
    auto ry = centreY - radius;
    auto rw = radius * 2.0f;
    auto angle =
        rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    g.setColour(juce::Colours::orange);
    g.drawEllipse(rx, ry, rw, rw, 1.0f);

    juce::Path p;
    auto pointerLength = radius * 0.33f;
    auto pointerThickness = 2.0f;
    p.addRectangle(-pointerThickness * 0.5f, -radius, pointerThickness,
                   pointerLength);
    p.applyTransform(
        juce::AffineTransform::rotation(angle).translated(centreX, centreY));
    g.setColour(juce::Colours::white);
    g.fillPath(p);
  }
}

TradeLookAndFeel::TradeLookAndFeel() {
  setColour(juce::TextButton::buttonColourId, juce::Colour(0xff0f1115));
  setColour(juce::TextButton::textColourOffId,
            juce::Colours::white.withAlpha(0.9f));
}

void TradeLookAndFeel::drawButtonBackground(
    juce::Graphics &g, juce::Button &button,
    const juce::Colour &backgroundColour, bool shouldDrawButtonAsHighlighted,
    bool shouldDrawButtonAsDown) {
  // SEPARAÇÃO: Lógica exclusiva para o botão de voltar
  if (button.getName() == "backBtn") {
    // Reduzimos a área apenas para a setinha (ajuste o 12.0f conforme
    // necessário)
    auto safeBounds = button.getLocalBounds().toFloat().reduced(11.0f, 4.0f);
    // Deixa menos arredondado (quadradinho com bordas suaves, não círculo)
    auto safeCorner = 10.0f;

    if (shouldDrawButtonAsDown || shouldDrawButtonAsHighlighted) {
      g.setColour(
          juce::Colours::black.withAlpha(shouldDrawButtonAsDown ? 0.4f : 0.2f));
      g.fillRoundedRectangle(safeBounds, safeCorner);
    }
    return; // Retorna aqui para não executar o código padrão abaixo
  }

  // Estilo específico para o botão de confirmação
  if (button.getName() == "confirmBtn") {
    auto bounds = button.getLocalBounds().toFloat();

    // Totalmente transparente por padrão, escuro no hover/click
    if (shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown)
      g.setColour(juce::Colours::black.withAlpha(0.5f));
    else
      g.setColour(juce::Colours::transparentBlack);

    g.fillRoundedRectangle(bounds, 14.0f);
    return;
  }

  // Estilo para botões circulares (+ e -)
  // Estilo para botões invisíveis da troca (Lixeira e Adicionar)
  if (button.getName() == "addFilesBtn" ||
      button.getName() == "removeFilesBtn") {

    // Apenas desenha um feedback visual (escurecer) quando passa o mouse ou
    // clica
    if (shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown) {
      auto bounds = button.getLocalBounds().toFloat();
      g.setColour(juce::Colours::black.withAlpha(0.3f));
      g.fillRoundedRectangle(bounds, 6.0f); // Borda suave ajustada
    }
    // Caso contrário, invisível (não desenha nada)
    return;
  }
  // Lógica Padrão para os outros botões
  auto bounds = button.getLocalBounds().toFloat();
  auto cornerSize = 14.0f;

  if (shouldDrawButtonAsDown || shouldDrawButtonAsHighlighted) {
    g.setColour(
        juce::Colours::black.withAlpha(shouldDrawButtonAsDown ? 0.4f : 0.2f));
  } else {
    g.setColour(backgroundColour);
  }
  g.fillRoundedRectangle(bounds, cornerSize);
}

void TradeLookAndFeel::fillTextEditorBackground(juce::Graphics &g, int width,
                                                int height,
                                                juce::TextEditor &ed) {
  if (ed.hasKeyboardFocus(true)) {
    g.setColour(juce::Colours::black.withAlpha(0.25f));
    g.fillRoundedRectangle(0.0f, 0.0f, (float)width, (float)height, 14.0f);
  }
}

void TradeLookAndFeel::drawTextEditorOutline(juce::Graphics &g, int width,
                                             int height, juce::TextEditor &ed) {
  // No outline drawn to match LoginLookAndFeel
}

void TradeLookAndFeel::drawButtonText(juce::Graphics &g,
                                      juce::TextButton &button, bool, bool) {
  juce::Font font = getTextButtonFont(button, button.getHeight());

  if (button.getName() == "confirmBtn")
    font = font.withStyle(juce::Font::bold).withHeight(13.0f);

  // Não desenha texto para os botões gráficos
  if (button.getName() == "addFilesBtn" || button.getName() == "removeFilesBtn")
    return;

  if (button.getName() == "backBtn")
    font = font.withHeight(12.0f);
  if (button.getName() == "copyBtn")
    font = font.withHeight(12.0f);

  if (button.getName() == "backBtn" && backBtnImage.isValid()) {
    auto bounds = button.getLocalBounds().toFloat();
    // Força opacidade total para garantir visibilidade
    g.setOpacity(1.0f);
    // Aumente o valor de reduced() para diminuir a setinha
    g.drawImage(backBtnImage, bounds.reduced(9).translated(0, -1),
                juce::RectanglePlacement::centred);
    return;
  }

  g.setFont(font);
  juce::Colour textCol = juce::Colours::white.withAlpha(0.9f);
  if (!button.isEnabled())
    textCol = juce::Colours::grey;

  g.setColour(textCol);
  g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(4),
                   juce::Justification::centred, 1);
}

void TradeLookAndFeel::drawLinearSlider(juce::Graphics &g, int x, int y,
                                        int width, int height, float sliderPos,
                                        float, float,
                                        const juce::Slider::SliderStyle,
                                        juce::Slider &) {
  auto trackHeight = 4.0f;
  auto trackY = y + (height - trackHeight) * 0.5f;

  g.setColour(juce::Colours::white.withAlpha(0.1f));
  g.fillRoundedRectangle((float)x, trackY, (float)width, trackHeight, 2.0f);

  g.setColour(juce::Colours::white.withAlpha(0.8f));
  g.fillRoundedRectangle((float)x, trackY, sliderPos - (float)x, trackHeight,
                         2.0f);

  g.setColour(juce::Colours::white);
  g.fillEllipse(sliderPos - 6.0f, trackY + 2.0f - 6.0f, 12.0f, 12.0f);
}

void TradeLookAndFeel::drawTickBox(juce::Graphics &g, juce::Component &,
                                   float x, float y, float w, float h,
                                   bool ticked, bool isEnabled, bool, bool) {
  juce::Rectangle<float> box(x, y + (h - 16) * 0.5f, 16, 16);

  g.setColour(juce::Colours::black.withAlpha(0.5f));
  g.fillRoundedRectangle(box, 3.0f);

  g.setColour(juce::Colours::white.withAlpha(isEnabled ? 0.2f : 0.1f));
  g.drawRoundedRectangle(box, 3.0f, 1.0f);

  if (ticked) {
    g.setColour(isEnabled ? juce::Colours::white : juce::Colours::grey);
    juce::Path p;
    p.startNewSubPath(box.getX() + 3, box.getCentreY());
    p.lineTo(box.getX() + 6, box.getBottom() - 4);
    p.lineTo(box.getRight() - 3, box.getY() + 3);
    g.strokePath(p, juce::PathStrokeType(2.5f));
  }
}

int TradeLookAndFeel::getDefaultScrollbarWidth() { return 5; }

void TradeLookAndFeel::drawScrollbar(
    juce::Graphics &g, juce::ScrollBar &scrollbar, int x, int y, int width,
    int height, bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
    bool isMouseOverScrollbar, bool isMouseDownOnScrollbar) {
  g.fillAll(juce::Colours::transparentBlack);

  juce::Rectangle<int> thumbBounds;
  if (isScrollbarVertical)
    thumbBounds = {x, thumbStartPosition, width, thumbSize};
  else
    thumbBounds = {thumbStartPosition, y, thumbSize, height};

  auto c = thumbBounds.toFloat().getCentre();
  auto w = (float)thumbBounds.getWidth();
  auto h = (float)thumbBounds.getHeight();

  // Se vertical, afinar largura
  if (isScrollbarVertical) {
    w *= 0.5f;
    if (isMouseOverScrollbar || isMouseDownOnScrollbar)
      w *= 1.5f;
  } else {
    h *= 0.5f;
    if (isMouseOverScrollbar || isMouseDownOnScrollbar)
      h *= 1.5f;
  }

  auto rb = juce::Rectangle<float>(w, h).withCentre(c);
  auto cornerSize =
      isScrollbarVertical ? rb.getWidth() * 0.5f : rb.getHeight() * 0.5f;

  juce::Colour thumbCol = juce::Colours::white.withAlpha(0.5f);
  if (isMouseOverScrollbar)
    thumbCol = thumbCol.withAlpha(0.8f);
  if (isMouseDownOnScrollbar)
    thumbCol = juce::Colours::white;

  g.setColour(thumbCol);
  g.fillRoundedRectangle(rb, cornerSize);
}

// ==============================================================================
// IMPLEMENTAÇÃO: TradeFileListModel (ATUALIZADO COM CHECKBOXES)
// ==============================================================================

TradeFileListModel::TradeFileListModel(
    juce::StringArray &data, std::function<void(int)> onPlayClick,
    std::function<bool(int)> isPlayingCallback,
    std::function<juce::AudioThumbnail *(int)> getThumbnailCallback,
    std::function<bool(int)> isSelectedCallback,
    std::function<void(int)> onToggleCallback)
    : listData(data), playCallback(onPlayClick),
      isPlayingCallback(isPlayingCallback),
      getThumbnailCallback(getThumbnailCallback),
      isSelectedCallback(isSelectedCallback),
      onToggleCallback(onToggleCallback) {}

int TradeFileListModel::getNumRows() { return listData.size(); }

void TradeFileListModel::paintListBoxItem(int row, juce::Graphics &g, int w,
                                          int h, bool selected) {
  if (row < 0 || row >= listData.size())
    return;

  if (selected) {
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    g.fillRoundedRectangle(4.0f, 2.0f, (float)w - 8.0f, (float)h - 4.0f, 4.0f);
  }

  int xOffset = 0;

  // Desenha Checkbox se o callback existir (Lista do Parceiro)
  if (isSelectedCallback) {
    bool isChecked = isSelectedCallback(row);

    // --- CORREÇÃO DO ERRO getLookAndFeel() ---
    // Desenhamos a checkbox manualmente aqui para evitar a dependência de
    // Component
    float boxSize = 16.0f;
    float boxX = 10.0f;
    float boxY = (float)(h - boxSize) / 2.0f;
    juce::Rectangle<float> box(boxX, boxY, boxSize, boxSize);

    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(box, 3.0f);

    g.setColour(juce::Colours::white.withAlpha(0.2f));
    g.drawRoundedRectangle(box, 3.0f, 1.0f);

    if (isChecked) {
      g.setColour(juce::Colours::white);
      juce::Path p;
      p.startNewSubPath(box.getX() + 3, box.getCentreY());
      p.lineTo(box.getX() + 6, box.getBottom() - 4);
      p.lineTo(box.getRight() - 3, box.getY() + 3);
      g.strokePath(p, juce::PathStrokeType(2.5f));
    }
    // -----------------------------------------

    xOffset = 30;
  }

  auto playArea = juce::Rectangle<int>(12 + xOffset, (h - 20) / 2, 20, 20);
  bool isPlaying = isPlayingCallback ? isPlayingCallback(row) : false;

  g.setColour(juce::Colours::white.withAlpha(0.9f));
  if (isPlaying) {
    g.fillRect(playArea.reduced(6));
  } else {
    juce::Path p;
    p.addTriangle((float)playArea.getX() + 7, (float)playArea.getY() + 5,
                  (float)playArea.getRight() - 5, (float)playArea.getCentreY(),
                  (float)playArea.getX() + 7, (float)playArea.getBottom() - 5);
    g.fillPath(p);
  }

  auto waveformArea =
      juce::Rectangle<int>(50 + xOffset, 6, w - (60 + xOffset), h - 12);
  g.setColour(juce::Colours::white.withAlpha(0.03f));
  g.fillRoundedRectangle(waveformArea.toFloat(), 4.0f);

  bool drawnWaveform = false;
  if (getThumbnailCallback) {
    auto *thumbnail = getThumbnailCallback(row);
    if (thumbnail && thumbnail->getTotalLength() > 0.0) {
      g.setColour(juce::Colour(0xff00d9ff).withAlpha(0.6f));
      thumbnail->drawChannel(g, waveformArea.reduced(2, 4), 0.0,
                             thumbnail->getTotalLength(), 0, 1.0f);
      drawnWaveform = true;
    }
  }

  if (!drawnWaveform) {
    g.setColour(selected ? juce::Colours::white.withAlpha(0.9f)
                         : juce::Colours::white.withAlpha(0.7f));
    g.setFont(juce::Font(13.0f));
    g.drawText(listData[row], waveformArea.reduced(10, 0),
               juce::Justification::centredLeft, true);
  }
}

void TradeFileListModel::listBoxItemClicked(int row,
                                            const juce::MouseEvent &e) {
  // Clique na Checkbox
  if (onToggleCallback && e.x < 35) {
    onToggleCallback(row);
    return;
  }

  // Clique no Play
  int playBtnStart = (onToggleCallback) ? 40 : 0;
  if (e.x >= playBtnStart && e.x < (playBtnStart + 45) && playCallback) {
    playCallback(row);
  }
}

// ==============================================================================
// CLOUD KIT SELECTOR DIALOG
// ==============================================================================

void TradeComponent::CloudKitSelectorDialog::Node::sortRecursive() {
  struct LocalNodeComparator {
    int compareElements(Node *first, Node *second) {
      if (first->isFolder && !second->isFolder)
        return -1;
      if (!first->isFolder && second->isFolder)
        return 1;
      return first->name.compareIgnoreCase(second->name);
    }
  };

  LocalNodeComparator comp;
  children.sort(comp);
  for (auto *c : children)
    if (c->isFolder)
      c->sortRecursive();
}

void TradeComponent::CloudKitSelectorDialog::Node::setSelectRecursive(
    bool select) {
  isSelected = select;
  for (auto *c : children)
    c->setSelectRecursive(select);
}

void TradeComponent::CloudKitSelectorDialog::Node::collectSelected(
    juce::StringArray &keys, juce::int64 &totalSize) {
  if (!isFolder && isSelected) {
    keys.add(fullPath);
    totalSize += size;
  }
  for (auto *c : children)
    c->collectSelected(keys, totalSize);
}

// --- KitItem (TreeViewItem) ---
void TradeComponent::CloudKitSelectorDialog::KitItem::itemOpennessChanged(
    bool isNowOpen) {
  if (isNowOpen) {
    clearSubItems();
    for (auto *c : node->children)
      addSubItem(new KitItem(c, owner));
  }
}

void TradeComponent::CloudKitSelectorDialog::KitItem::paintItem(
    juce::Graphics &g, int w, int h) {
  if (isSelected())
    g.fillAll(juce::Colours::white.withAlpha(0.05f));

  // Checkbox
  float tickSize = 16.0f;
  owner.getLookAndFeel().drawTickBox(g, owner, 6, (float)(h - tickSize) / 2.0f,
                                     tickSize, tickSize, node->isSelected, true,
                                     false, false);

  int textX = 30;
  if (node->isFolder) {
    if (owner.folderIcon.isValid()) {
      g.drawImageWithin(owner.folderIcon, textX, 2, 16, 16,
                        juce::RectanglePlacement::centred, false);
    } else {
      g.setColour(juce::Colours::orange);
      g.fillPath(
          owner.folderPath,
          juce::AffineTransform::translation((float)textX, 4.0f).scaled(0.8f));
    }
    textX += 22;
  } else {
    textX += 2;
  }

  // Calculate available width for name (total width - indentation - size width
  // - padding)
  int sizeWidth = node->isFolder ? 0 : 60; // Reserve space for size
  int availableWidth = w - textX - sizeWidth - 5;

  g.setColour(juce::Colours::white.withAlpha(0.9f));
  g.setFont(14.0f);
  g.drawText(node->name, textX, 0, availableWidth, h,
             juce::Justification::centredLeft, true);

  if (!node->isFolder) {
    g.setColour(juce::Colours::grey);
    g.setFont(10.0f);
    g.drawText(juce::File::descriptionOfSizeInBytes(node->size), 0, 0, w - 10,
               h, juce::Justification::centredRight, false);
  }
}

void TradeComponent::CloudKitSelectorDialog::KitItem::itemClicked(
    const juce::MouseEvent &e) {
  if (e.x < 26) {
    node->setSelectRecursive(!node->isSelected);
    if (auto *t = getOwnerView())
      t->repaint();
  }
}

// --- CloudKitSelectorDialog Implementation ---
TradeComponent::CloudKitSelectorDialog::CloudKitSelectorDialog(
    CloudflareAPI &a, const juce::String &t,
    std::function<void(const juce::StringArray &, juce::int64)> conf,
    std::function<void()> canc)
    : api(a), authToken(t), onConfirmed(conf), onCancelled(canc) {
  // Load Folder.png dynamically
  juce::File assetsDir = AssetsHelper::findAssetsDirectory();
  folderIcon =
      juce::ImageCache::getFromFile(assetsDir.getChildFile("Folder.png"));
  bgImage =
      juce::ImageCache::getFromFile(assetsDir.getChildFile("TRADEpup.png"));

  folderPath.addRectangle(0, 2, 20, 14);
  folderPath.startNewSubPath(0, 2);
  folderPath.lineTo(8, 2);
  folderPath.lineTo(10, 0);
  folderPath.lineTo(20, 0);

  addAndMakeVisible(titleLabel);
  titleLabel.setText("Selecione Drum Kits da Nuvem",
                     juce::dontSendNotification);
  titleLabel.setFont(18.0f);
  titleLabel.setJustificationType(juce::Justification::centred);

  addAndMakeVisible(selectBtn);
  selectBtn.setButtonText("Selecionar");
  selectBtn.setColour(juce::TextButton::buttonColourId,
                      juce::Colours::transparentBlack);
  selectBtn.setColour(juce::TextButton::textColourOffId,
                      juce::Colours::white.withAlpha(0.5f));
  selectBtn.onClick = [this] {
    juce::StringArray k;
    juce::int64 s = 0;
    if (rootNode)
      rootNode->collectSelected(k, s);
    if (onConfirmed)
      onConfirmed(k, s);
  };

  addAndMakeVisible(cancelBtn);
  cancelBtn.setButtonText("Cancelar");
  cancelBtn.setColour(juce::TextButton::buttonColourId,
                      juce::Colours::transparentBlack);
  cancelBtn.setColour(juce::TextButton::textColourOffId,
                      juce::Colours::white.withAlpha(0.5f));
  cancelBtn.onClick = [this] {
    if (onCancelled)
      onCancelled();
  };

  addAndMakeVisible(statusLabel);
  statusLabel.setColour(juce::Label::textColourId, juce::Colours::grey);
  statusLabel.setJustificationType(juce::Justification::centred);

  addAndMakeVisible(tree);
  tree.setRootItemVisible(false);
  tree.setDefaultOpenness(true);
  tree.setIndentSize(15);
  tree.setColour(juce::TreeView::backgroundColourId,
                 juce::Colours::transparentBlack);

  loadFiles();
}

TradeComponent::CloudKitSelectorDialog::~CloudKitSelectorDialog() {
  tree.setRootItem(nullptr);
}

void TradeComponent::CloudKitSelectorDialog::paint(juce::Graphics &g) {
  if (bgImage.isValid()) {
    g.drawImage(bgImage, getLocalBounds().toFloat(),
                juce::RectanglePlacement::stretchToFit);
  } else {
    g.fillAll(juce::Colour(0xff121418));
    g.setColour(juce::Colours::white.withAlpha(0.1f));
    g.drawRect(getLocalBounds(), 1);
  }
}

void TradeComponent::CloudKitSelectorDialog::resized() {
  auto b = getLocalBounds().reduced(10);
  titleLabel.setBounds(b.removeFromTop(30));
  auto footer = b.removeFromBottom(80);
  selectBtn.setBounds(footer.removeFromRight(100));
  cancelBtn.setBounds(footer.removeFromLeft(100));
  statusLabel.setBounds(b.getCentreX() - 100, b.getCentreY() - 10, 200, 20);

  tree.setBounds(b.reduced(0, 10));

  // Ajuste fino dos botões (Mais centralizados e um pouco mais para cima)
  // Matching manual background drawing in 400x450 stretched ratio.
  // Previous Y was ~425. New Y = 390 (Higher).
  // Previous Gap was 20. New positions separate them significantly.

  cancelBtn.setBounds(40, 379, 77, 38);
  selectBtn.setBounds(274, 379, 88, 38);
}

void TradeComponent::CloudKitSelectorDialog::loadFiles() {
  statusLabel.setText("Carregando biblioteca...", juce::dontSendNotification);
  statusLabel.setVisible(true);

  api.listUserFiles(authToken,
                    [this](bool s,
                           const juce::Array<CloudflareAPI::CloudAsset> &assets,
                           juce::String) {
                      juce::MessageManager::callAsync([this, s, assets]() {
                        statusLabel.setVisible(false);
                        if (s)
                          buildTree(assets);
                        else
                          statusLabel.setText("Erro ao carregar.",
                                              juce::dontSendNotification);
                      });
                    });
}

void TradeComponent::CloudKitSelectorDialog::buildTree(
    const juce::Array<CloudflareAPI::CloudAsset> &assets) {
  rootNode = std::make_unique<Node>();
  rootNode->isFolder = true;

  auto userInfo = api.getUserInfoFromToken(authToken);
  juce::String prefix = "users/" + userInfo.uid + "/Kits/";

  std::map<juce::String, Node *> pathMap;
  pathMap[""] = rootNode.get();

  for (const auto &a : assets) {
    if (a.key.contains(".DS_Store"))
      continue;

    juce::String relPath = a.key;
    if (relPath.startsWith(prefix))
      relPath = relPath.substring(prefix.length());

    juce::StringArray parts;
    parts.addTokens(relPath, "/", "");
    Node *current = rootNode.get();
    juce::String buildPath = "";

    for (int i = 0; i < parts.size(); ++i) {
      bool isFile = (i == parts.size() - 1) && !a.key.endsWith("/.keep");
      juce::String pName = parts[i];
      buildPath += pName + (isFile ? "" : "/");

      if (pathMap.find(buildPath) == pathMap.end()) {
        auto *n = new Node();
        n->name = pName;
        n->isFolder = !isFile;
        n->fullPath = a.key;
        n->parent = current;
        if (isFile)
          n->size = a.size;

        current->children.add(n);
        pathMap[buildPath] = n;
        current = n;
      } else {
        current = pathMap[buildPath];
      }
    }
  }

  rootNode->sortRecursive();
  tree.setRootItem(new KitItem(rootNode.get(), *this));
}

// ==============================================================================
// RECEIVE QUOTA DIALOG (Mantido mas não utilizado na nova lógica)
// ==============================================================================

class TradeComponent::ReceiveQuotaDialog::ItemComp : public juce::Component {
public:
  ItemComp(ReceiveQuotaDialog &o, int i) : owner(o), index(i) {
    btn.setButtonText(owner.items[i].path);
    btn.setToggleState(true, juce::dontSendNotification);
    btn.onClick = [this] {
      owner.items[index].selected = btn.getToggleState();
      owner.calculate();
    };
    btn.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
    btn.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff00d9ff));
    addAndMakeVisible(btn);
  }
  void resized() override { btn.setBounds(getLocalBounds()); }
  juce::ToggleButton btn;
  ReceiveQuotaDialog &owner;
  int index;
};

TradeComponent::ReceiveQuotaDialog::ReceiveQuotaDialog(
    const juce::StringArray &f, float pSize, float avail,
    std::function<void(const juce::StringArray &)> ok,
    std::function<void()> canc)
    : totalSizeMB(pSize / (1024 * 1024)), limitMB(avail), onConfirmed(ok),
      onCancelled(canc) {
  estimatedSizePerFile = f.isEmpty() ? 0 : totalSizeMB / f.size();
  for (auto &s : f)
    items.push_back({s, true});

  addAndMakeVisible(titleLabel);
  titleLabel.setText("Armazenamento Insuficiente", juce::dontSendNotification);
  titleLabel.setFont(juce::Font(18.0f, juce::Font::bold));
  titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xffff5555));
  titleLabel.setJustificationType(juce::Justification::centred);

  addAndMakeVisible(infoLabel);
  infoLabel.setText("Selecione os arquivos para caber no seu plano:",
                    juce::dontSendNotification);
  infoLabel.setJustificationType(juce::Justification::centred);

  addAndMakeVisible(usageLabel);
  usageLabel.setJustificationType(juce::Justification::centred);

  addAndMakeVisible(confirmBtn);
  confirmBtn.setButtonText("Confirmar");
  confirmBtn.onClick = [this] {
    juce::StringArray res;
    for (auto &i : items)
      if (i.selected)
        res.add(i.path);
    if (onConfirmed)
      onConfirmed(res);
  };

  addAndMakeVisible(cancelBtn);
  cancelBtn.setButtonText("Cancelar");
  cancelBtn.onClick = [this] {
    if (onCancelled)
      onCancelled();
  };

  listContainer = std::make_unique<juce::Component>();
  int h = 30;
  for (size_t i = 0; i < items.size(); ++i) {
    auto *ic = new ItemComp(*this, (int)i);
    listContainer->addAndMakeVisible(ic);
    ic->setBounds(10, (int)i * h, 380, h);
  }
  listContainer->setSize(380, (int)items.size() * h);
  viewport.setViewedComponent(listContainer.get(), false);
  addAndMakeVisible(viewport);

  calculate();
}

void TradeComponent::ReceiveQuotaDialog::calculate() {
  float selectedMB = 0;
  for (auto &i : items)
    if (i.selected)
      selectedMB += estimatedSizePerFile;

  isOverLimit = selectedMB > limitMB;
  confirmBtn.setEnabled(!isOverLimit);

  juce::String txt = "Selecionado: " + juce::String(selectedMB, 1) +
                     " MB / Livre: " + juce::String(limitMB, 1) + " MB";
  usageLabel.setText(txt, juce::dontSendNotification);
  usageLabel.setColour(juce::Label::textColourId,
                       isOverLimit ? juce::Colours::red
                                   : juce::Colours::lightgreen);
}

void TradeComponent::ReceiveQuotaDialog::paint(juce::Graphics &g) {
  g.fillAll(juce::Colour(0xff1e1e1e));
  g.setColour(juce::Colours::white.withAlpha(0.2f));
  g.drawRect(getLocalBounds(), 1);
}

void TradeComponent::ReceiveQuotaDialog::resized() {
  auto b = getLocalBounds().reduced(20);
  titleLabel.setBounds(b.removeFromTop(30));
  infoLabel.setBounds(b.removeFromTop(20));
  usageLabel.setBounds(b.removeFromTop(20));

  auto footer = b.removeFromBottom(40);
  confirmBtn.setBounds(footer.removeFromRight(120));
  cancelBtn.setBounds(footer.removeFromLeft(100));

  viewport.setBounds(b.reduced(0, 10));
}

// ==============================================================================
// OVERLAYS (ESTÉTICA MODERNA)
// ==============================================================================

// --- BLOCK OVERLAY ---
TradeComponent::SecurityBlockOverlay::SecurityBlockOverlay() {
  iconPath.addEllipse(0, 0, 40, 40);
  iconPath.addRectangle(12, 12, 16, 16);
}

void TradeComponent::SecurityBlockOverlay::setCustomImage(
    const juce::Image &img) {
  customImage = img;
  repaint();
}

void TradeComponent::SecurityBlockOverlay::paint(juce::Graphics &g) {
  g.fillAll(juce::Colours::black.withAlpha(0.2f));

  auto bounds = getLocalBounds();
  auto c = bounds.getCentre();
  juce::Rectangle<int> panel;
  if (customImage.isValid()) {
    panel = bounds.withSizeKeepingCentre(700, 500);
    g.drawImage(customImage, panel.toFloat(),
                juce::RectanglePlacement::stretchToFit);
  } else {
    panel = bounds.withSizeKeepingCentre(500, 260);
    g.setColour(juce::Colour(0xff2a1111).withAlpha(0.9f));
    g.fillRoundedRectangle(panel.toFloat(), 16.0f);
    g.setColour(juce::Colour(0xffff4444).withAlpha(0.4f));
    g.drawRoundedRectangle(panel.toFloat(), 16.0f, 2.0f);

    g.setColour(juce::Colour(0xffff4444));
    auto iconArea =
        panel.toFloat().withSizeKeepingCentre(60, 60).translated(0, -70);
    g.fillEllipse(iconArea);

    g.setColour(juce::Colours::white);
    g.fillRect(iconArea.reduced(22));
  }

  g.setColour(juce::Colours::white);
  g.setFont(juce::Font(24.0f, juce::Font::bold));
  g.drawText("GRAVACAO DETECTADA", panel.translated(0, 5),
             juce::Justification::centred);

  g.setFont(16.0f);
  g.setColour(juce::Colours::lightgrey);
  juce::String msg =
      "O aplicativo " + appName +
      " esta tentando gravar a tela.\n"
      "Para proteger a exclusividade dos Drum Kits, a troca foi bloqueada.\n"
      "Feche o programa para continuar.";
  g.drawText(msg, panel.reduced(40, 0).translated(0, 50),
             juce::Justification::centred, true);
}

// --- WARNING OVERLAY (DISCORD) ---
TradeComponent::SecurityWarningOverlay::SecurityWarningOverlay() {
  iconPath.addRoundedRectangle(0, 0, 50, 35, 4.0f);
  iconPath.startNewSubPath(15, 42);
  iconPath.lineTo(35, 42);
  iconPath.startNewSubPath(25, 35);
  iconPath.lineTo(25, 42);

  trustBtn.setButtonText("Entendo o Risco");
  trustBtn.setColour(juce::TextButton::buttonColourId,
                     juce::Colours::transparentBlack);

  addAndMakeVisible(trustBtn);
}

void TradeComponent::SecurityWarningOverlay::setCustomImage(
    const juce::Image &img) {
  customImage = img;
  repaint();
}

void TradeComponent::SecurityWarningOverlay::paint(juce::Graphics &g) {
  g.fillAll(juce::Colours::black.withAlpha(0.2f));

  auto c = getLocalBounds().getCentre();
  juce::Rectangle<int> panel;
  if (customImage.isValid()) {
    panel = getLocalBounds().withSizeKeepingCentre(700, 500);
    g.drawImage(customImage, panel.toFloat(),
                juce::RectanglePlacement::stretchToFit);
  } else {
    panel = getLocalBounds().withSizeKeepingCentre(550, 320);
    g.setColour(juce::Colour(0xff2a2510).withAlpha(0.9f));
    g.fillRoundedRectangle(panel.toFloat(), 16.0f);
    g.setColour(juce::Colour(0xffffaa00).withAlpha(0.5f));
    g.drawRoundedRectangle(panel.toFloat(), 16.0f, 2.0f);

    g.setColour(juce::Colour(0xffffaa00));
    juce::Path p = iconPath;
    auto pBounds = p.getBounds();
    p.applyTransform(juce::AffineTransform::translation(
        c.x - pBounds.getWidth() / 2, panel.getY() + 40));
    g.strokePath(p, juce::PathStrokeType(3.0f));
  }

  g.setColour(juce::Colours::white);
  g.setFont(juce::Font(22.0f, juce::Font::bold));

  juce::String title = isDiscord ? "Compartilhamento de Tela (Discord)"
                                 : "Compartilhamento Detectado";
  g.drawText(title, panel.translated(0, -10), juce::Justification::centred);

  g.setFont(15.0f);
  g.setColour(juce::Colours::lightgrey);

  juce::String msg;
  if (isDiscord) {
    msg = "Detectamos que o Discord esta aberto e possivelmente transmitindo.\n"
          "Compartilhar Kits exclusivos viola as regras de uso.\n\n"
          "Recomendamos encerrar a transmissao antes de continuar.";
  } else {
    msg = "O aplicativo " + appName +
          " esta compartilhando sua tela.\n"
          "Tenha cuidado ao exibir seus arquivos exclusivos.";
  }

  g.drawText(msg, panel.reduced(50, 0).translated(0, 50),
             juce::Justification::centred, true);
}

void TradeComponent::SecurityWarningOverlay::resized() {
  auto c = getLocalBounds().getCentre();
  int h = customImage.isValid() ? 500 : 320;
  // Botão deve ficar DENTRO da imagem.
  // Subindo mais o botão para garantir que fique no visual da imagem 700x500.
  // Ajuste fino: Mais para cima.
  int y = c.y + h / 2 - 155;
  trustBtn.setBounds(c.x - 70, y, 140, 40);
}

// --- SUCCESS OVERLAY ---
TradeComponent::SuccessOverlay::SuccessOverlay() {
  okButton.setButtonText("Concluir");
  okButton.setColour(juce::TextButton::buttonColourId,
                     juce::Colour(0xff2ea043));
  addAndMakeVisible(okButton);
}
void TradeComponent::SuccessOverlay::paint(juce::Graphics &g) {
  g.fillAll(juce::Colours::black.withAlpha(0.85f));
  auto panel = getLocalBounds().withSizeKeepingCentre(400, 250).toFloat();

  g.setColour(juce::Colour(0xff121814));
  g.fillRoundedRectangle(panel, 12.0f);
  g.setColour(juce::Colour(0xff2ea043));
  g.drawRoundedRectangle(panel, 12.0f, 2.0f);

  juce::Path p;
  float cx = panel.getCentreX();
  float cy = panel.getCentreY() - 20;
  p.startNewSubPath(cx - 20, cy);
  p.lineTo(cx - 5, cy + 15);
  p.lineTo(cx + 25, cy - 15);

  g.setColour(juce::Colours::green);
  g.strokePath(p, juce::PathStrokeType(4.0f));

  g.setColour(juce::Colours::white);
  g.setFont(24.0f);
  g.drawText("Troca Realizada!", panel.translated(0, 30),
             juce::Justification::centred);
}
void TradeComponent::SuccessOverlay::resized() {
  okButton.setBounds(getLocalBounds().getCentreX() - 60,
                     getLocalBounds().getCentreY() + 60, 120, 35);
}

// --- PLAN RESTRICTION OVERLAY ---
TradeComponent::PlanRestrictionOverlay::PlanRestrictionOverlay() {
  upgradeBtn.setButtonText("Entendi");
  upgradeBtn.setColour(juce::TextButton::buttonColourId,
                       juce::Colour(0xffd48806)); // Gold
  upgradeBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
  addAndMakeVisible(upgradeBtn);

  closeBtn.setButtonText("X");
  closeBtn.setColour(juce::TextButton::buttonColourId,
                     juce::Colours::transparentBlack);
  addAndMakeVisible(closeBtn);

  // Ícone de Cadeado (Fallback)
  lockIconPath.addRoundedRectangle(12, 18, 26, 22, 2.0f);
  lockIconPath.startNewSubPath(16, 18);
  lockIconPath.lineTo(16, 12);
  lockIconPath.quadraticTo(25, 4, 34, 12);
  lockIconPath.lineTo(34, 18);
}

void TradeComponent::PlanRestrictionOverlay::setCustomImage(
    const juce::Image &img) {
  customImage = img;
  repaint();
}

void TradeComponent::PlanRestrictionOverlay::paint(juce::Graphics &g) {
  g.fillAll(juce::Colours::black.withAlpha(0.9f)); // Backdrop escuro

  auto bounds = getLocalBounds();
  juce::Rectangle<float> panel;

  if (customImage.isValid()) {
    panel = bounds.withSizeKeepingCentre(700, 500).toFloat();
    g.drawImage(customImage, panel, juce::RectanglePlacement::stretchToFit);
  } else {
    panel = bounds.withSizeKeepingCentre(500, 350).toFloat();
    g.setColour(juce::Colour(0xff121212));
    g.fillRoundedRectangle(panel, 16.0f);

    g.setColour(juce::Colour(0xffd48806).withAlpha(0.3f)); // Borda Gold Suave
    g.drawRoundedRectangle(panel, 16.0f, 2.0f);

    // Fallback: Ícone e Texto Padrão
    juce::Path p = lockIconPath;
    auto pBounds = p.getBounds();
    p.applyTransform(juce::AffineTransform::scale(2.0f).translated(
        panel.getCentreX() - pBounds.getWidth(), panel.getY() + 50));

    g.setColour(juce::Colour(0xffd48806));
    g.strokePath(p, juce::PathStrokeType(3.0f));

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(24.0f, juce::Font::bold));
    g.drawText("Funcionalidade Exclusiva", panel.translated(0, -40),
               juce::Justification::centred);

    g.setFont(16.0f);
    g.setColour(juce::Colours::lightgrey);
    juce::String msg =
        "A Troca Segura de Kits esta disponivel a partir do plano Producer.\n\n"
        "Garanta a seguranca dos seus arquivos e acesse\n"
        "ferramentas profissionais exclusivas.";
    g.drawText(msg, panel.reduced(40, 0).translated(0, 40),
               juce::Justification::centred, true);
  }
}

void TradeComponent::PlanRestrictionOverlay::resized() {
  int w = customImage.isValid() ? 700 : 500;
  int h = customImage.isValid() ? 500 : 350;
  auto panel = getLocalBounds().withSizeKeepingCentre(w, h);

  // Posicionamento relativo ao tamanho do painel
  // Subindo o botão para garantir que fique dentro da área da imagem
  // Ajuste fino: Mais para cima.
  upgradeBtn.setBounds(panel.getCentreX() - 80, panel.getBottom() - 180, 160,
                       40);
  closeBtn.setBounds(panel.getRight() - 60, panel.getY() + 20, 30,
                     30); // Ajuste fino no X tbm
}

// ==============================================================================
// TRADE UPLOAD OVERLAY IMPLEMENTATION
// ==============================================================================

TradeUploadOverlay::TradeUploadOverlay() {
  // SVG Icon "Loading" ou similar desenhado via code
  juce::Path p;
  // Simple ring path
  p.addCentredArc(16.0f, 16.0f, 12.0f, 12.0f, 0.0f,
                  juce::MathConstants<float>::twoPi * 0.85f, true);
  loadingIcon = std::make_unique<juce::DrawablePath>();
  static_cast<juce::DrawablePath *>(loadingIcon.get())->setPath(p);
  static_cast<juce::DrawablePath *>(loadingIcon.get())
      ->setStrokeType(juce::PathStrokeType(3.0f));
  static_cast<juce::DrawablePath *>(loadingIcon.get())
      ->setFill(juce::Colours::transparentBlack);
  static_cast<juce::DrawablePath *>(loadingIcon.get())
      ->setStrokeFill(juce::FillType(juce::Colours::white));

  setVisible(false);
  setInterceptsMouseClicks(false, false);
}

void TradeUploadOverlay::showLoading(const juce::String &msg, float progress) {
  message = msg;
  currentProgress = progress;
  isSpinning = true;
  setVisible(true);
  startTimerHz(60); // 60 FPS rotation
  repaint();
}

void TradeUploadOverlay::updateProgress(float progress,
                                        const juce::String &msg) {
  if (msg.isNotEmpty())
    message = msg;
  currentProgress = progress;
  repaint();
}

void TradeUploadOverlay::hide() {
  isSpinning = false;
  stopTimer();
  setVisible(false);
}

void TradeUploadOverlay::timerCallback() {
  if (isSpinning) {
    rotationAngle += 0.15f;
    if (rotationAngle > juce::MathConstants<float>::twoPi)
      rotationAngle -= juce::MathConstants<float>::twoPi;
    repaint();
  }
}

void TradeUploadOverlay::paint(juce::Graphics &g) {
  g.fillAll(juce::Colours::black.withAlpha(0.8f)); // Dark background

  auto area = getLocalBounds().toFloat();
  // Draw Icon
  if (loadingIcon) {
    auto iconArea = area.removeFromLeft(40.0f).reduced(4.0f);
    // Apply rotation
    auto pivot = iconArea.getCentre();
    auto transform =
        juce::AffineTransform::rotation(rotationAngle, pivot.x, pivot.y);

    std::unique_ptr<juce::Drawable> d(loadingIcon->createCopy());
    d->setTransform(transform);
    d->draw(g, 1.0f, transform);
  }

  // Draw Text
  g.setColour(juce::Colours::white);
  g.setFont(juce::Font(14.0f, juce::Font::bold));
  g.drawText(message, area.removeFromTop(area.getHeight() / 2),
             juce::Justification::centredLeft, true);

  // Draw Progress Bar
  if (currentProgress >= 0.0f) {
    auto barArea = area.reduced(10.0f, 5.0f).removeFromBottom(6.0f); // Thin bar
    g.setColour(juce::Colours::white.withAlpha(0.2f));
    g.fillRoundedRectangle(barArea, 3.0f);

    g.setColour(juce::Colour(0xff00ff88)); // Green/Cyan
    g.fillRoundedRectangle(
        barArea.removeFromLeft(barArea.getWidth() * currentProgress), 3.0f);
  }
}

// ==============================================================================
// MAIN TRADE COMPONENT LOGIC
// ==============================================================================

TradeComponent::TradeComponent(CloudflareAPI &a, juce::AudioDeviceManager &dm,
                               const juce::String &token)
    : api(a), audioDeviceManager(dm), authToken(token) {
  setLookAndFeel(&customLookAndFeel);

  auto userInfo = api.getUserInfoFromToken(authToken);
  myRealName =
      userInfo.displayName.isNotEmpty() ? userInfo.displayName : "Usuario";
  if (userInfo.photoURL.isNotEmpty())
    downloadAvatar(userInfo.photoURL, false);

  // Load Prancheta 4.png dynamically
  juce::File assetsDir = AssetsHelper::findAssetsDirectory();
  backgroundImage =
      juce::ImageCache::getFromFile(assetsDir.getChildFile("Prancheta 4.png"));
  tradeBackgroundImage =
      juce::ImageCache::getFromFile(assetsDir.getChildFile("TRADE.png"));

  // Load Custom Overlay Images
  auto blockImg =
      juce::ImageCache::getFromFile(assetsDir.getChildFile("block.png"));
  auto waningImg =
      juce::ImageCache::getFromFile(assetsDir.getChildFile("waning.png"));

  if (blockImg.isValid()) {
    blockOverlay.setCustomImage(blockImg);
    // O usuário pediu "block.png <- para mensagens de poupup de bloqueio".
    // A restrição de plano também é um bloqueio.
    planRestrictionOverlay.setCustomImage(blockImg);
  }

  if (waningImg.isValid()) {
    warningOverlay.setCustomImage(waningImg);
  }

  audioPlayer = std::make_unique<AudioPlayerComponent>(audioDeviceManager);
  addChildComponent(audioPlayer.get());
  waveformFormatManager.registerBasicFormats();
  waveformThumbnailCache = std::make_unique<juce::AudioThumbnailCache>(20);

  // Initialize upload manager with 3 concurrent uploads
  uploadManager = std::make_unique<TradeUploadManager>(3);
  uploadManager->addChangeListener(this);

  // Load Knob.png
  juce::File knobFile = assetsDir.getChildFile("Knob.png");
  if (knobFile.existsAsFile()) {
    customLookAndFeel.knobImage = juce::ImageCache::getFromFile(knobFile);
  } else {
    // Tenta fallback em SVGFILES/Knob.png se existir
    knobFile = assetsDir.getChildFile("SVGFILES").getChildFile("Knob.png");
    if (knobFile.existsAsFile()) {
      customLookAndFeel.knobImage = juce::ImageCache::getFromFile(knobFile);
    }
  }

  // Load setaesquerda.png
  juce::File backFile = assetsDir.getChildFile("setaesquerda.png");
  if (backFile.existsAsFile()) {
    customLookAndFeel.backBtnImage = juce::ImageCache::getFromFile(backFile);
  }

  // --------------------------------

  backBtn.setName("backBtn");
  backBtn.setButtonText(
      ""); // Se a imagem falhar, não terá texto? Melhor "back" fallback?
  // O drawButtonText desenha texto se image inválida.
  // Vamos deixar vazio pois em produção deve ter imagem.

  copyCodeBtn.setName(
      "copyCodeBtn"); // Garante nome para referência se precisar
  copyCodeBtn.setButtonText("Copiar");

  headerVolumeKnob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
  headerVolumeKnob.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
  headerVolumeKnob.setRange(0.0, 1.0, 0.01);
  headerVolumeKnob.setValue(0.5); // Center = -6dB
  headerVolumeKnob.onValueChange = [this] {
    if (audioPlayer) {
      audioPlayer->setGain((float)headerVolumeKnob.getValue());
    }
    // Atualiza label dB
    float val = (float)headerVolumeKnob.getValue();
    float db = juce::Decibels::gainToDecibels(val);
    juce::String dbText =
        (val <= 0.001f) ? "-inf"
                        : ((db > 0 ? "+" : "") + juce::String(db, 1) + " dB");
    dbDisplayLabel.setText(dbText, juce::dontSendNotification);
  };
  addChildComponent(headerVolumeKnob);

  // --- CONFIGURAÇÃO DO LABEL DE VOLUME (DB) ---
  dbDisplayLabel.setText(
      "-6.0 dB",
      juce::dontSendNotification); // Valor inicial aprox para 0.5 (-6dB)
  dbDisplayLabel.setFont(juce::Font(12.0f, juce::Font::bold));
  dbDisplayLabel.setColour(juce::Label::textColourId, juce::Colours::white);
  dbDisplayLabel.setJustificationType(juce::Justification::centred);
  addChildComponent(dbDisplayLabel);

  // Força atualização inicial
  // Vamos chamar direto:
  headerVolumeKnob.onValueChange();

  secureLocalTempFolder =
      juce::File::getSpecialLocation(juce::File::tempDirectory)
          .getChildFile("KitSyncSafe_" + juce::Uuid().toString());
  if (!secureLocalTempFolder.exists())
    secureLocalTempFolder.createDirectory();

  addAndMakeVisible(subtitleLabel);
  subtitleLabel.setText("Troque drum kits de forma segura",
                        juce::dontSendNotification);
  subtitleLabel.setJustificationType(juce::Justification::centred);
  subtitleLabel.setColour(juce::Label::textColourId,
                          juce::Colours::white.withAlpha(0.5f));

  addAndMakeVisible(createTitleLabel);
  createTitleLabel.setText("Criar Sala", juce::dontSendNotification);
  createTitleLabel.setFont(juce::Font(22.0f, juce::Font::bold)); // Aumentado

  addAndMakeVisible(createDescLabel);
  createDescLabel.setText("Crie um codigo unico", juce::dontSendNotification);
  createDescLabel.setFont(15.0f); // Aumentado
  createDescLabel.setColour(juce::Label::textColourId, juce::Colours::grey);

  addAndMakeVisible(proPlanLabel);
  proPlanLabel.setText(
      juce::String::fromUTF8("Disponível a partir do Plano Producer."),
      juce::dontSendNotification);
  proPlanLabel.setColour(juce::Label::textColourId,
                         juce::Colours::white.withAlpha(0.5f));
  proPlanLabel.setFont(14.0f); // Aumentado
  proPlanLabel.setJustificationType(juce::Justification::centred);

  addAndMakeVisible(createBtn);
  createBtn.setColour(juce::TextButton::buttonColourId,
                      juce::Colours::transparentBlack);
  createBtn.onClick = [this] { createRoom(); };

  // --- RESTRIÇÃO DE PLANO V2 (ROBUSTA) ---
  // O plano Iniciante (ID 1) não pode usar a funcionalidade de Trocas.
  // Bloqueamos tanto a criação quanto a entrada em salas.
  if (userInfo.planId == "1") {
    // Bloqueio de UI
    createBtn.setEnabled(false);
    joinBtn.setEnabled(false);
    codeEditor.setEnabled(false);
    codeEditor.setText("Plano Producer"); // Mensagem discreta no input

    proPlanLabel.setVisible(true); // Exibe aviso
  } else {
    createBtn.setEnabled(true);
    joinBtn.setEnabled(true);
    codeEditor.setEnabled(true);
    proPlanLabel.setVisible(false);
  }

  addAndMakeVisible(joinTitleLabel);
  joinTitleLabel.setText("Entrar", juce::dontSendNotification);
  joinTitleLabel.setFont(juce::Font(22.0f, juce::Font::bold)); // Aumentado

  addAndMakeVisible(joinDescLabel);
  joinDescLabel.setText("Digite o codigo", juce::dontSendNotification);
  joinDescLabel.setFont(15.0f); // Aumentado
  joinDescLabel.setColour(juce::Label::textColourId, juce::Colours::grey);

  addAndMakeVisible(codeEditor);
  codeEditor.setJustification(juce::Justification::centred);
  codeEditor.setTextToShowWhenEmpty("ABC-123",
                                    juce::Colours::grey.withAlpha(0.4f));
  codeEditor.setColour(juce::TextEditor::backgroundColourId,
                       juce::Colours::transparentBlack);
  codeEditor.setColour(juce::TextEditor::outlineColourId,
                       juce::Colours::transparentBlack);
  codeEditor.setColour(juce::TextEditor::focusedOutlineColourId,
                       juce::Colours::white.withAlpha(0.12f));

  addAndMakeVisible(joinBtn);
  joinBtn.setColour(juce::TextButton::buttonColourId,
                    juce::Colours::transparentBlack);
  joinBtn.onClick = [this] { joinRoom(); };

  addChildComponent(backBtn);
  backBtn.onClick = [this] { leaveRoom(); };
  addChildComponent(roomCodeLabel);
  addChildComponent(copyCodeBtn);
  copyCodeBtn.onClick = [this] {
    juce::SystemClipboard::copyTextToClipboard(currentRoomId);
  };

  addChildComponent(myNameLabel);
  myNameLabel.setFont(juce::Font(16.0f, juce::Font::bold));
  addChildComponent(myOfferTitleLabel);
  myOfferTitleLabel.setText("MINHA OFERTA", juce::dontSendNotification);
  myOfferTitleLabel.setFont(10.0f);
  myOfferTitleLabel.setColour(juce::Label::textColourId, juce::Colours::grey);

  addChildComponent(uploadFolderBtn);
  // -- ALTERE A COR AQUI --
  // Você pode mudar o código hexadecimal 0xff222222 para a cor que desejar.
  // Exemplo: 0xffFF0000 (Vermelho), 0xff00FF00 (Verde), 0xff0000FF (Azul)
  uploadFolderBtn.setColour(juce::TextButton::buttonColourId,
                            juce::Colour(0xff222222));
  uploadFolderBtn.setButtonText("+ Carregar Drum Kit (Nuvem)");
  uploadFolderBtn.onClick = [this] {
    auto *dialog = new CloudKitSelectorDialog(
        api, authToken,
        [this](const juce::StringArray &keys, juce::int64 size) {
          // Adiciona à lista existente
          isUsingCloudFiles = true;
          // Se já tem, adiciona. Se não, cria.
          // Aqui a lógica original substituía tudo. Vamos MANTER e ADICIONAR se
          // for via botão +, mas o botão original "Carregar" pode substituir se
          // estiver vazio? O usuário pediu "1 para adicionar MAIS arquivos".
          // Então vamos APPEND.

          for (auto &k : keys) {
            // Evita duplicatas simples
            if (!myFullPaths.contains(k)) {
              myFileNames.add(k.substring(k.lastIndexOfChar('/') + 1));
              myFullPaths.add(k);
              selectedCloudKeys.add(k);          // Mantém rastreio
              myFileSelections.push_back(false); // Nova seleção
            }
          }

          // Recalcular tamanho total (simplificado)
          myFolderSizeBytes += size; // Soma tamanho

          myFilesList.updateContent();
          updateUIState();
          linkCloudFilesToTrade();

          if (auto *c = findChildWithID("CloudSelector")) {
            removeChildComponent(c);
            delete c;
          }
        },
        [this] {
          if (auto *c = findChildWithID("CloudSelector")) {
            removeChildComponent(c);
            delete c;
          }
        });
    dialog->setComponentID("CloudSelector");
    addAndMakeVisible(dialog);
    dialog->centreWithSize(400, 450);
  };

  setupStatLabel(myStatsFolderSizeLabel, myStatsFolderSizeValue, "TAMANHO",
                 "0 MB", juce::Colours::white);
  setupStatLabel(myStatsStatusLabel, myStatsStatusValue, "STATUS", "Pendente",
                 juce::Colours::white);
  setupStatLabel(myStatsStorageLabel, myStatsStorageValue, "ARMAZENAMENTO",
                 "...", juce::Colours::white);

  // Configurações dos botões + e -
  addChildComponent(addFilesBtn);
  addFilesBtn.setName("addFilesBtn");
  addFilesBtn.onClick = [this] {
    // Reusa a lógica do uploadFolderBtn mas garante que adiciona
    // FIX: Só permite clicar se tiver parceiro (redundância de segurança)
    if (partnerRealName.isNotEmpty())
      uploadFolderBtn.triggerClick();
  };

  addChildComponent(removeFilesBtn);
  removeFilesBtn.setName("removeFilesBtn");
  removeFilesBtn.onClick = [this] { removeSelectedUserFiles(); };

  // Lista do usuário (AGORA COM CHECKBOX)
  myModel = std::make_unique<TradeFileListModel>(
      myFileNames, [this](int r) { previewMyFile(r); },
      [this](int r) {
        return isCurrentlyPlaying && currentlyPlayingIndex == r &&
               !isPlayingPartnerFile;
      },
      [this](int r) {
        return (r < myFileThumbnails.size()) ? myFileThumbnails[r].get()
                                             : nullptr;
      },
      // Callback: Is Selected?
      [this](int r) {
        if (r >= 0 && r < myFileSelections.size())
          return (bool)myFileSelections[r];
        return false;
      },
      // Callback: Toggle Selection
      [this](int r) {
        if (r >= 0 && r < myFileSelections.size()) {
          myFileSelections[r] = !myFileSelections[r];
          myFilesList.repaintRow(r);
        }
      });
  myFilesList.setModel(myModel.get());
  myFilesList.setRowHeight(40);
  myFilesList.setColour(juce::ListBox::backgroundColourId,
                        juce::Colours::transparentBlack);
  addChildComponent(myFilesList);

  addChildComponent(uploadOverlay); // Add Overlay

  addChildComponent(partnerNameLabel);
  partnerNameLabel.setText("Parceiro", juce::dontSendNotification);
  partnerNameLabel.setFont(juce::Font(16.0f, juce::Font::bold));

  addChildComponent(partnerOfferTitleLabel);
  partnerOfferTitleLabel.setText("OFERTA DO PARCEIRO",
                                 juce::dontSendNotification);
  partnerOfferTitleLabel.setFont(10.0f);
  partnerOfferTitleLabel.setColour(juce::Label::textColourId,
                                   juce::Colours::grey);

  addChildComponent(partnerWaitingLabel);
  partnerWaitingLabel.setText("Aguardando conexao...",
                              juce::dontSendNotification);
  partnerWaitingLabel.setJustificationType(juce::Justification::centred);
  partnerWaitingLabel.setColour(juce::Label::textColourId, juce::Colours::grey);

  setupStatLabel(partnerStatsFolderSizeLabel, partnerStatsFolderSizeValue,
                 "TAMANHO", "0 MB", juce::Colours::white);
  setupStatLabel(partnerStatsStatusLabel, partnerStatsStatusValue, "STATUS",
                 "Pendente", juce::Colours::white);
  setupStatLabel(partnerStatsSecureLabel, partnerStatsSecureValue, "SEGURO",
                 "Verificado", juce::Colours::white);

  // Lista do parceiro (COM CHECKBOX)
  partnerModel = std::make_unique<TradeFileListModel>(
      partnerFileNames, [this](int r) { previewPartnerFile(r); },
      [this](int r) {
        return isCurrentlyPlaying && currentlyPlayingIndex == r &&
               isPlayingPartnerFile;
      },
      [this](int r) {
        return (r < partnerFileThumbnails.size())
                   ? partnerFileThumbnails[r].get()
                   : nullptr;
      },
      // Callback: Is Selected?
      [this](int r) {
        if (r >= 0 && r < partnerFileSelections.size())
          return (bool)partnerFileSelections[r]; // --- CORREÇÃO DO ERRO
                                                 // std::vector<bool> ---
        return false;
      },
      // Callback: Toggle Selection
      [this](int r) {
        if (r >= 0 && r < partnerFileSelections.size()) {
          partnerFileSelections[r] = !partnerFileSelections[r];
          partnerFilesList.repaintRow(r); // Redesenha a linha
          updateQuotaVisuals();           // Atualiza cores e texto
        }
      });
  partnerFilesList.setModel(partnerModel.get());
  partnerFilesList.setRowHeight(40);
  partnerFilesList.setColour(juce::ListBox::backgroundColourId,
                             juce::Colours::transparentBlack);
  addChildComponent(partnerFilesList);

  addChildComponent(confirmBtn);
  confirmBtn.setName("confirmBtn");
  confirmBtn.setButtonText("Confirmar troca");
  confirmBtn.onClick = [this] { checkTradeConditions(); };
  confirmBtn.setEnabled(false);

  addChildComponent(statusLabel);
  statusLabel.setJustificationType(juce::Justification::centred);
  statusLabel.setColour(juce::Label::textColourId, juce::Colours::grey);

  addChildComponent(warningOverlay);
  warningOverlay.setVisible(false);
  warningOverlay.trustBtn.onClick = [this] {
    hasUserTrustedSafeShare = true;
    warningOverlay.setVisible(false);
    changeListenerCallback(&securityMonitor);
  };

  addChildComponent(blockOverlay);
  blockOverlay.setVisible(false);

  addChildComponent(successOverlay);
  successOverlay.setVisible(false);
  successOverlay.okButton.onClick = [this] {
    successOverlay.setVisible(false);
    if (onTradeCompleted)
      onTradeCompleted();
    leaveRoom();
  };

  addChildComponent(planRestrictionOverlay);
  planRestrictionOverlay.setVisible(false);
  planRestrictionOverlay.closeBtn.onClick = [this] {
    planRestrictionOverlay.setVisible(false);
  };
  planRestrictionOverlay.upgradeBtn.onClick = [this] {
    planRestrictionOverlay.setVisible(false);
    // Opcional: Abrir URL de upgrade aqui
    // juce::URL("https://meusite.com/upgrade").launchInDefaultBrowser();
  };

  addChildComponent(errorOverlay);
  errorOverlay.setVisible(false);
  errorOverlay.okButton.onClick = [this] { errorOverlay.setVisible(false); };

  // GARANTE QUE OS BOTÕES DE CONTROLE ESTEJAM VISÍVEIS
  addAndMakeVisible(addFilesBtn);
  addAndMakeVisible(removeFilesBtn);

  // securityMonitor.addChangeListener(this);
  updateUIState();

  // Garante que o foco comece no componente principal e não no TextEditor
  setWantsKeyboardFocus(true);
}

TradeComponent::~TradeComponent() {
  // securityMonitor.removeChangeListener(this);
  if (secureLocalTempFolder.exists())
    secureLocalTempFolder.deleteRecursively();
  if (currentRoomId.isNotEmpty())
    api.deleteTradeRoom(authToken, currentRoomId);
  setLookAndFeel(nullptr);
}

void TradeComponent::linkCloudFilesToTrade() {
  myStatsStatusValue.setText("Sincronizando...", juce::dontSendNotification);

  // Lógica inteligente para nome:
  juce::String folderName = "Selecao Nuvem";

  // Se já temos uma pasta definida (ex: arquivos locais já enviados ou mix),
  // MANTEMOS ela para garantir que todos fiquem juntos.
  if (currentTradeFolderName.isNotEmpty()) {
    folderName = currentTradeFolderName;
  } else if (selectedCloudKeys.size() > 0) {
    juce::String firstKey = selectedCloudKeys[0];
    // Exemplo de key: users/123/Kits/DrumKitVol1/kick.wav
    // Queremos extrair "DrumKitVol1"

    // Remove o nome do arquivo
    int lastSlash = firstKey.lastIndexOfChar('/');
    if (lastSlash > 0) {
      juce::String parentPath = firstKey.substring(0, lastSlash);
      // Pega apenas o último segmento da pasta
      folderName = parentPath.substring(parentPath.lastIndexOfChar('/') + 1);
    }
  }

  // Atualiza nossa variável local também
  currentTradeFolderName = folderName;

  api.addCloudFilesToTrade(
      authToken, currentRoomId, selectedCloudKeys, folderName,
      myFolderSizeBytes, [this](bool success, juce::String error) {
        if (success) {
          myStatsStatusValue.setText("Pronto", juce::dontSendNotification);
          myStatsFolderSizeValue.setText(formatBytes(myFolderSizeBytes),
                                         juce::dontSendNotification);
        } else {
          myStatsStatusValue.setText("Erro", juce::dontSendNotification);
          showError("Erro", "Falha ao sincronizar arquivos da nuvem: " + error);
        }
      });
}

// --------------------------------------------------------------------------------------
// NOVA LÓGICA DE QUOTA: Checkboxes + Visual Vermelho (Sem Popup)
// --------------------------------------------------------------------------------------

// D. Correção do updateQuotaVisuals (Trava Global)
void TradeComponent::updateQuotaVisuals() {
  auto userInfo = api.getUserInfoFromToken(authToken);

  // 1. Minha Cota
  float freeSpaceMB =
      (userInfo.storageLimitGB - userInfo.storageUsedGB) * 1024.0f;

  // Calcula quanto vou receber (Estimativa)
  float totalSizeMB = (float)partnerFolderSizeBytes / (1024.0f * 1024.0f);
  int totalFiles = partnerFileNames.size();
  int selectedCount = 0;
  for (auto sel : partnerFileSelections)
    if (sel)
      selectedCount++;

  float currentSelectedMB =
      (totalFiles > 0) ? (totalSizeMB / totalFiles) * selectedCount : 0.0f;
  bool amIOverLimit = currentSelectedMB > (freeSpaceMB + 0.01f);

  // Atualiza Labels
  partnerStatsFolderSizeValue.setText(
      formatBytes((juce::int64)(currentSelectedMB * 1024 * 1024)),
      juce::dontSendNotification);
  myStatsStorageValue.setText(
      juce::String(userInfo.storageUsedGB + (currentSelectedMB / 1024.0f), 1) +
          " / " + juce::String(userInfo.storageLimitGB, 0) + " GB",
      juce::dontSendNotification);

  // 2. Status do Parceiro (Verifica se ELE estourou a cota dele)
  juce::String pStatus = partnerStatsStatusValue.getText();
  bool partnerOverLimit = (pStatus == "quota_exceeded");

  // Lógica de Trava
  if (amIOverLimit) {
    // EU estourei -> Aviso local e mudo meu status para 'quota_exceeded'
    myStatsStorageValue.setColour(juce::Label::textColourId,
                                  juce::Colours::red);
    confirmBtn.setEnabled(false);
    confirmBtn.setButtonText("Libere espaço para receber");
    statusLabel.setText("Você excedeu sua cota de armazenamento.",
                        juce::dontSendNotification);
    statusLabel.setColour(juce::Label::textColourId, juce::Colours::red);

    // Envia sinal para o parceiro saber que estou travado
    // Só envia se o status atual não for esse para evitar flood
    if (myStatsStatusValue.getText() != "quota_exceeded") {
      api.updateParticipantStatus(authToken, currentRoomId, "Troca",
                                  "quota_exceeded", myFolderSizeBytes,
                                  [](bool) {});
      myStatsStatusValue.setText("quota_exceeded", juce::dontSendNotification);
    }

  } else if (partnerOverLimit) {
    // PARCEIRO estourou -> Eu também travo (Trava Global)
    confirmBtn.setEnabled(false);
    confirmBtn.setButtonText("Parceiro sem espaço");
    statusLabel.setText("O parceiro precisa liberar espaço.",
                        juce::dontSendNotification);
    statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xffff5555));
    myStatsStorageValue.setColour(juce::Label::textColourId,
                                  juce::Colours::white);

    // Garante que meu status volte ao normal se eu estava com erro antes
    if (myStatsStatusValue.getText() == "quota_exceeded") {
      api.updateParticipantStatus(authToken, currentRoomId, "Troca", "ready",
                                  myFolderSizeBytes, [](bool) {});
    }

  } else {
    // Tudo OK
    myStatsStorageValue.setColour(juce::Label::textColourId,
                                  juce::Colours::white);
    statusLabel.setColour(juce::Label::textColourId, juce::Colours::grey);
    statusLabel.setText("", juce::dontSendNotification);

    // Habilita botão se condições normais atendidas
    bool meReady = !myFileNames.isEmpty();
    bool partnerReady = (pStatus == "ready" || pStatus == "confirmed");
    bool isPartnerPresent = !partnerNameLabel.getText().isEmpty();

    // Se já confirmei, mantém travado
    if (confirmBtn.getButtonText() == "CONFIRMADO" ||
        confirmBtn.getButtonText() == "SUCESSO!") {
      confirmBtn.setEnabled(false);
    } else {
      confirmBtn.setButtonText("Confirmar troca");
      // Use uploadManager to check if busy
      bool isBusy = uploadManager && uploadManager->isUploading();
      confirmBtn.setEnabled(meReady && selectedCount > 0 && !isBusy &&
                            partnerReady && isPartnerPresent);
    }

    // Restaura status 'ready' se necessário
    if (myStatsStatusValue.getText() == "quota_exceeded") {
      api.updateParticipantStatus(authToken, currentRoomId, "Troca", "ready",
                                  myFolderSizeBytes, [](bool) {});
      myStatsStatusValue.setText("ready", juce::dontSendNotification);
    }
  }
}

void TradeComponent::checkTradeConditions() {
  // Trava o botão para evitar cliques duplos enquanto verifica
  confirmBtn.setEnabled(false);
  statusLabel.setText("Verificando...", juce::dontSendNotification);

  // Atualiza a sessão (Token e Storage) antes de confirmar
  api.refreshSession(authToken, [this](bool success, juce::String newToken,
                                       CloudflareAPI::UserInfo freshInfo) {
    if (success) {
      authToken = newToken;
      updateQuotaVisuals(); // Revalida com dados frescos
    }

    // Se ainda estiver vermelho após refresh, aborta (sem popup, o botão já
    // avisa)
    if (myStatsStorageValue.findColour(juce::Label::textColourId) ==
        juce::Colours::red) {
      // REMOVIDO: showError("Cota Excedida", ...);
      // O botão já mostra "Retire alguns arquivos..."
      confirmBtn.setEnabled(false);
      return;
    }

    // Filtra a lista para enviar apenas os selecionados
    juce::StringArray finalFiles;
    for (int i = 0; i < partnerFileNames.size(); ++i) {
      if (i < partnerFileSelections.size() && partnerFileSelections[i]) {
        finalFiles.add(partnerFileNames[i]);
      }
    }

    if (finalFiles.isEmpty()) {
      statusLabel.setText("Selecione pelo menos um arquivo.",
                          juce::dontSendNotification);
      confirmBtn.setEnabled(true);
      return;
    }

    finalizeTrade(finalFiles);
  });
}

void TradeComponent::finalizeTrade(
    const juce::StringArray &filteredPartnerFiles) {
  confirmBtn.setEnabled(false);
  confirmBtn.setButtonText("CONFIRMADO");
  // Muda a cor para dar feedback imediato (Amarelo/Azul enquanto aguarda)
  confirmBtn.setColour(juce::TextButton::buttonColourId,
                       juce::Colour(0xffd48806));

  statusLabel.setText("Aguardando confirmação do servidor...",
                      juce::dontSendNotification);
  statusLabel.setColour(juce::Label::textColourId, juce::Colours::white);

  // CHAMA API DE CONFIRMAÇÃO
  // O backend agora atualiza o status para 'confirmed' automaticamente.
  api.confirmTrade(
      authToken, currentRoomId, filteredPartnerFiles, [this](bool s) {
        // Callback seguro na thread de mensagem
        if (!s) {
          // Se falhou, destrava para tentar de novo
          confirmBtn.setEnabled(true);
          confirmBtn.setButtonText("Confirmar troca");
          confirmBtn.setColour(juce::TextButton::buttonColourId,
                               juce::Colour(0xff0f1115)); // Reset cor
          statusLabel.setText("Erro de conexão. Tente novamente.",
                              juce::dontSendNotification);
          statusLabel.setColour(juce::Label::textColourId, juce::Colours::red);
        } else {
          // SUCESSO NO ENVIO
          // Agora apenas aguardamos o timerCallback detectar o status
          // 'completed' ou 'confirmed' vindo do servidor.
          statusLabel.setText("Pronto! Aguardando conclusão...",
                              juce::dontSendNotification);
        }
      });
}

void TradeComponent::changeListenerCallback(juce::ChangeBroadcaster *source) {
  // Handle Upload Manager events (files added/removed/completed)
  if (uploadManager && source == uploadManager.get()) {
    // Calling onUploadQueueChanged indirectly triggers repaint via
    // updateContent inside that function (added in previous step)
    juce::MessageManager::callAsync([this]() { onUploadQueueChanged(); });
  }

  if (source == &securityMonitor) {
    auto status = securityMonitor.getSecurityStatus();

    if (status.level == SecurityMonitor::ThreatLevel::BlockedCapture) {
      blockOverlay.appName = status.processName;
      blockOverlay.setVisible(true);
      warningOverlay.setVisible(false);
      if (audioPlayer) {
        audioPlayer->stop();
        audioPlayer->setGain(0.0f);
      }
      securityMonitor.enforceSystemAudioMute(true);

    } else if (status.level == SecurityMonitor::ThreatLevel::SafeShare) {
      blockOverlay.setVisible(false);
      if (!hasUserTrustedSafeShare) {
        warningOverlay.appName = status.processName;
        warningOverlay.isDiscord =
            status.processName.containsIgnoreCase("Discord");
        warningOverlay.setVisible(true);
        warningOverlay.repaint();
        if (audioPlayer) {
          audioPlayer->stop();
          audioPlayer->setGain(0.0f);
        }
        securityMonitor.enforceSystemAudioMute(true);
      }
    } else {
      blockOverlay.setVisible(false);
      warningOverlay.setVisible(false);
      if (audioPlayer)
        audioPlayer->setGain((float)headerVolumeKnob.getValue());
      securityMonitor.enforceSystemAudioMute(false);
    }
  }
}

void TradeComponent::setupStatLabel(juce::Label &title, juce::Label &val,
                                    juce::String t, juce::String v,
                                    juce::Colour c) {
  title.setText(t, juce::dontSendNotification);
  title.setFont(9.0f);
  title.setColour(juce::Label::textColourId, c.withAlpha(0.5f));
  title.setJustificationType(juce::Justification::centred);
  addChildComponent(title);

  val.setText(v, juce::dontSendNotification);
  val.setFont(juce::Font(12.0f, juce::Font::bold));
  val.setColour(juce::Label::textColourId, c);
  val.setJustificationType(juce::Justification::centred);
  addChildComponent(val);
}

void TradeComponent::resized() {
  auto b = getLocalBounds();

  if (auto *c = findChildWithID("CloudSelector"))
    c->centreWithSize(400, 500);

  if (blockOverlay.isVisible()) {
    blockOverlay.setBounds(b);
    blockOverlay.toFront(true);
  }
  if (warningOverlay.isVisible()) {
    warningOverlay.setBounds(b);
    warningOverlay.toFront(true);
  }
  if (successOverlay.isVisible()) {
    successOverlay.setBounds(b);
    successOverlay.toFront(true);
  }
  if (errorOverlay.isVisible()) {
    errorOverlay.setBounds(b);
    errorOverlay.toFront(true);
  }

  if (currentState == Lobby) {
    // Layout fixo reescalado (0.5x) para 700x500
    // Baseado em 1400x1000 original
    welcomeLabel.setBounds(0, 50, getWidth(), 30);
    subtitleLabel.setBounds(0, 78, getWidth(), 20);

    // --- ESQUERDA: CRIAR SALA ---
    // Orig: 75, 622, 552, 87 -> Scaled: 38, 311, 276, 44
    // Ajuste +2px Y: 311 -> 313
    createBtn.setBounds(38, 313, 276, 44);

    // Textos "Criar Sala"
    // Centralizado visualmente e com espaçamento melhorado
    createTitleLabel.setBounds(38, 160, 276, 30);
    createTitleLabel.setJustificationType(juce::Justification::centred);

    createDescLabel.setBounds(38, 190, 276, 20);
    createDescLabel.setJustificationType(juce::Justification::centred);

    // Aviso do Plano (Disponível a partir...) fica logo acima do botão ou
    // centralizado no espaço restante
    proPlanLabel.setBounds(38, 250, 276, 20);
    proPlanLabel.setJustificationType(juce::Justification::centred);

    // --- DIREITA: ENTRAR ---
    // Input e Botão mantidos (Button Y=313, Input Y=254)
    codeEditor.setBounds(389, 254, 276, 43);
    joinBtn.setBounds(389, 313, 276, 44);

    // Textos "Entrar"
    // Ajustado para alinhar visualmente com o lado esquerdo, mas respeitando
    // o Input
    joinTitleLabel.setBounds(389, 160, 276, 30);
    joinTitleLabel.setJustificationType(juce::Justification::centred);

    joinDescLabel.setBounds(389, 190, 276, 20);
    joinDescLabel.setJustificationType(juce::Justification::centred);

    return;
  }

  // --- LAYOUT IN-ROOM (TRADE) BASEADO NA IMAGEM (1400x1000 ref) ---
  // A escala 's' ajusta do tamanho de referência (1400) para o tamanho atual
  // da janela. Se a janela for 700x500, s = 0.5.
  float s = (float)getWidth() / 1400.0f;

  // 1. Top Bar Elements (Coordinates from Photoshop 1400px base)

  // Botão Voltar (Aligned to 2nd box from left)
  backBtn.setBounds(192 * s, 16 * s, 140 * s, 80 * s);
  backBtn.setColour(juce::TextButton::buttonColourId,
                    juce::Colours::transparentBlack);

  // Knob de Volume (Bottom Right Circle Depression)
  // Adjusted: Moved Left significantly and slightly Up to match depression
  // center
  headerVolumeKnob.setBounds(1132 * s, 902 * s, 58 * s, 58 * s);

  // Label dB (Abaixo do Knob)
  // Label dB (Abaixo do Knob)
  // Knob Center X = 1132 + 29 = 1161.
  // Label Width = 100. Label X = 1161 - 50 = 1111.
  // Y Offset aumentado para +65 (era +62 + 2px requested = +64, put +65 for
  // safety)
  dbDisplayLabel.setBounds(1111 * s, (902 + 69) * s, 100 * s, 30 * s);

  // Label Código da Sala (Long box top right)
  roomCodeLabel.setBounds(1022 * s, 12 * s, 260 * s, 80 * s);
  roomCodeLabel.setFont(juce::Font(
      16.0f * s * 1.5f, juce::Font::bold)); // Escala ajustada para 1.7f
  roomCodeLabel.setJustificationType(juce::Justification::centred);
  roomCodeLabel.setColour(juce::Label::backgroundColourId,
                          juce::Colours::transparentBlack);

  // Botão Copiar (Far right box)
  copyCodeBtn.setBounds(1228 * s, 16 * s, 120 * s, 80 * s);
  copyCodeBtn.setColour(juce::TextButton::buttonColourId,
                        juce::Colours::transparentBlack);
  copyCodeBtn.toFront(true);

  // 2. Main Panels
  // Left: x=57, y=147, w=623, h=664
  juce::Rectangle<int> leftArea(57 * s, 147 * s, 623 * s, 664 * s);
  // Right: x=734, w=622
  juce::Rectangle<int> rightArea(734 * s, 147 * s, 622 * s, 664 * s);

  // Header interno (Nome, Oferta) ~60px
  int headerH = 60 * s;

  // Stats Areas (Bottom of Panels)
  // Left: _3 x=57, y=701, h=108
  juce::Rectangle<int> leftStatsArea(57 * s, 701 * s, 623 * s, 108 * s);
  // Right: _16 x=734, y=700, h=108
  juce::Rectangle<int> rightStatsArea(734 * s, 700 * s, 622 * s, 108 * s);

  // List Areas (Between Header and Stats)
  // Topo da lista = 147 + 60 = 207
  // Base da lista = 701 (onde começa o stats)
  // Altura = 701 - 207 = 494
  // List Areas (Between Header and Stats)
  // Topo da lista AJUSTADO: (147 + 60) + 50 = 257 * s (Empurrado para baixo)
  // Base da lista = 701
  // Altura = 701 - 257 = 444
  int listTopAdjustment = 50 * s;
  juce::Rectangle<int> leftListArea(57 * s, (147 + 60) * s + listTopAdjustment,
                                    623 * s,
                                    (701 - (147 + 60)) * s - listTopAdjustment);
  juce::Rectangle<int> rightListArea(
      734 * s, (147 + 60) * s + listTopAdjustment, 622 * s,
      (700 - (147 + 60)) * s - listTopAdjustment);

  // --- POSITIONING COMPONENTS ---

  // 2. User Info & Titles

  // Left Side (My User)
  // Largura reduzida para 240 para não sobrepor botões, Altura aumentada para
  // 40
  // Y Ajustado para 188 (4px a menos que 192)
  myNameLabel.setBounds(156 * s, 188 * s, 240 * s, 40 * s);

  // CORREÇÃO DE ESCALA:
  // O valor X=266 e Y=90 que você viu no debug era O VALOR FINAL EM PIXELS NA
  // SUA TELA (provavelmente 700x500, escala 0.5). Se eu colocar 266 * s, ele
  // vai dividir por 2 de novo (virar 133). ISSO FAZ O BOTÃO SUMIR PARA A
  // ESQUERDA!
  //
  // Vou desenhar usando a BASE DE REFERÊNCIA (1400px):
  // Se X_Tela = 266 e s = 0.5 -> X_Base = 532.
  // Se Y_Tela = 90  e s = 0.5 -> Y_Base = 180.

  // Ajuste: Botões um pouco mais para cima e alinhados.
  // Base W  = 40 * 2 = 80
  // Base H  = 30 * 2 = 60

  // Botão Adicionar (+) -> Base X = 532
  // Botão Adicionar (+) -> Base X = 532
  addFilesBtn.setBounds(532 * s, 180 * s, 80 * s, 60 * s);
  addFilesBtn.toFront(true);

  // Botão Remover (-) -> Base X = 412 (Deslocado 20px para a esquerda da
  // posição anterior 432)
  removeFilesBtn.setBounds(400 * s, 180 * s, 80 * s, 60 * s);
  removeFilesBtn.toFront(true);

  // FORÇA QUE ELES APAREÇAM AGORA  <- REMOVIDO PARA RESPEITAR updateUIState
  // addFilesBtn.setVisible(true);
  // removeFilesBtn.setVisible(true);

  myOfferTitleLabel.setBounds(156 * s, 222 * s, 582 * s, 20 * s);
  myOfferTitleLabel.setJustificationType(juce::Justification::centredLeft);

  // Right Side (Partner User)
  // Alinhado simetricamente ao lado esquerdo (Offset +93 do início do painel)
  partnerNameLabel.setBounds(827 * s, 188 * s, 240 * s, 40 * s);

  partnerOfferTitleLabel.setBounds(827 * s, 222 * s, 582 * s, 20 * s);
  partnerOfferTitleLabel.setJustificationType(juce::Justification::centredLeft);

  if (myFileNames.isEmpty()) {
    uploadFolderBtn.setBounds(192 * s, 434 * s, 376 * s, 94 * s);
  } else {
    myFilesList.setBounds(leftListArea.reduced(10 * s, 0));
  }

  // LEFT STATS
  int sW = leftStatsArea.getWidth() / 3;
  // Empurrando para baixo: + 38 * s (era + 35 * s)
  int lsy = leftStatsArea.getY() + 38 * s; // Margin top inside stats
  myStatsFolderSizeLabel.setBounds(leftStatsArea.getX(), lsy, sW, 15 * s);
  myStatsFolderSizeValue.setBounds(leftStatsArea.getX(), lsy + 20 * s, sW,
                                   20 * s);

  myStatsStatusLabel.setBounds(leftStatsArea.getX() + sW, lsy, sW, 15 * s);
  myStatsStatusValue.setBounds(leftStatsArea.getX() + sW, lsy + 20 * s, sW,
                               20 * s);

  myStatsStorageLabel.setBounds(leftStatsArea.getX() + 2 * sW, lsy, sW, 15 * s);
  myStatsStorageValue.setBounds(leftStatsArea.getX() + 2 * sW, lsy + 20 * s, sW,
                                20 * s);

  // RIGHT CONTENT
  // ... (Assuming partner list logic stays same or mirrored?)
  // User didn't give partner list coords so we leave it.

  if (partnerFileNames.isEmpty()) {
    // Mesmo posicionamento de uploadFolderBtn (Offset +135 do painel)
    partnerWaitingLabel.setBounds(869 * s, 434 * s, 376 * s, 94 * s);
  } else {
    partnerFilesList.setBounds(rightListArea.reduced(10 * s, 0));
  }

  // RIGHT STATS
  // Empurrando para baixo: + 38 * s (era + 35 * s)
  int rsy = rightStatsArea.getY() + 38 * s;
  partnerStatsFolderSizeLabel.setBounds(rightStatsArea.getX(), rsy, sW, 15 * s);
  partnerStatsFolderSizeValue.setBounds(rightStatsArea.getX(), rsy + 20 * s, sW,
                                        20 * s);

  partnerStatsStatusLabel.setBounds(rightStatsArea.getX() + sW, rsy, sW,
                                    15 * s);
  partnerStatsStatusValue.setBounds(rightStatsArea.getX() + sW, rsy + 20 * s,
                                    sW, 20 * s);

  partnerStatsSecureLabel.setBounds(rightStatsArea.getX() + 2 * sW, rsy, sW,
                                    15 * s);
  partnerStatsSecureValue.setBounds(rightStatsArea.getX() + 2 * sW,
                                    rsy + 20 * s, sW, 20 * s);

  // 3. Bottom Bar
  // Aumentado altura para 72 e ajustado Y para 905 para preencher melhor o
  // background
  confirmBtn.setBounds(500 * s, 905 * s, 412 * s, 72 * s);
  statusLabel.setBounds(500 * s, (912 - 25) * s, 412 * s, 20 * s);

  // Position Overlay (Top Right)
  uploadOverlay.setBounds(getWidth() - 260, 10, 250, 32);
  uploadOverlay.toFront(false);
}

void TradeComponent::visibilityChanged() {
  if (isShowing()) {
    grabKeyboardFocus();
  }
}

void TradeComponent::paint(juce::Graphics &g) {
  juce::Image *bgToUse = &backgroundImage;
  if (currentState != Lobby && tradeBackgroundImage.isValid())
    bgToUse = &tradeBackgroundImage;

  if (bgToUse->isValid())
    g.drawImage(*bgToUse, getLocalBounds().toFloat(),
                juce::RectanglePlacement::fillDestination);
  else
    g.fillAll(juce::Colour(0xff050608));

  if (currentState == Lobby) {
    auto b = getLocalBounds().reduced(30).withTrimmedTop(100);
    int w = (b.getWidth() - 20) / 2;
    // Cards removidos conforme solicitado
    // drawGlassPanel(g, juce::Rectangle<int>(b.getX(), b.getY(), w, 240),
    // false); drawGlassPanel(g, juce::Rectangle<int>(b.getX() + w + 20,
    // b.getY(), w, 240),
    //                false);
  } else {
    g.setColour(juce::Colours::white.withAlpha(0.1f));
    g.drawLine(20, 60, getWidth() - 20, 60);

    auto content =
        getLocalBounds().reduced(20).withTrimmedTop(60).withTrimmedBottom(60);
    int pW = (content.getWidth() - 20) / 2;
    // Cards removidos conforme solicitado
    // drawGlassPanel(g,
    //                juce::Rectangle<int>(content.getX(), content.getY(), pW,
    //                                     content.getHeight()),
    //                myFileNames.isEmpty());
    // drawGlassPanel(g,
    //                juce::Rectangle<int>(content.getRight() - pW,
    //                content.getY(),
    //                                     pW, content.getHeight()),
    //                partnerFileNames.isEmpty());

    float s = (float)getWidth() / 1400.0f;

    // Avatares posicionados com coordenadas absolutas (Tamanho aumentado para
    // 53) Left Avatar: Painel (57) + Offset (30) -= Ajuste (-4) = 83
    drawAvatarCircle(g, juce::Rectangle<int>(86 * s, 186 * s, 60 * s, 60 * s),
                     myAvatarImage, "ME");

    // Right Avatar: Painel (734) + Offset (30) -= Ajuste (-4) = 760
    drawAvatarCircle(g, juce::Rectangle<int>(756 * s, 186 * s, 60 * s, 60 * s),
                     partnerAvatarImage, "P2");
  }
}

void TradeComponent::drawGlassPanel(juce::Graphics &g,
                                    juce::Rectangle<int> bounds, bool isEmpty) {
  g.setColour(juce::Colour(0xff090a0d).withAlpha(0.85f));
  g.fillRoundedRectangle(bounds.toFloat(), 12.0f);
  g.setColour(juce::Colours::white.withAlpha(0.08f));
  g.drawRoundedRectangle(bounds.toFloat(), 12.0f, 1.0f);

  if (isEmpty) {
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    g.drawEllipse(bounds.getCentreX() - 40, bounds.getCentreY() - 40, 80, 80,
                  2.0f);
  }
}

void TradeComponent::drawAvatarCircle(juce::Graphics &g,
                                      const juce::Rectangle<int> &area,
                                      const juce::Image &img,
                                      const juce::String &nameFallback) {
  g.saveState();
  juce::Path clipPath;
  clipPath.addEllipse(area.toFloat());
  g.reduceClipRegion(clipPath);
  g.setColour(juce::Colours::black);
  g.fillAll();
  if (img.isValid())
    g.drawImage(img, area.toFloat(), juce::RectanglePlacement::stretchToFit);
  else {
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    g.fillAll();
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.setFont(12.0f);
    g.drawText(nameFallback, area, juce::Justification::centred);
  }
  g.restoreState();
  g.setColour(juce::Colours::white.withAlpha(0.4f));
  g.drawEllipse(area.toFloat(), 1.0f);
}

void TradeComponent::createRoom() {
  // ROBUST CHECK: Se o plano for Iniciante (1), impede a criação
  // imediatamente.
  auto userInfo = api.getUserInfoFromToken(authToken);
  if (userInfo.planId == "1") {
    planRestrictionOverlay.setVisible(true);
    return;
  }

  createBtn.setEnabled(false);
  api.createTradeRoom(
      authToken, [this](bool s, juce::String id, juce::String err) {
        createBtn.setEnabled(true);
        if (s) {
          currentRoomId = id;
          isHost = true;
          currentState = InRoom;
          roomCodeLabel.setText("Sala: " + id.substring(0, 4),
                                juce::dontSendNotification);
          startTimer(2000);
          updateUIState();
        } else {
          // Se for erro de plano (403), mostra o overlay bonito
          if (err.contains("403") || err.contains("Iniciante")) {
            planRestrictionOverlay.setVisible(true);
          } else {
            showError("Erro", err);
          }
        }
      });
}

void TradeComponent::joinRoom() {
  // ROBUST CHECK: Se o plano for Iniciante (1), impede a entrada.
  auto userInfo = api.getUserInfoFromToken(authToken);
  if (userInfo.planId == "1") {
    planRestrictionOverlay.setVisible(true);
    return;
  }

  juce::String code = codeEditor.getText().trim();
  if (code.isEmpty())
    return;
  joinBtn.setEnabled(false);
  api.joinTradeRoom(authToken, code, [this, code](bool s, juce::String err) {
    joinBtn.setEnabled(true);
    if (s) {
      currentRoomId = code;
      isHost = false;
      currentState = InRoom;
      roomCodeLabel.setText("Sala: " + code.substring(0, 4),
                            juce::dontSendNotification);
      startTimer(2000);
      updateUIState();
      startTimer(2000);
      updateUIState();
    } else {
      // REMOVIDO: showError("Erro", err);
      // Apenas atualiza status label se não for o caso de sala própria
      if (err.contains("própria troca")) {
        // Ignora popup para sala própria (óbvio)
      } else {
        showError("Erro", err); // Mantém outros erros reais
      }
    }
  });
}

// A. Correção do leaveRoom (Anti-Race Condition)
void TradeComponent::leaveRoom(bool shouldDeleteRoom) {
  // Se for o host E a flag for true, deleta a sala.
  // Se a troca foi sucesso (shouldDeleteRoom = false), NÃO deleta.
  // Determine if we need to delete the room BEFORE clearing state
  bool doDelete = (currentRoomId.isNotEmpty() && shouldDeleteRoom && isHost);
  juce::String rIdToCheck = currentRoomId;
  juce::String tkn = authToken;

  if (doDelete) {
    // Execute deletion asynchronously to ensure it fires even if component
    // state changes We capturing rIdToCheck and tkn by value
    api.deleteTradeRoom(tkn, rIdToCheck);
  }

  stopTimer();
  currentState = Lobby;
  isHost = false;
  currentRoomId.clear();

  // LIMPEZA COMPLETA (Anti-Zumbi / Anti-Ghost Upload)
  // LIMPEZA COMPLETA (Anti-Zumbi / Anti-Ghost Upload)
  myFileNames.clear();
  myFullPaths.clear();
  myFileSelections.clear();

  // Clean up upload manager queue if needed
  // (Thread pool handles job cancellation safely on destruction or reset)

  partnerFileNames.clear();
  partnerFileSelections.clear();
  partnerRealName = "";
  partnerFolderSizeBytes = 0;

  // Limpa thumbnails e player
  myFileThumbnails.clear();
  partnerFileThumbnails.clear();
  if (audioPlayer) {
    audioPlayer->stop();
    audioPlayer->setGain(0.0f); // Segurança extra
  }

  // Reseta overlays e flags de segurança
  warningOverlay.setVisible(false);
  blockOverlay.setVisible(false);
  successOverlay.setVisible(false); // Reset success state
  errorOverlay.setVisible(false);
  isAudioMutedBySecurity = false;
  hasUserTrustedSafeShare = false;
  securityMonitor.enforceSystemAudioMute(false);

  updateUIState();
}

void TradeComponent::updateUIState() {
  // 1. Obtém dados mais recentes do usuário para validar plano
  auto userInfo = api.getUserInfoFromToken(authToken);
  // Verifica se é plano Iniciante (ID "1" ou string "iniciante")
  bool isRestricted = (userInfo.planId == "1" ||
                       userInfo.planId.equalsIgnoreCase("iniciante") ||
                       userInfo.planId.equalsIgnoreCase("iniciante_legacy"));
  bool inRoom = (currentState == InRoom); // ou currentRoomId.isNotEmpty()

  welcomeLabel.setVisible(!inRoom);
  createBtn.setVisible(!inRoom);
  joinBtn.setVisible(!inRoom);
  subtitleLabel.setVisible(!inRoom);
  createTitleLabel.setVisible(!inRoom);
  createDescLabel.setVisible(!inRoom);
  joinTitleLabel.setVisible(!inRoom);
  joinDescLabel.setVisible(!inRoom);
  codeEditor.setVisible(!inRoom);

  // AVISO DO PLANO: Só aparece se estiver no Lobby E for restrito
  proPlanLabel.setVisible(!inRoom && isRestricted);

  // BLOQUEIO DE INTERAÇÃO (LOBBY)
  if (!inRoom) {
    createBtn.setEnabled(!isRestricted);
    joinBtn.setEnabled(!isRestricted);
    codeEditor.setEnabled(!isRestricted);

    if (isRestricted) {
      if (codeEditor.getText() != "Plano Producer")
        codeEditor.setText("Plano Producer");
    } else {
      // Se não é restrito, garante que não fique com texto travado se estiver
      // habilitado
      if (codeEditor.getText() == "Plano Producer")
        codeEditor.setText("");
    }
  }

  backBtn.setVisible(inRoom);
  confirmBtn.setVisible(inRoom);
  myNameLabel.setVisible(inRoom);
  myOfferTitleLabel.setVisible(inRoom);
  partnerNameLabel.setVisible(inRoom);
  partnerOfferTitleLabel.setVisible(inRoom);
  roomCodeLabel.setVisible(inRoom);
  copyCodeBtn.setVisible(inRoom);
  headerVolumeKnob.setVisible(inRoom);
  dbDisplayLabel.setVisible(inRoom);

  myStatsFolderSizeLabel.setVisible(inRoom);
  myStatsFolderSizeValue.setVisible(inRoom);
  myStatsStatusLabel.setVisible(inRoom);
  myStatsStatusValue.setVisible(inRoom);
  myStatsStorageLabel.setVisible(inRoom);
  myStatsStorageValue.setVisible(inRoom);

  partnerStatsFolderSizeLabel.setVisible(inRoom);
  partnerStatsFolderSizeValue.setVisible(inRoom);
  partnerStatsStatusLabel.setVisible(inRoom);
  partnerStatsStatusValue.setVisible(inRoom);
  partnerStatsSecureLabel.setVisible(inRoom);
  partnerStatsSecureValue.setVisible(inRoom);

  // Lógica corrigida das listas e botões
  // Se eu tenho arquivos (isCloud ou Local), eu mostro a lista.
  // Se não, mostra o botão gigante de upload.

  bool hasMyContent = !myFileNames.isEmpty();

  myFilesList.setVisible(inRoom && hasMyContent);

  // REGRA 1: Upload só se o parceiro estiver na sala
  // Se partnerRealName estiver vazio, significa que não tem parceiro real
  // detectado ainda, mesmo que o label diga "Parceiro"
  bool isPartnerPresent =
      partnerRealName.isNotEmpty(); // FIX: Usar variável de controle

  addFilesBtn.setVisible(inRoom && isPartnerPresent);
  removeFilesBtn.setVisible(
      inRoom); // Remover pode? Sim, pra limpar se o outro sair.

  if (!isPartnerPresent && inRoom) {
    statusLabel.setText("Aguardando parceiro conectar para trocar...",
                        juce::dontSendNotification);
  }
  // setAlwaysOnTop REMOVIDO para nao ficar em cima dos popups
  // addFilesBtn.setAlwaysOnTop(true);
  // removeFilesBtn.setAlwaysOnTop(true);

  uploadFolderBtn.setVisible(inRoom && isPartnerPresent && !hasMyContent);

  bool hasPartnerContent = !partnerFileNames.isEmpty();
  partnerFilesList.setVisible(inRoom && hasPartnerContent);
  partnerWaitingLabel.setVisible(inRoom && !hasPartnerContent);

  if (inRoom) {
    myNameLabel.setText(myRealName, juce::dontSendNotification);
  }

  updateStorageStats(); // Moved here to be called unconditionally before
                        // resized()
  resized();
  repaint();
}

// C. Correção do timerCallback (Unificação de Sucesso e Status)
void TradeComponent::timerCallback() {
  if (currentState != InRoom)
    return;

  api.getTradeStatus(
      authToken, currentRoomId,
      [this](bool success, CloudflareAPI::TradeStatus ts) {
        if (!success)
          return; // Falha silenciosa no polling

        // Determina parceiro
        juce::String pName = isHost ? ts.joinerName : ts.creatorName;
        juce::String pStatus = isHost ? ts.joinerStatus : ts.creatorStatus;
        // ... (outros campos pPhoto, pSize etc mantidos) ...

        bool partnerConnected = pName.isNotEmpty();

        // REGRAS DE OURO: SAÍDA AUTOMÁTICA (Anti-Zumbi)
        // Se eu já tinha um parceiro e ele sumiu (nome vazio), ele caiu.
        if (partnerRealName.isNotEmpty() && !partnerConnected) {
          showError("Parceiro Desconectou",
                    "A sala foi encerrada pois o parceiro saiu.");
          leaveRoom(true); // Deleta a sala pois foi um erro
          return;
        }

        // Atualiza dados locais
        if (partnerConnected && partnerRealName != pName) {
          partnerRealName = pName;
          partnerNameLabel.setText(pName, juce::dontSendNotification);
          updateUIState(); // Importante para habilitar o botão de Upload
        }

        partnerFolderSizeBytes =
            isHost ? ts.joinerFolderSize : ts.creatorFolderSize;

        // Atualiza status do parceiro para lógica de cota
        partnerStatsStatusValue.setText(pStatus.isEmpty() ? "Pendente"
                                                          : pStatus,
                                        juce::dontSendNotification);

        if (isHost ? ts.joinerPhotoURL.isNotEmpty()
                   : ts.creatorPhotoURL.isNotEmpty()) {
          juce::String pPhoto = isHost ? ts.joinerPhotoURL : ts.creatorPhotoURL;
          if (pPhoto != partnerPhotoUrl) {
            partnerPhotoUrl = pPhoto;
            downloadAvatar(pPhoto, true);
          }
        }

        // Se o parceiro estiver "quota_exceeded", mostraremos isso no
        // updateQuotaVisuals Se o status global for 'completed', a troca
        // acabou!
        if (ts.status == "completed") {
          stopTimer(); // Para de consultar

          // UI de Sucesso
          successOverlay.setVisible(true);
          successOverlay.toFront(true);
          confirmBtn.setButtonText("SUCESSO!");
          confirmBtn.setColour(juce::TextButton::buttonColourId,
                               juce::Colours::green);
          statusLabel.setText("Troca finalizada com sucesso!",
                              juce::dontSendNotification);
          statusLabel.setColour(juce::Label::textColourId,
                                juce::Colours::green);

          // Sai da sala SEM DELETAR (leaveRoom(false)) após 3 segundos
          juce::Timer::callAfterDelay(3000, [this]() {
            leaveRoom(false);
            if (onTradeCompleted)
              onTradeCompleted(); // Notifica MainComponent
          });
          return;
        }

        // Lógica padrão de atualização de lista
        if ((pStatus == "ready" || pStatus == "confirmed") &&
            partnerFileNames.isEmpty()) {
          refreshPartnerFiles();
        }

        // Atualiza cotas periodicamente (A cada 5 ciclos = 10s)
        static int refreshCounter = 0;
        refreshCounter++;
        if (refreshCounter >= 5) {
          refreshCounter = 0;
          api.refreshSession(authToken, [this](bool s, juce::String t,
                                               CloudflareAPI::UserInfo i) {
            if (s) {
              authToken = t;
              updateQuotaVisuals();
            }
          });
        }

        if (partnerConnected)
          updateQuotaVisuals();
      });
}

void TradeComponent::refreshPartnerFiles() {
  api.getTradeFiles(authToken, currentRoomId,
                    [this](bool s, juce::StringArray f) {
                      if (s && f != partnerFileNames) {
                        partnerFileNames = f;

                        // Inicializa todos como selecionados
                        partnerFileSelections.clear();
                        for (int i = 0; i < partnerFileNames.size(); ++i)
                          partnerFileSelections.push_back(true);

                        createThumbnailsForPartnerFiles();
                        partnerFilesList.updateContent();
                        updateUIState();

                        updateQuotaVisuals();
                      }
                    });
}

void TradeComponent::downloadAvatar(const juce::String &url, bool isPartner) {
  if (url.isEmpty())
    return;
  juce::Thread::launch([this, url, isPartner] {
    juce::URL imgUrl(url);
    juce::MemoryBlock mb;
    if (imgUrl.readEntireBinaryStream(mb)) {
      auto img = juce::ImageFileFormat::loadFrom(mb.getData(), mb.getSize());
      if (img.isValid())
        juce::MessageManager::callAsync([this, img, isPartner] {
          if (isPartner)
            partnerAvatarImage = img;
          else
            myAvatarImage = img;
          repaint();
        });
    }
  });
}

// Drag & Drop REMOVED per user request (Cloud Only)
// bool TradeComponent::isInterestedInFileDrag...
// void TradeComponent::filesDropped...

/* --- EM TradeComponent.cpp --- */

// --- Callback chamado quando a fila de upload muda (novo job ou job terminou)
// ---
void TradeComponent::onUploadQueueChanged() {
  if (!uploadManager)
    return;

  // Força atualização da lista visual e repaint para garantir que itens novos
  // apareçam
  myFilesList.updateContent();
  myFilesList.repaint();

  int active = uploadManager->getNumActiveUploads();
  bool isBusy = uploadManager->isUploading();

  // Overlay Logic
  if (active == 0) {
    if (uploadOverlay.isVisible()) {
      // Upload terminou
      uploadOverlay.updateProgress(1.0f, "Concluido!");
      juce::Timer::callAfterDelay(1500, [this]() {
        uploadOverlay.hide();
        totalFilesBatch = 0;
      });
    }
  } else {
    if (totalFilesBatch < active)
      totalFilesBatch = active; // Safety
    int current = totalFilesBatch - active + 1;
    if (current > totalFilesBatch)
      current = totalFilesBatch;

    float prog = (float)(current - 1) / (float)totalFilesBatch;

    // Se acabou de começar, pode ser 0
    uploadOverlay.showLoading("Movendo " + juce::String(current) + "/" +
                                  juce::String(totalFilesBatch),
                              prog);
  }

  // int numJobs = active; // Redundant variable removed for clarity

  if (isBusy) {
    juce::String statusText = "Enviando " + juce::String(active) + " arq...";
    myStatsStatusValue.setText(statusText, juce::dontSendNotification);
    confirmBtn.setEnabled(false);
  } else {
    // Se acabou tudo, status Ready
    myStatsStatusValue.setText("Pronto", juce::dontSendNotification);

    // Atualiza status no servidor para 'ready'
    if (myFolderSizeBytes > 0) {
      api.updateParticipantStatus(authToken, currentRoomId,
                                  currentTradeFolderName, "ready",
                                  myFolderSizeBytes, [this](bool) {
                                    // Timer vai habilitar o botão
                                  });
    }
  }
}

// ==============================================================================
// PREVIEW LOGIC
// ==============================================================================

void TradeComponent::previewMyFile(int index) {
  if (isAudioMutedBySecurity)
    return;

  if (isCurrentlyPlaying && currentlyPlayingIndex == index &&
      !isPlayingPartnerFile) {
    if (audioPlayer)
      audioPlayer->stop();
    isCurrentlyPlaying = false;
    myFilesList.repaint();
    partnerFilesList.repaint();
    return;
  }

  if (index < 0 || index >= myFullPaths.size())
    return;

  juce::String pathOrKey = myFullPaths[index];
  juce::File fileCheck;
  bool isLocalFile = false;

  // FIX: Verify if path is valid absolute path before creating File object to
  // avoid assertions
  if (pathOrKey.contains(":") || pathOrKey.startsWith("/")) {
    juce::File f(pathOrKey);
    if (f.existsAsFile()) {
      fileCheck = f;
      isLocalFile = true;
    }
  }

  // 1. Arquivo Local
  if (isLocalFile) {
    if (audioPlayer) {
      audioPlayer->loadAudioFile(fileCheck);
      audioPlayer->setGain((float)headerVolumeKnob.getValue());
      audioPlayer->play();

      isCurrentlyPlaying = true;
      currentlyPlayingIndex = index;
      isPlayingPartnerFile = false;
      myFilesList.repaint();
      partnerFilesList.repaint();
    }
    return;
  }

  // 2. Arquivo da Nuvem (Baixa para cache)
  juce::String fileName = myFileNames[index];
  juce::String extension = ".wav";
  if (fileName.contains("."))
    extension = fileName.substring(fileName.lastIndexOfChar('.'));

  juce::String fileHash = juce::String::toHexString(pathOrKey.hashCode64());
  juce::File cachedFile =
      secureLocalTempFolder.getChildFile(fileHash + extension);

  auto playCachedFile = [this, cachedFile, index]() {
    juce::MessageManager::callAsync([this, cachedFile, index]() {
      statusLabel.setText("", juce::dontSendNotification);
      if (audioPlayer) {
        audioPlayer->loadAudioFile(cachedFile);
        audioPlayer->setGain((float)headerVolumeKnob.getValue());
        audioPlayer->play();

        isCurrentlyPlaying = true;
        currentlyPlayingIndex = index;
        isPlayingPartnerFile = false;
        myFilesList.repaint();
      }
    });
  };

  if (cachedFile.existsAsFile() && cachedFile.getSize() > 100) {
    playCachedFile();
  } else {
    statusLabel.setText("Baixando preview...", juce::dontSendNotification);
    api.downloadFileToPath(
        authToken, pathOrKey, cachedFile,
        [this, playCachedFile](bool success, juce::String error) {
          if (success)
            playCachedFile();
          else
            juce::MessageManager::callAsync([this, error]() {
              statusLabel.setText("Erro: " + error, juce::dontSendNotification);
            });
        });
  }
}

void TradeComponent::previewPartnerFile(int index) {
  if (isAudioMutedBySecurity)
    return;

  if (isCurrentlyPlaying && currentlyPlayingIndex == index &&
      isPlayingPartnerFile) {
    if (audioPlayer)
      audioPlayer->stop();
    isCurrentlyPlaying = false;
    partnerFilesList.repaint();
    myFilesList.repaint();
    return;
  }

  if (index >= 0 && index < partnerFileNames.size()) {
    juce::String fName = partnerFileNames[index];

    // --- CORREÇÃO DE ÁUDIO ---
    // Remove caracteres inválidos do nome para o arquivo local
    juce::String safeName = fName;
    safeName = safeName.replaceCharacter('/', '_')
                   .replaceCharacter('\\', '_')
                   .replaceCharacter(':', '_');

    // Força uma extensão válida se não tiver
    juce::String fileExt = ".wav";
    if (fName.contains(".")) {
      fileExt = fName.substring(fName.lastIndexOfChar('.'));
    }

    juce::String fileHash =
        "p_" + juce::String::toHexString(fName.hashCode64());
    juce::File cachedFile =
        secureLocalTempFolder.getChildFile(fileHash + fileExt);

    auto playFile = [this, cachedFile, index]() {
      if (cachedFile.existsAsFile() && cachedFile.getSize() > 100) {
        juce::MessageManager::callAsync([this, cachedFile, index]() {
          statusLabel.setText("", juce::dontSendNotification);
          if (audioPlayer) {
            audioPlayer->loadAudioFile(cachedFile);
            audioPlayer->setGain((float)headerVolumeKnob.getValue());
            audioPlayer->play();

            isCurrentlyPlaying = true;
            currentlyPlayingIndex = index;
            isPlayingPartnerFile = true;
            partnerFilesList.repaint();
            myFilesList.repaint();
          }
        });
      } else {
        juce::MessageManager::callAsync([this]() {
          statusLabel.setText("Erro arq vazio", juce::dontSendNotification);
        });
      }
    };

    if (cachedFile.existsAsFile() && cachedFile.getSize() > 1024) {
      playFile();
    } else {
      statusLabel.setText("Baixando preview...", juce::dontSendNotification);
      api.getTradeStreamUrl(
          authToken, currentRoomId, fName,
          [this, cachedFile, playFile](juce::String url) {
            if (url.isNotEmpty()) {
              // Now download properly using the signed URL
              juce::URL downloadUrl(url);
              juce::Thread::launch([this, downloadUrl, cachedFile, playFile]() {
                // Manual download of the signed URL to the cache file
                // CloudflareAPI::downloadFileToPath usually takes a Token and
                // builds the URL. Here we already have the FULL SIGNED URL. So
                // we can't use api.downloadFileToPath directly? actually
                // api.downloadFileToPath uses /stream-range. We need a simple
                // "download from URL to File" helper or raw JUCE.

                int statusCode = 0;
                std::unique_ptr<juce::InputStream> stream(
                    downloadUrl.createInputStream(
                        juce::URL::InputStreamOptions(
                            juce::URL::ParameterHandling::inAddress)
                            .withConnectionTimeoutMs(30000)
                            .withStatusCode(&statusCode)));

                if (stream != nullptr && statusCode == 200) {
                  cachedFile.getParentDirectory().createDirectory();
                  juce::FileOutputStream out(cachedFile);
                  if (out.openedOk()) {
                    out.writeFromInputStream(*stream, -1);
                    // Success
                    juce::MessageManager::callAsync(
                        [playFile]() { playFile(); });
                    return;
                  }
                }

                // Failure
                juce::MessageManager::callAsync([this, statusCode]() {
                  statusLabel.setText("Deu erro download " +
                                          juce::String(statusCode),
                                      juce::dontSendNotification);
                });
              });
            } else {
              juce::MessageManager::callAsync([this]() {
                statusLabel.setText("Erro URL invalida",
                                    juce::dontSendNotification);
              });
            }
          });
    }
  }
}

void TradeComponent::createThumbnailsForMyFiles() {}
void TradeComponent::createThumbnailsForPartnerFiles() {}

void TradeComponent::removeSelectedUserFiles() {
  // Remove de trás para frente para não invalidar índices
  bool changed = false;
  for (int i = myFileSelections.size() - 1; i >= 0; --i) {
    if (myFileSelections[i]) {
      myFileNames.remove(i);
      if (i < myFullPaths.size())
        myFullPaths.remove(i);
      if (i < selectedCloudKeys.size()) {
        selectedCloudKeys.remove(i);
      }
      if (i < myFileThumbnails.size())
        myFileThumbnails.erase(myFileThumbnails.begin() + i);

      myFileSelections.erase(myFileSelections.begin() + i);
      changed = true;
    }
  }

  if (changed) {
    // Recalcular myFolderSizeBytes aproximado (ou zerar se vazio)
    if (myFileNames.isEmpty())
      myFolderSizeBytes = 0;

    myFilesList.updateContent();
    myFilesList.repaint();
    updateUIState();

    // Sincronização Híbrida (Mixed Files)
    // 1. Sempre atualiza o status/tamanho geral no servidor
    juce::String folderName = "Mixed Upload";
    if (myFileNames.size() > 0 && !myFullPaths.isEmpty()) {
      // Tenta pegar nome de pasta do primeiro arquivo local ou cloud
      juce::File f(myFullPaths[0]);
      if (f.existsAsFile())
        folderName = f.getParentDirectory().getFileName();
      else
        folderName = "Cloud Selection";
    }

    // Define como "ready" pois a remoção é instantânea
    api.updateParticipantStatus(authToken, currentRoomId, folderName, "ready",
                                myFolderSizeBytes, [](bool) {});

    // 2. Se houver arquivos de nuvem, sincroniza as chaves também
    if (!selectedCloudKeys.isEmpty()) {
      linkCloudFilesToTrade();
    }
  }
}

// ==============================================================================
// ERROR OVERLAY
// ==============================================================================
TradeComponent::ErrorOverlay::ErrorOverlay() {
  // Carrega imagem customizada
  juce::File imgFile =
      AssetsHelper::findAssetsDirectory().getChildFile("block.png");
  if (imgFile.existsAsFile()) {
    warningImage = juce::ImageFileFormat::loadFrom(imgFile);
  }

  addAndMakeVisible(titleLabel);
  titleLabel.setText("Erro", juce::dontSendNotification);
  titleLabel.setFont(juce::Font(24.0f, juce::Font::bold));
  titleLabel.setJustificationType(juce::Justification::centred);
  titleLabel.setColour(juce::Label::textColourId,
                       juce::Colours::white.withAlpha(0.9f));

  addAndMakeVisible(messageLabel);
  messageLabel.setFont(juce::Font(16.0f));
  messageLabel.setJustificationType(juce::Justification::centred);
  messageLabel.setColour(juce::Label::textColourId,
                         juce::Colours::white.withAlpha(0.7f));

  addAndMakeVisible(okButton);
  okButton.setButtonText("OK");
  okButton.setColour(juce::TextButton::buttonColourId,
                     juce::Colour(0xffe74c3c)); // Red
  okButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
}

void TradeComponent::updateStorageStats() {
  auto userInfo = api.getUserInfoFromToken(authToken);

  // Update usage labels
  myStatsStorageValue.setText(juce::String(userInfo.storageUsedGB, 2) + " / " +
                                  juce::String(userInfo.storageLimitGB, 1) +
                                  " GB",
                              juce::dontSendNotification);

  // Check limit
  double partnerSizeGB =
      (double)partnerFolderSizeBytes / (1024.0 * 1024.0 * 1024.0);
  double projectedUsage = userInfo.storageUsedGB + partnerSizeGB;

  // Se o uso projetado for maior que o limite, bloqueia e avisa
  if (projectedUsage > userInfo.storageLimitGB) {
    confirmBtn.setEnabled(false);
    confirmBtn.setButtonText("Sem espaço: Retire alguns arquivos");
  } else {
    // Se não houver problema de espaço, restaura o texto SE ele estiver com a
    // mensagem de erro. A habilitação do botão (setEnabled) deve ser gerida
    // pelo fluxo normal (se ambos estão prontos, etc), mas aqui garantimos
    // que NÃO fique bloqueado por espaço.
    if (confirmBtn.getButtonText().contains("Sem espaço")) {
      confirmBtn.setButtonText("Confirmar troca");
      // O estado enabled será reavaliado/mantido pelo restante da lógica,
      // mas se estava false SÓ por isso, podemos tentar reabilitar ou deixar
      // o updateUIState cuidar.
      // Assumindo que updateUIState chama isso no final, o estado 'correto'
      // de habilitação (baseado em ready/pending) já foi definido antes?
      // Não, updateUIState define enable based on 'isRestricted'.
      // O estado de 'Pronto' vs 'Pendente' afeta o status, não
      // necessariamente o botão (que serve para 'Confirmar' a intenção).
      // Vamos assumir true se não for restrito, ou manter o estado anterior?
      // O mais seguro é reabilitar se não for restrito.
      bool isRestricted =
          (userInfo.planId == "1" ||
           userInfo.planId.equalsIgnoreCase("iniciante") ||
           userInfo.planId.equalsIgnoreCase("iniciante_legacy"));
      if (!isRestricted)
        confirmBtn.setEnabled(true);
    }
  }
}

void TradeComponent::ErrorOverlay::paint(juce::Graphics &g) {
  g.fillAll(juce::Colours::black.withAlpha(0.85f));

  auto b = getLocalBounds();
  auto panel = b.withSizeKeepingCentre(400, 300);

  // Background do Painel
  // Background do Painel com Imagem
  if (warningImage.isValid()) {
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(panel.toFloat(), 16.0f);

    // Desenha a imagem cobrindo o painel inteiro (clipping)
    {
      juce::Graphics::ScopedSaveState save(g);
      g.reduceClipRegion(
          panel.toFloat().getSmallestIntegerContainer()); // Simplificado
      g.drawImage(warningImage, panel.toFloat(),
                  juce::RectanglePlacement::stretchToFit);
    }

    // Borda (opcional, mantendo estilo)
    g.setColour(juce::Colour(0xffe74c3c).withAlpha(0.5f));
    g.drawRoundedRectangle(panel.toFloat(), 16.0f, 2.0f);
  } else {
    // Fallback
    g.setColour(juce::Colour(0xff1a1b1e));
    g.fillRoundedRectangle(panel.toFloat(), 16.0f);
    g.setColour(juce::Colour(0xffe74c3c).withAlpha(0.3f));
    g.drawRoundedRectangle(panel.toFloat(), 16.0f, 2.0f);
  }
}

void TradeComponent::ErrorOverlay::resized() {
  auto b = getLocalBounds();
  auto panel = b.withSizeKeepingCentre(400, 300);

  int startY = panel.getY() + 110;
  titleLabel.setBounds(panel.getX(), startY, panel.getWidth(), 30);
  messageLabel.setBounds(panel.getX() + 20, startY + 40, panel.getWidth() - 40,
                         60);
  okButton.setBounds(panel.getX() + 100, panel.getBottom() - 60, 200, 40);
}

void TradeComponent::ErrorOverlay::setMessage(const juce::String &title,
                                              const juce::String &msg) {
  titleLabel.setText(title, juce::dontSendNotification);
  messageLabel.setText(msg, juce::dontSendNotification);
  setVisible(true);
  toFront(true);
}

void TradeComponent::showError(const juce::String &title,
                               const juce::String &msg) {
  errorOverlay.setMessage(title, msg);
}

/* --- END OF FILE TradeComponent.cpp --- */