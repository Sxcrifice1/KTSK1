/* --- START OF FILE AudioPlayerComponent.cpp --- */

#include "AudioPlayerComponent.h"
#include "AssetsHelper.h"
#include "FlatButtonLookAndFeel.h"
#include <algorithm>
#include <cmath>

// Helper para limpar nome do arquivo (Fallback)
static juce::String getCleanFileName(const juce::String &filename) {
  int underscorePos = filename.indexOf("_");
  if (underscorePos > 0 && underscorePos < 50) {
    return filename.substring(underscorePos + 1);
  }
  return filename;
}

// ==============================================================================
// CLASSE AUXILIAR: Painel de Input de Pitch (MODAL)
// ==============================================================================
class PitchInputPanel : public juce::Component {
public:
  PitchInputPanel(double currentValue,
                  std::function<void(double)> onValueConfirmed)
      : onConfirm(onValueConfirmed) {
    valueEditor.setText(juce::String(currentValue, 2), false);
    valueEditor.setJustification(juce::Justification::centred);
    valueEditor.setColour(juce::TextEditor::backgroundColourId,
                          juce::Colour(0xff0d1117));
    valueEditor.setColour(juce::TextEditor::textColourId, juce::Colours::white);
    valueEditor.setColour(juce::TextEditor::outlineColourId,
                          juce::Colours::transparentBlack);
    valueEditor.setInputRestrictions(10, "0123456789.-");

    valueEditor.onReturnKey = [this] { confirmAndClose(); };
    valueEditor.onEscapeKey = [this] {
      if (auto *p = findParentComponentOfClass<juce::CallOutBox>())
        p->exitModalState(0);
    };
    addAndMakeVisible(valueEditor);

    setupModeButton(btnDecimal, "x", "Multiplicador (Ex: 1.5x)");
    setupModeButton(btnSemitones, "st", "Semitons (Ex: +12 st)");
    setupModeButton(btnPercent, "%", "Porcentagem (Ex: 100%)");

    btnDecimal.setToggleState(true, juce::dontSendNotification);

    juce::MessageManager::callAsync([this]() {
      if (isVisible()) {
        valueEditor.grabKeyboardFocus();
        valueEditor.selectAll();
      }
    });
  }

  void resized() override {
    auto area = getLocalBounds().reduced(5);
    auto topArea = area.removeFromTop(25);

    int btnWidth = topArea.getWidth() / 3;
    btnDecimal.setBounds(topArea.removeFromLeft(btnWidth).reduced(1));
    btnSemitones.setBounds(topArea.removeFromLeft(btnWidth).reduced(1));
    btnPercent.setBounds(topArea.reduced(1));

    valueEditor.setBounds(area.removeFromTop(25).reduced(0, 2));
  }

  void paint(juce::Graphics &g) override {
    g.fillAll(juce::Colour(0xff1a1d24));
  }

private:
  juce::TextEditor valueEditor;
  juce::TextButton btnDecimal, btnSemitones, btnPercent;
  std::function<void(double)> onConfirm;

  void setupModeButton(juce::TextButton &btn, const juce::String &text,
                       const juce::String &tooltip) {
    btn.setButtonText(text);
    btn.setTooltip(tooltip);
    btn.setClickingTogglesState(true);
    btn.setRadioGroupId(1001);
    btn.setColour(juce::TextButton::buttonColourId,
                  juce::Colours::transparentBlack);
    btn.setColour(juce::TextButton::buttonOnColourId,
                  juce::Colours::white.withAlpha(0.2f));
    btn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    btn.setColour(juce::TextButton::textColourOffId, juce::Colours::grey);
    addAndMakeVisible(btn);
  }

  void confirmAndClose() {
    double val = valueEditor.getText().replace(",", ".").getDoubleValue();
    double ratio = 1.0;

    if (btnSemitones.getToggleState()) {
      ratio = std::pow(2.0, val / 12.0);
    } else if (btnPercent.getToggleState()) {
      ratio = val / 100.0;
    } else {
      ratio = val;
    }

    if (onConfirm)
      onConfirm(ratio);

    if (auto *p = findParentComponentOfClass<juce::CallOutBox>())
      p->exitModalState(0);
  }
};

// ==============================================================================
// CONSTRUTOR
// ==============================================================================
AudioPlayerComponent::AudioPlayerComponent(
    juce::AudioDeviceManager &deviceManager)
    : audioDeviceManager(deviceManager), thumbnailCache(5),
      thumbnail(64, formatManager, thumbnailCache), audioSourcePlayer(),
      timeLabel("Time Label", juce::String()),
      stretchButton("Stretch Button",
                    juce::DrawableButton::ImageOnButtonBackground) {
  // 1. Configuração de Audio
  formatManager.registerBasicFormats();
  audioDeviceManager.addAudioCallback(&audioSourcePlayer);

  // --- SOUNDTOUCH SETUP ---
  resampleSource =
      std::make_unique<SoundTouchAudioSource>(&transportSource, false);
  audioSourcePlayer.setSource(resampleSource.get());

  transportSource.addChangeListener(this);
  thumbnail.addChangeListener(this);

  // 2. Cores
  waveformColour = juce::Colours::white;
  playedWaveformColour = juce::Colours::white;
  backgroundColour = juce::Colour(0xff1a1d24).withAlpha(0.80f);

  // --- CARREGAMENTO DE ÍCONES (Dynamic Loading to avoid Heap Overflow) ---

  // 1. Setup Assets Directory
  juce::File assetsDir;
  juce::File explicitPath = AssetsHelper::findAssetsDirectory();
  if (explicitPath.isDirectory()) {
    assetsDir = explicitPath;
  } else {
    assetsDir = juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
                    .getChildFile("KitSync/Source/assets");
  }

  auto loadDrawableFromAsset =
      [&](const juce::String &filename) -> std::unique_ptr<juce::Drawable> {
    juce::File file = assetsDir.getChildFile(filename);
    if (!file.existsAsFile()) {
      auto children =
          assetsDir.findChildFiles(juce::File::findFiles, true, filename);
      if (children.size() > 0)
        file = children[0];
    }

    if (file.existsAsFile()) {
      auto image = juce::ImageCache::getFromFile(file);
      if (image.isValid()) {
        auto drawable = std::make_unique<juce::DrawableImage>();
        drawable->setImage(image);
        return drawable;
      }

      // Try to load as SVG if image failed or logic requires
      auto svg = std::unique_ptr<juce::Drawable>(
          juce::Drawable::createFromImageFile(file));
      if (svg)
        return svg;
    }
    return nullptr;
  };

  shareIcon = loadDrawableFromAsset("ShareRounded.svg");
  if (shareIcon)
    shareIcon->replaceColour(juce::Colours::black, juce::Colours::white);

  fileDragHandle.setIcon(shareIcon.get());
  fileDragHandle.onDragRequest = [this]() { return prepareWholeFileForDrag(); };
  fileDragHandle.setVisible(false);
  addAndMakeVisible(fileDragHandle);

  setabaixoIcon = loadDrawableFromAsset("Setabaixo.svg");
  if (setabaixoIcon) {
    setabaixoIcon->replaceColour(juce::Colours::black, juce::Colours::white);
    setabaixoIcon->replaceColour(juce::Colour(0xff000000),
                                 juce::Colours::white);
  }

  // --- KNOB ---
  knobIcon = loadDrawableFromAsset("Knob.png");
  if (!knobIcon) {
    knobIcon = loadDrawableFromAsset("Knob.svg");
  }
  if (knobIcon && !dynamic_cast<juce::DrawableImage *>(knobIcon.get()))
    knobIcon->replaceColour(juce::Colours::black, juce::Colours::white);

  // --- LOOP ---
  loopIcon = loadDrawableFromAsset("loop.png");
  if (!loopIcon)
    loopIcon = loadDrawableFromAsset("loop.svg");

  if (loopIcon && !dynamic_cast<juce::DrawableImage *>(loopIcon.get()))
    loopIcon->replaceColour(juce::Colours::black, juce::Colours::white);

  // --- PLAY / STOP ---
  playIcon = loadDrawableFromAsset("play.png");
  if (!playIcon)
    playIcon = loadDrawableFromAsset("play.svg");

  pauseIcon = loadDrawableFromAsset("Stop.png");
  if (!pauseIcon)
    pauseIcon = loadDrawableFromAsset("stop.svg");

  if (playIcon && !dynamic_cast<juce::DrawableImage *>(playIcon.get()))
    playIcon->replaceColour(juce::Colours::black, juce::Colours::white);
  if (pauseIcon && !dynamic_cast<juce::DrawableImage *>(pauseIcon.get()))
    pauseIcon->replaceColour(juce::Colours::black, juce::Colours::white);

  magnetIcon = loadDrawableFromAsset("magnet.png");
  if (!magnetIcon)
    magnetIcon = loadDrawableFromAsset("magnet.svg");

  if (magnetIcon && !dynamic_cast<juce::DrawableImage *>(magnetIcon.get()))
    magnetIcon->replaceColour(juce::Colours::black, juce::Colours::white);

  // Ícones Undo/Redo manuais (Paths)
  juce::Path pUndo;
  pUndo.startNewSubPath(15.0f, 10.0f);
  pUndo.lineTo(5.0f, 20.0f);
  pUndo.lineTo(15.0f, 30.0f);
  pUndo.startNewSubPath(5.0f, 20.0f);
  pUndo.lineTo(25.0f, 20.0f);
  auto dUndo = std::make_unique<juce::DrawablePath>();
  dUndo->setPath(pUndo);
  dUndo->setStrokeFill(juce::Colours::white);
  dUndo->setStrokeType(juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
  undoIcon = std::move(dUndo);

  juce::Path pRedo;
  pRedo.startNewSubPath(15.0f, 10.0f);
  pRedo.lineTo(25.0f, 20.0f);
  pRedo.lineTo(15.0f, 30.0f);
  pRedo.startNewSubPath(25.0f, 20.0f);
  pRedo.lineTo(5.0f, 20.0f);
  auto dRedo = std::make_unique<juce::DrawablePath>();
  dRedo->setPath(pRedo);
  dRedo->setStrokeFill(juce::Colours::white);
  dRedo->setStrokeType(juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
  redoIcon = std::move(dRedo);

  // --- ÍCONES DE VOLUME ---
  volumeIcon = loadDrawableFromAsset("Volume.png");
  if (!volumeIcon) {
    juce::Path pVol;
    pVol.startNewSubPath(5.0f, 15.0f);
    pVol.lineTo(10.0f, 15.0f);
    pVol.lineTo(20.0f, 5.0f);
    pVol.lineTo(20.0f, 35.0f);
    pVol.lineTo(10.0f, 25.0f);
    pVol.lineTo(5.0f, 25.0f);
    pVol.closeSubPath();
    pVol.startNewSubPath(24.0f, 15.0f);
    pVol.quadraticTo(28.0f, 20.0f, 24.0f, 25.0f);
    pVol.startNewSubPath(28.0f, 10.0f);
    pVol.quadraticTo(35.0f, 20.0f, 28.0f, 30.0f);

    auto dVol = std::make_unique<juce::DrawablePath>();
    dVol->setPath(pVol);
    dVol->setStrokeFill(juce::Colours::white);
    dVol->setStrokeType(juce::PathStrokeType(2.0f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
    dVol->setFill(juce::Colours::white);
    volumeIcon = std::move(dVol);
  } else if (!dynamic_cast<juce::DrawableImage *>(volumeIcon.get())) {
    volumeIcon->replaceColour(juce::Colours::black, juce::Colours::white);
  }

  // Ícone de Mute
  muteIcon = loadDrawableFromAsset("mute.png");
  if (!muteIcon) {
    juce::Path pMute;
    pMute.startNewSubPath(5.0f, 15.0f);
    pMute.lineTo(10.0f, 15.0f);
    pMute.lineTo(20.0f, 5.0f);
    pMute.lineTo(20.0f, 35.0f);
    pMute.lineTo(10.0f, 25.0f);
    pMute.lineTo(5.0f, 25.0f);
    pMute.closeSubPath();
    pMute.startNewSubPath(25.0f, 15.0f);
    pMute.lineTo(35.0f, 25.0f);
    pMute.startNewSubPath(35.0f, 15.0f);
    pMute.lineTo(25.0f, 25.0f);

    auto dMute = std::make_unique<juce::DrawablePath>();
    dMute->setPath(pMute);
    dMute->setStrokeFill(juce::Colours::grey);
    dMute->setStrokeType(juce::PathStrokeType(
        2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    dMute->setFill(juce::Colours::grey);
    muteIcon = std::move(dMute);
  } else if (!dynamic_cast<juce::DrawableImage *>(muteIcon.get())) {
    muteIcon->replaceColour(juce::Colours::black, juce::Colours::white);
  }

  // --- COMPONENTES UI: HEADER ---

  // Time Signature Control
  timeSigControl.onSignatureChanged = [this]() { repaint(); };
  addAndMakeVisible(timeSigControl);

  // BPM Control
  bpmControl.onBpmChanged = [this](double targetBpm) {
    saveState();
    currentBpm = targetBpm;
    if (baseBpm > 0.0) {
      double newRatio = currentBpm / baseBpm;
      speedSlider.setValue(newRatio, juce::sendNotification);
    }
    repaint();
  };
  addAndMakeVisible(bpmControl);

  // TAP Button
  tapButton.setButtonText("TAP");
  tapButton.setColour(juce::TextButton::buttonColourId,
                      juce::Colours::transparentBlack);
  tapButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
  tapButton.setColour(juce::TextButton::buttonOnColourId,
                      juce::Colours::white.withAlpha(0.2f));
  tapButton.setLookAndFeel(&flatLookAndFeel);
  tapButton.onClick = [this] { tapButtonClicked(); };
  addAndMakeVisible(tapButton);

  // Stretch Button
  stretchButton.setLookAndFeel(&flatLookAndFeel);
  stretchButton.setAlpha(0.0f);
  stretchButton.setRepaintsOnMouseActivity(true);
  stretchButton.onClick = [this]() {
    juce::PopupMenu menu;
    menu.addItem(1, "STRETCH (Tempo)", true,
                 speedModeComboBox.getSelectedId() == 1);
    menu.addItem(2, "TRANSPOSE (Pitch)", true,
                 speedModeComboBox.getSelectedId() == 2);
    menu.addItem(3, "VINYL (Rate)", true,
                 speedModeComboBox.getSelectedId() == 3);

    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(&stretchButton),
        [this](int result) {
          if (result > 0) {
            speedModeComboBox.setSelectedId(result);
            juce::String modeText;
            switch (result) {
            case 1:
              modeText = "STRETCH";
              break;
            case 2:
              modeText = "TRANSPOSE";
              break;
            case 3:
              modeText = "VINYL";
              break;
            default:
              modeText = "STRETCH";
              break;
            }
            stretchModeLabel.setText(modeText, juce::dontSendNotification);
            speedModeChanged();
          }
        });
  };
  addAndMakeVisible(stretchButton);

  stretchModeLabel.setText("STRETCH", juce::dontSendNotification);
  stretchModeLabel.setJustificationType(juce::Justification::centredLeft);
  stretchModeLabel.setColour(juce::Label::textColourId, juce::Colours::white);
  stretchModeLabel.setFont(juce::Font(14.0f, juce::Font::bold));
  stretchModeLabel.setInterceptsMouseClicks(false, false);
  addAndMakeVisible(stretchModeLabel);
  stretchModeLabel.onClick = [this]() { stretchButton.triggerClick(); };

  // --- Configuração STRETCH KNOB ---
  knobButton.setDrawable(knobIcon.get());
  knobButton.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
  knobButton.setRepaintsOnMouseActivity(true);
  knobButton.onMouseDown = [this](const juce::MouseEvent &e) {
    if (e.mods.isPopupMenu()) {
      showKnobMenu();
    } else {
      saveState();
      isKnobDragging = true;
      knobDragStartPos = e.getScreenPosition();
      knobDragStartValue = speedSlider.getValue();
    }
  };
  knobButton.onMouseDrag = [this](const juce::MouseEvent &e) {
    if (isKnobDragging) {
      int deltaY = knobDragStartPos.getY() - e.getScreenPosition().getY();
      double current = knobDragStartValue;
      // Logarithmic adjustment for feel? Or Linear on the value?
      // Keeping simple linear adjustment of value, mapping handles rotation.
      double newValue = juce::jlimit(0.5, 2.0, current + (deltaY * 0.005));
      speedSlider.setValue(newValue, juce::sendNotification);
    }
  };
  knobButton.onMouseUp = [this](const juce::MouseEvent &) {
    isKnobDragging = false;
  };
  knobButton.onMouseDoubleClick = [this]() {
    saveState();
    speedSlider.setValue(1.0, juce::sendNotification);
  };
  // Ensure default matches 1.0x (Center Up)
  knobButton.setRotationFromValue(1.0);
  addAndMakeVisible(knobButton);

  knobValueLabel.setText("1.00x", juce::dontSendNotification);
  // ... [keep label setup] ...

  // --- Configuração VOLUME KNOB ---
  // ... [Volume Knob setup] ...
  addAndMakeVisible(volumeKnob);

  // Force visible label
  addAndMakeVisible(volumeValueLabel);
  volumeValueLabel.setText("0.0 dB", juce::dontSendNotification);
  volumeValueLabel.setColour(juce::Label::textColourId, juce::Colours::white);
  volumeValueLabel.setJustificationType(juce::Justification::centred);
  volumeValueLabel.setFont(juce::Font(10.0f, juce::Font::bold));

  // Sync Initial State: 0.5 (Gain) at Center (-6dB)
  volumeSlider.setRange(0.0, 1.0);
  volumeSlider.setValue(0.5, juce::dontSendNotification);
  volumeKnob.setRotationByPercentage(0.5f);

  knobValueLabel.setText("1.00x", juce::dontSendNotification);
  knobValueLabel.setJustificationType(juce::Justification::centred);
  knobValueLabel.setColour(juce::Label::textColourId, juce::Colours::white);
  knobValueLabel.setFont(juce::Font(10.0f, juce::Font::bold));
  addAndMakeVisible(knobValueLabel);

  // Transport Buttons
  loopButton.setDrawable(loopIcon.get());
  loopButton.getProperties().set("isArrow", true);
  loopButton.getProperties().set("shadowRadius", 4);

  // --- CONFIGURAÇÃO SIMPLIFICADA ---
  loopButton.getProperties().set("iconFixedSize",
                                 30.0f);                // Ícone cravado em 30px
  loopButton.getProperties().set("shadowWidth", 35.0f); // Sombra de 40px
  loopButton.getProperties().set("shadowHeight", 35.0f);

  loopButton.setToggleButton(true);
  loopButton.setRepaintsOnMouseActivity(true);
  loopButton.onClick = [this]() {
    isLooping = !isLooping;
    loopButton.setToggleState(isLooping);
    updateLoopState();
  };
  addAndMakeVisible(loopButton);

  playButton.setDrawable(playIcon.get());
  playButton.getProperties().set("isArrow", true);
  playButton.getProperties().set("hoverAlpha", 0.4f);
  playButton.getProperties().set("clickAlpha", 0.4f);
  playButton.getProperties().set("shadowRadius", 8);

  // --- CONFIGURAÇÃO SIMPLIFICADA ---
  playButton.getProperties().set("iconFixedSize",
                                 30.0f); // Ícone cravado em 30px (Play um pouco
                                         // maior visualmente ou igual)
  playButton.getProperties().set("shadowWidth", 35.0f); // Sombra de 45px
  playButton.getProperties().set("shadowHeight", 35.0f);

  playButton.setRepaintsOnMouseActivity(true);
  playButton.onClick = [this]() { playButtonClicked(); };
  addAndMakeVisible(playButton);

  magnetButton.setDrawable(magnetIcon.get());
  magnetButton.getProperties().set("isArrow", true);
  magnetButton.getProperties().set("hoverAlpha", 0.4f);
  magnetButton.getProperties().set("clickAlpha", 0.4f);
  magnetButton.getProperties().set("shadowRadius", 4);

  // --- CONFIGURAÇÃO SIMPLIFICADA ---
  magnetButton.getProperties().set("iconFixedSize",
                                   30.0f); // Ícone cravado em 30px
  magnetButton.getProperties().set("shadowWidth", 35.0f); // Sombra de 40px
  magnetButton.getProperties().set("shadowHeight", 35.0f);

  magnetButton.setToggleButton(true);
  magnetButton.setRepaintsOnMouseActivity(true);
  magnetButton.onClick = [this]() {
    isMagnetActive = !isMagnetActive;
    magnetButton.setToggleState(isMagnetActive);
  };
  addAndMakeVisible(magnetButton);

  // Start animation timer at 30fps (33ms interval)
  startTimer(33);

  // --- Custom Arrow Icons ---
  // Loading from assets (Checking if files exist first would be good, but
  // assuming they do based on previous verification)
  // --- Custom Arrow Icons ---
  // Uses shared 'loadDrawableFromAsset' defined at top of constructor

  auto customUndo = loadDrawableFromAsset("setaesquerda.png");
  if (customUndo != nullptr) {
    undoIcon = std::move(customUndo);
  }
  undoButton.setDrawable(undoIcon.get());

  undoButton.setDrawBorder(false); // No border
  undoButton.getProperties().set("isArrow", true);
  undoButton.getProperties().set("shape", "leftPill"); // Shape Left
  undoButton.getProperties().set("shadowRadius", 7);   // CONFIG: Sombra

  // --- CONFIGURAÇÃO SIMPLIFICADA (SETINHAS) ---
  undoButton.getProperties().set("iconFixedSize", 25.0f); // Tamanho do Ícone
  undoButton.getProperties().set("shadowWidth", 60.0f);   // Largura da Sombra
  undoButton.getProperties().set("shadowHeight", 28.0f);  // Altura da Sombra
  undoButton.setRepaintsOnMouseActivity(true);
  undoButton.onClick = [this]() { performUndo(); };
  undoButton.setEnabled(false);
  undoButton.setLookAndFeel(&flatLookAndFeel);
  addChildComponent(undoButton);

  auto customRedo = loadDrawableFromAsset("setadireita.png");
  if (customRedo != nullptr) {
    redoIcon = std::move(customRedo);
  }
  redoButton.setDrawable(redoIcon.get());

  redoButton.setDrawBorder(false); // No border
  redoButton.getProperties().set("isArrow", true);
  redoButton.getProperties().set("shape", "rightPill"); // Shape Right
  redoButton.getProperties().set("shadowRadius", 7);    // CONFIG: Sombra

  // --- CONFIGURAÇÃO SIMPLIFICADA (SETINHAS) ---
  redoButton.getProperties().set("iconFixedSize", 25.0f); // Tamanho do Ícone
  redoButton.getProperties().set("shadowWidth", 60.0f);   // Largura da Sombra
  redoButton.getProperties().set("shadowHeight", 28.0f);  // Altura da Sombra
  redoButton.setRepaintsOnMouseActivity(true);
  redoButton.onClick = [this]() { performRedo(); };
  redoButton.setEnabled(false);
  redoButton.setLookAndFeel(&flatLookAndFeel);
  addChildComponent(redoButton);

  // --- CONTROLES DE VOLUME ---
  // --- CONTROLES DE VOLUME (KNOB) ---
  volumeKnob.setDrawable(knobIcon.get());
  volumeKnob.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
  volumeKnob.setRepaintsOnMouseActivity(true);

  volumeKnob.onMouseDown = [this](const juce::MouseEvent &e) {
    isKnobDragging = true;
    knobDragStartPos = e.getScreenPosition();
    knobDragStartValue = volumeSlider.getValue();
  };

  volumeKnob.onMouseDrag = [this](const juce::MouseEvent &e) {
    if (isKnobDragging) {
      int deltaY = knobDragStartPos.getY() - e.getScreenPosition().getY();
      double current = knobDragStartValue;
      // Reverted to 0.0 to 1.0 range
      double newVol = juce::jlimit(0.0, 1.0, current + (deltaY * 0.005));
      volumeSlider.setValue(newVol, juce::sendNotification);
    }
  };

  volumeKnob.onMouseUp = [this](const juce::MouseEvent &) {
    isKnobDragging = false;
  };

  volumeKnob.onMouseWheel = [this](const juce::MouseEvent &,
                                   const juce::MouseWheelDetails &wheel) {
    double val = volumeSlider.getValue();
    val += (wheel.deltaY > 0) ? 0.05 : -0.05;
    volumeSlider.setValue(juce::jlimit(0.0, 1.0, val), juce::sendNotification);
  };

  addAndMakeVisible(volumeKnob);
  volumeKnob.setRotationByPercentage(
      volumeSlider.getValue()); // 0.5 maps to Center

  // --- Volume Value Label ---
  volumeValueLabel.setText("-6.0 dB", juce::dontSendNotification);
  volumeValueLabel.setJustificationType(juce::Justification::centred);
  volumeValueLabel.setColour(juce::Label::textColourId, juce::Colours::white);
  volumeValueLabel.setFont(juce::Font(10.0f, juce::Font::bold));
  addAndMakeVisible(volumeValueLabel);

  volumeSlider.setSliderStyle(juce::Slider::LinearVertical);
  volumeSlider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
  volumeSlider.setRange(0.0, 1.0);
  volumeSlider.setValue(0.5); // Default to Center (approx -6dB)
  volumeSlider.setColour(juce::Slider::trackColourId, juce::Colour(0xff30363d));
  volumeSlider.setColour(juce::Slider::backgroundColourId,
                         juce::Colour(0xff1a1d24));
  volumeSlider.setColour(juce::Slider::thumbColourId, juce::Colours::white);
  volumeSlider.onValueChange = [this]() { volumeChanged(); };

  // Evitar que o slider roube foco do teclado
  volumeSlider.setWantsKeyboardFocus(false);

  addChildComponent(volumeSlider);

  timeLabel.setText("0:00 / 0:00", juce::dontSendNotification);
  timeLabel.setJustificationType(juce::Justification::centred);
  timeLabel.setColour(juce::Label::textColourId, juce::Colours::white);
  timeLabel.setFont(juce::Font(15.0f, juce::Font::bold));
  addAndMakeVisible(timeLabel);

  speedSlider.setRange(0.5, 2.0, 0.01);
  speedSlider.setValue(1.0);
  speedSlider.addListener(this);

  // Evitar que o slider roube foco do teclado
  speedSlider.setWantsKeyboardFocus(false);

  addChildComponent(speedSlider);

  speedModeComboBox.addItem("STRETCH", 1);
  speedModeComboBox.addItem("TRANSPOSE", 2);
  speedModeComboBox.addItem("VINYL", 3);
  speedModeComboBox.setSelectedId(1);
  addChildComponent(speedModeComboBox);

  setWantsKeyboardFocus(true);
  startTimerHz(60);
}

AudioPlayerComponent::~AudioPlayerComponent() {
  audioSourcePlayer.setSource(nullptr);
  audioDeviceManager.removeAudioCallback(&audioSourcePlayer);
  transportSource.setSource(nullptr);
  resampleSource.reset();
  readerSource.reset();
}

void AudioPlayerComponent::moved() {}

void AudioPlayerComponent::stop() {
  if (transportSource.isPlaying())
    transportSource.stop();

  transportSource.setPosition(0.0);

  if (playIcon)
    playButton.setDrawable(playIcon.get());
}

// --- ADICIONE ESTE BLOCO ---
void AudioPlayerComponent::play() {
  if (isLoaded) {
    transportSource.start();
    if (pauseIcon)
      playButton.setDrawable(pauseIcon.get());
  }
}
// ==============================================================================
// VOLUME E MUTE
// ==============================================================================

void AudioPlayerComponent::setGain(float gain) {
  float clampedGain = juce::jlimit(0.0f, 1.0f, gain);
  transportSource.setGain(clampedGain);
  volumeSlider.setValue(clampedGain, juce::dontSendNotification);
  volumeKnob.setRotationByPercentage(clampedGain); // 0-1 mapping

  float db = juce::Decibels::gainToDecibels(clampedGain);
  juce::String dbText =
      (clampedGain <= 0.001f)
          ? "-inf"
          : ((db > 0 ? "+" : "") + juce::String(db, 1) + " dB");
  volumeValueLabel.setText(dbText, juce::dontSendNotification);

  if (clampedGain > 0.001f) {
    previousVolume = clampedGain;
  }
}

void AudioPlayerComponent::volumeChanged() {
  float volume = (float)volumeSlider.getValue();
  transportSource.setGain(volume);
  volumeKnob.setRotationByPercentage(volume); // 0-1 mapping

  float db = juce::Decibels::gainToDecibels(volume);
  juce::String dbText =
      (volume <= 0.001f) ? "-inf"
                         : ((db > 0 ? "+" : "") + juce::String(db, 1) + " dB");
  volumeValueLabel.setText(dbText, juce::dontSendNotification);

  if (volume > 0.001f) {
    previousVolume = volume;
  }
}

void AudioPlayerComponent::muteClicked() {
  if (volumeSlider.getValue() > 0.0) {
    previousVolume = volumeSlider.getValue();
    volumeSlider.setValue(0.0);
  } else {
    volumeSlider.setValue(previousVolume > 0.0 ? previousVolume : 0.8);
  }
}

// ==============================================================================
// LÓGICA DE TAP E BPM
// ==============================================================================

void AudioPlayerComponent::tapButtonClicked() {
  tapButton.setToggleState(true, juce::dontSendNotification);
  juce::Timer::callAfterDelay(100, [this]() {
    tapButton.setToggleState(false, juce::dontSendNotification);
  });

  double currentTime = juce::Time::getMillisecondCounterHiRes();
  if (currentTime - lastTapTime > 2000.0) {
    tapTimes.clear();
  }

  if (lastTapTime > 0.0) {
    double diff = currentTime - lastTapTime;
    tapTimes.push_back(diff);
    if (tapTimes.size() > 4)
      tapTimes.erase(tapTimes.begin());
    if (tapTimes.size() >= 1) {
      double sum = 0.0;
      for (double t : tapTimes)
        sum += t;
      double avg = sum / tapTimes.size();
      if (avg > 0) {
        double bpm = 60000.0 / avg;
        bpm = std::round(bpm);
        bpm = juce::jlimit(40.0, 300.0, bpm);
        baseBpm = bpm;
        currentBpm = bpm;
        bpmControl.setValue(currentBpm);
        speedSlider.setValue(1.0, juce::sendNotification);
        saveState();
        repaint();
      }
    }
  }
  lastTapTime = currentTime;
}

// ==============================================================================
// SISTEMA DE UNDO / REDO
// ==============================================================================

AudioPlayerComponent::PlayerState
AudioPlayerComponent::getCurrentState() const {
  PlayerState s;
  if (currentFile.existsAsFile())
    s.filePath = currentFile.getFullPathName();
  s.selectionStart = selectionStartTime;
  s.selectionEnd = selectionEndTime;
  s.hasSelection = hasSelection;
  s.speed = speedSlider.getValue();
  s.detectedBpm = currentBpm;
  // --- UNDO: Salva o nome original também ---
  s.originalNameState = currentOriginalName;
  return s;
}

void AudioPlayerComponent::applyState(const PlayerState &state) {
  if (state.filePath.isNotEmpty()) {
    if (currentFile.getFullPathName() != state.filePath) {
      juce::File restoredFile(state.filePath);
      if (restoredFile.existsAsFile())
        restoreAudioFileState(restoredFile);
    }
  }

  // --- UNDO: Restaura o nome original ---
  if (state.originalNameState.isNotEmpty()) {
    currentOriginalName = state.originalNameState;
  }

  selectionStartTime = state.selectionStart;
  selectionEndTime = state.selectionEnd;
  hasSelection = state.hasSelection;
  currentBpm = state.detectedBpm;
  bpmControl.setValue(currentBpm);
  speedSlider.setValue(state.speed, juce::dontSendNotification);
  if (resampleSource) {
    setSpeed(state.speed);
  }
  knobButton.setRotationFromValue(state.speed);
  knobValueLabel.setText(juce::String(state.speed, 2) + "x",
                         juce::dontSendNotification);
  repaint();
}

void AudioPlayerComponent::saveState() {
  PlayerState current = getCurrentState();
  if (!undoStack.empty() && undoStack.back() == current)
    return;
  undoStack.push_back(current);
  redoStack.clear();
  updateUndoRedoButtons();
}

void AudioPlayerComponent::performUndo() {
  if (undoStack.empty())
    return;
  redoStack.push_back(getCurrentState());
  PlayerState prev = undoStack.back();
  undoStack.pop_back();
  applyState(prev);
  updateUndoRedoButtons();
}

void AudioPlayerComponent::performRedo() {
  if (redoStack.empty())
    return;
  undoStack.push_back(getCurrentState());
  PlayerState next = redoStack.back();
  redoStack.pop_back();
  applyState(next);
  updateUndoRedoButtons();
}

void AudioPlayerComponent::updateUndoRedoButtons() {
  undoButton.setEnabled(!undoStack.empty());
  redoButton.setEnabled(!redoStack.empty());
  undoButton.repaint();
  redoButton.repaint();
}

bool AudioPlayerComponent::keyPressed(const juce::KeyPress &key) {
  if (key.getModifiers().isCommandDown() && key.getKeyCode() == 'Z') {
    if (key.getModifiers().isShiftDown())
      performRedo();
    else
      performUndo();
    return true;
  }

  if (key.getKeyCode() == juce::KeyPress::spaceKey) {
    playButtonClicked();
    return true;
  }

  return false;
}

void AudioPlayerComponent::rewindButtonClicked() {
  transportSource.setPosition(0.0);
}

// ==============================================================================
// HELPERS E EXPORTAÇÃO
// ==============================================================================

float AudioPlayerComponent::timeToX(double time,
                                    const juce::Rectangle<int> &area) const {
  if (zoomLevel <= 0.0)
    return (float)area.getX();
  auto visibleDuration = thumbnail.getTotalLength() / zoomLevel;
  return visibleDuration <= 0.0
             ? (float)area.getX()
             : area.getX() + (float)((time - viewStartTime) / visibleDuration *
                                     area.getWidth());
}
double AudioPlayerComponent::xToTime(float x,
                                     const juce::Rectangle<int> &area) const {
  if (area.getWidth() <= 0)
    return 0.0;
  auto visibleDuration = thumbnail.getTotalLength() / zoomLevel;
  return viewStartTime +
         ((x - area.getX()) / (double)area.getWidth() * visibleDuration);
}

// ==============================================================================
// PREPARE WHOLE FILE DRAG (ATUALIZADO PARA NOME LIMPO)
// ==============================================================================
juce::File AudioPlayerComponent::prepareWholeFileForDrag() {
  if (!currentFile.existsAsFile())
    return juce::File();

  auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory);
  auto kitSyncRoot = tempDir.getChildFile("KitSync_Drag");
  if (!kitSyncRoot.exists())
    kitSyncRoot.createDirectory();

  // 1. Usa o nome guardado em vez do hash
  juce::String baseName = currentOriginalName;
  if (baseName.isEmpty())
    baseName = "AudioSample";

  juce::String ext = currentFile.getFileExtension();

  // Se for mp3/ogg e formos processar, forçar .wav no nome de saída
  bool isCompressed =
      (ext.equalsIgnoreCase(".mp3") || ext.equalsIgnoreCase(".ogg"));

  double ratio = speedSlider.getValue();
  int modeId = speedModeComboBox.getSelectedId();
  juce::String suffix = "";

  bool hasProcessing = (std::abs(ratio - 1.0) > 0.001);

  if (hasProcessing) {
    if (modeId == 1)
      suffix += "_Stretch";
    else if (modeId == 2)
      suffix += "_Pitch";
    else if (modeId == 3)
      suffix += "_Vinyl";
    suffix += juce::String(ratio, 2).replace(".", "");
    if (isCompressed)
      ext = ".wav";
  }

  juce::String finalName = baseName + suffix + ext;
  juce::File outputFile = kitSyncRoot.getChildFile(finalName);

  // Se já existir, deleta para garantir arquivo novo
  if (outputFile.exists())
    outputFile.deleteFile();

  // Se não tiver processamento, apenas copia
  if (!hasProcessing) {
    if (currentFile.copyFileTo(outputFile))
      return outputFile;
  } else {
    // --- Renderização com SoundTouch ---
    std::unique_ptr<juce::AudioFormatReader> reader(
        formatManager.createReaderFor(currentFile));
    if (!reader)
      return juce::File();

    juce::AudioFormatReaderSource readerSrc(reader.get(), false);
    readerSrc.prepareToPlay(2048, reader->sampleRate);

    SoundTouchAudioSource exportProcessor(&readerSrc, false);
    exportProcessor.prepareToPlay(2048, reader->sampleRate);
    exportProcessor.setTempo(1.0);
    exportProcessor.setRate(1.0);
    exportProcessor.setPitch(1.0);

    if (modeId == 1)
      exportProcessor.setTempo(ratio);
    else if (modeId == 2)
      exportProcessor.setPitch(ratio);
    else if (modeId == 3)
      exportProcessor.setRate(ratio);
    else
      exportProcessor.setTempo(ratio);

    double duration = reader->lengthInSamples / reader->sampleRate;
    double outputDuration = duration;
    if (modeId == 1 || modeId == 3)
      outputDuration = duration / ratio;

    juce::int64 numSamplesOutput =
        (juce::int64)(outputDuration * reader->sampleRate) + 8192;
    juce::AudioBuffer<float> buffer(reader->numChannels, (int)numSamplesOutput);
    juce::AudioSourceChannelInfo info(&buffer, 0, (int)numSamplesOutput);

    buffer.clear();
    readerSrc.setNextReadPosition(0);
    exportProcessor.getNextAudioBlock(info);

    juce::int64 validSamples =
        (juce::int64)(outputDuration * reader->sampleRate);
    if (validSamples == 0 && outputDuration > 0)
      validSamples = 1;
    if (validSamples > buffer.getNumSamples())
      validSamples = buffer.getNumSamples();

    juce::WavAudioFormat wavFormat;
    // Salva com o nome limpo (outputFile)
    std::unique_ptr<juce::AudioFormatWriter> writer(wavFormat.createWriterFor(
        new juce::FileOutputStream(outputFile), reader->sampleRate,
        reader->numChannels, 24, {}, 0));
    if (writer) {
      writer->writeFromAudioSampleBuffer(buffer, 0, (int)validSamples);
      writer->flush();
      return outputFile;
    }
  }
  return juce::File();
}

// ==============================================================================
// RENDER SELECTION (ATUALIZADO PARA NOME LIMPO)
// ==============================================================================
juce::File AudioPlayerComponent::renderSelectedRegionToFile() {
  if (!currentFile.existsAsFile() || !hasSelection)
    return juce::File();

  double start = std::min(selectionStartTime, selectionEndTime);
  double end = std::max(selectionStartTime, selectionEndTime);
  double duration = end - start;

  if (duration <= 0.0000001)
    return juce::File();

  auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                     .getChildFile("KitSync_Cut");
  if (!tempDir.exists())
    tempDir.createDirectory();

  // 1. Usa o nome guardado
  juce::String baseName = currentOriginalName;
  if (baseName.isEmpty())
    baseName = "Sample";

  juce::String suffix = "_Cut";
  double ratio = speedSlider.getValue();

  if (std::abs(ratio - 1.0) > 0.01) {
    juce::String pitchVal = juce::String(ratio, 1).replace(".", "");
    suffix += "_Pitch" + pitchVal;
  }

  // Recortes sempre viram WAV
  juce::String finalName = baseName + suffix + ".wav";
  juce::File outputFile = tempDir.getChildFile(finalName);

  if (outputFile.exists())
    outputFile.deleteFile();

  // --- Renderização ---
  std::unique_ptr<juce::AudioFormatReader> reader(
      formatManager.createReaderFor(currentFile));
  if (!reader)
    return juce::File();

  juce::AudioFormatReaderSource readerSrc(reader.get(), false);
  readerSrc.prepareToPlay(2048, reader->sampleRate);

  SoundTouchAudioSource exportProcessor(&readerSrc, false);
  exportProcessor.prepareToPlay(2048, reader->sampleRate);

  int modeId = speedModeComboBox.getSelectedId();
  exportProcessor.setTempo(1.0);
  exportProcessor.setRate(1.0);
  exportProcessor.setPitch(1.0);

  if (modeId == 1)
    exportProcessor.setTempo(ratio);
  else if (modeId == 2)
    exportProcessor.setPitch(ratio);
  else if (modeId == 3)
    exportProcessor.setRate(ratio);
  else
    exportProcessor.setTempo(ratio);

  readerSrc.setNextReadPosition((juce::int64)(start * reader->sampleRate));

  double outputDuration = duration;
  if (modeId == 1 || modeId == 3)
    outputDuration = duration / ratio;

  juce::int64 numSamplesOutput =
      (juce::int64)(outputDuration * reader->sampleRate) + 4096;

  juce::AudioBuffer<float> buffer(reader->numChannels, (int)numSamplesOutput);
  juce::AudioSourceChannelInfo info(&buffer, 0, (int)numSamplesOutput);

  buffer.clear();
  exportProcessor.getNextAudioBlock(info);

  juce::int64 validSamples = (juce::int64)(outputDuration * reader->sampleRate);
  if (validSamples == 0 && outputDuration > 0)
    validSamples = 1;
  if (validSamples > buffer.getNumSamples())
    validSamples = buffer.getNumSamples();

  juce::WavAudioFormat wavFormat;
  std::unique_ptr<juce::AudioFormatWriter> writer(wavFormat.createWriterFor(
      new juce::FileOutputStream(outputFile), reader->sampleRate,
      reader->numChannels, 24, {}, 0));

  if (writer) {
    writer->writeFromAudioSampleBuffer(buffer, 0, (int)validSamples);
    writer->flush();
    return outputFile;
  }

  return juce::File();
}

// ==============================================================================
// PAINT & RESIZED
// ==============================================================================

void AudioPlayerComponent::drawGrid(juce::Graphics &g,
                                    juce::Rectangle<int> area) {
  if (currentBpm <= 1.0)
    return;
  double secondsPerBeat = 60.0 / currentBpm;
  auto sig = timeSigControl.getCurrentSignature();
  int numerator = (sig.numerator > 0) ? sig.numerator : 4;
  double visibleDuration = thumbnail.getTotalLength() / zoomLevel;
  double startSeconds = viewStartTime;
  double endSeconds =
      juce::jmin(viewStartTime + visibleDuration, thumbnail.getTotalLength());
  long long firstBeatIndex =
      static_cast<long long>(std::floor(startSeconds / secondsPerBeat));
  for (long long beat = firstBeatIndex;; ++beat) {
    double beatTime = beat * secondsPerBeat;
    if (beatTime > endSeconds)
      break;
    if (beatTime >= startSeconds) {
      float xPos = timeToX(beatTime, area);
      bool isBarStart = (beat % numerator == 0);
      g.setColour(isBarStart ? juce::Colours::white.withAlpha(0.2f)
                             : juce::Colours::white.withAlpha(0.05f));
      g.drawLine(xPos, (float)area.getY(), xPos, (float)area.getBottom(), 1.0f);
    }
  }
}

void AudioPlayerComponent::paint(juce::Graphics &g) {
  auto bounds = getLocalBounds();
  // Background removido para transparência
  // g.fillAll(juce::Colour(0xff0d1117).withAlpha(0.50f));

  int waveformHeight = static_cast<int>(bounds.getHeight() * 0.50f);
  auto waveformBounds = bounds.removeFromTop(waveformHeight);

  // Waveform Background removido
  // g.setColour(backgroundColour);
  // g.fillRoundedRectangle(waveformBounds.toFloat().reduced(8), 10.0f);
  auto waveformArea = waveformBounds.reduced(15, 10).translated(0, 14);

  if (isLoaded) {
    g.saveState();
    g.reduceClipRegion(waveformArea);
    drawGrid(g, waveformArea);
    g.restoreState();
  }
  if (isLoaded && thumbnail.getTotalLength() > 0.0) {
    g.saveState();
    g.reduceClipRegion(waveformArea);
    auto totalLength = thumbnail.getTotalLength();
    auto visibleDuration = totalLength / zoomLevel;
    auto endTime = juce::jmin(viewStartTime + visibleDuration, totalLength);

    // NEW: High Res Mode
    if (visibleDuration < 0.5) { // Threshold: 500ms
      drawRawWaveform(g, waveformArea);
    } else {
      g.setColour(waveformColour);
      thumbnail.drawChannel(g, waveformArea, viewStartTime, endTime, 0, 1.0f);
    }

    if (hasSelection) {
      double visualStart = std::min(selectionStartTime, selectionEndTime);
      double visualEnd = std::max(selectionStartTime, selectionEndTime);
      float xStart = timeToX(visualStart, waveformArea);
      float xEnd = timeToX(visualEnd, waveformArea);
      g.setColour(juce::Colours::black.withAlpha(0.25f));
      g.fillRect(xStart, (float)waveformArea.getY(), xEnd - xStart,
                 (float)waveformArea.getHeight());
      g.setColour(juce::Colours::darkgrey);
      g.drawLine(xStart, (float)waveformArea.getY(), xStart,
                 (float)waveformArea.getBottom(), 2.0f);
      g.drawLine(xEnd, (float)waveformArea.getY(), xEnd,
                 (float)waveformArea.getBottom(), 2.0f);
    }
    auto currentPosition = transportSource.getCurrentPosition();
    if (currentPosition >= viewStartTime && currentPosition <= endTime) {
      float xPos = timeToX(currentPosition, waveformArea);
      g.setColour(juce::Colours::darkgrey);
      g.drawLine(xPos, (float)waveformArea.getY(), xPos,
                 (float)waveformArea.getBottom(), 2.5f);
    }
    g.restoreState();
  } else {
    g.setColour(juce::Colour(0xff8b949e).withAlpha(0.4f));
    g.setFont(juce::Font(13.0f));
    g.drawText("Selecione um arquivo de audio", waveformArea,
               juce::Justification::centred);
  }
  if (isFileDragOver) {
    auto dragBounds = waveformBounds.toFloat().reduced(8, 0).translated(
        0, 14); // Mais para baixo

    g.setColour(juce::Colours::grey.withAlpha(0.2f)); // Mais cinza e fraco
    g.fillRoundedRectangle(dragBounds, 20.0f);

    g.setColour(juce::Colours::white.withAlpha(0.2f)); // Borda mais fraca
    g.drawRoundedRectangle(dragBounds, 20.0f, 2.0f);
  }

  auto controlsArea = bounds;
  // Controls Background removido
  // g.setColour(backgroundColour);
  // g.fillRoundedRectangle(controlsArea.toFloat().reduced(8), 10.0f);

  if (setabaixoIcon) {
    auto labelBounds = stretchModeLabel.getBounds();
    float iconSize = 10.0f;
    float xPos = static_cast<float>(labelBounds.getRight() + 2);
    float yPos =
        static_cast<float>(labelBounds.getCentreY()) - (iconSize / 2.0f);
    auto iconBounds = juce::Rectangle<float>(xPos, yPos, iconSize, iconSize);
    float opacity = (stretchButton.isMouseOver() && !stretchButton.isDown()) ||
                            stretchButton.isDown()
                        ? 0.85f
                        : 1.0f;
    auto iconCopy = setabaixoIcon->createCopy();
    iconCopy->replaceColour(juce::Colours::black,
                            juce::Colours::white.withAlpha(opacity));
    iconCopy->replaceColour(juce::Colours::white,
                            juce::Colours::white.withAlpha(opacity));
    iconCopy->drawWithin(g, iconBounds, juce::RectanglePlacement::centred,
                         opacity);
  }
}

/* --- EM AudioPlayerComponent.cpp --- */

void AudioPlayerComponent::resized() {
  auto bounds = getLocalBounds();
  int waveformHeight = static_cast<int>(bounds.getHeight() * 0.60f);
  auto waveformBounds = bounds.removeFromTop(waveformHeight);

  if (isLoaded) {
    // ==========================================================
    // 🎯 CONFIGURAÇÃO DE POSICIONAMENTO (BARRAS SUPERIORES)
    // ==========================================================

    // 👇👇👇 CONTROLE MESTRE DE ALTURA 👇👇👇
    // Aumente este valor para empurrar tudo para baixo.
    int margemTopoAbsoluta = -5;

    // --- Dimensões ---
    int btnClickSize = 35; // Altura da área de clique da seta
    int handleHeight = 24; // Altura do botão WAV e textos

    // --- Cálculos Automáticos (Não precisa mexer aqui) ---
    // 1. A Seta fica na posição definida
    int arrowY = margemTopoAbsoluta;

    // 2. O botão WAV desce para alinhar o centro com a seta
    int wavDistanciaTopo = arrowY + (btnClickSize - handleHeight) / 2;

    // 3. BPM e TAP seguem a linha do WAV
    int topMargin = wavDistanciaTopo;

    // --- Posição Horizontal ---
    int wavDistanciaEsquerda = 12;
    int setinhasDistanciaEsquerda = 130;

    // --- Estilo das Setas (Pílula) ---
    float sombraLargura = 28.0f;
    float sombraAltura = 20.0f;
    float tamanhoIcone = 16.0f;
    int gapEntreSetas = 1;

    // ========================================
    // APLICAÇÃO DO LAYOUT
    // ========================================

    int handleWidth = 80;

    // 1. Posicionar WAV
    fileDragHandle.setBounds(getWidth() - handleWidth - wavDistanciaEsquerda,
                             wavDistanciaTopo, handleWidth, handleHeight);

    fileDragHandle.setColour(juce::TextButton::buttonColourId,
                             juce::Colours::transparentBlack);
    fileDragHandle.setVisible(true);
    fileDragHandle.toFront(false);

    // 2. Posicionar Setinhas (Undo/Redo)
    int baseX = getWidth() - setinhasDistanciaEsquerda;

    // REDO (Direita ->)
    redoButton.setBounds(baseX, arrowY, btnClickSize, btnClickSize);
    redoButton.getProperties().set("shape", "rightPill");
    redoButton.getProperties().set("shadowWidth", sombraLargura);
    redoButton.getProperties().set("shadowHeight", sombraAltura);
    redoButton.getProperties().set("iconFixedSize", tamanhoIcone);

    // UNDO (Esquerda <-)
    undoButton.setBounds(baseX - (int)sombraLargura - gapEntreSetas, arrowY,
                         btnClickSize, btnClickSize);
    undoButton.getProperties().set("shape", "leftPill");
    undoButton.getProperties().set("shadowWidth", sombraLargura);
    undoButton.getProperties().set("shadowHeight", sombraAltura);
    undoButton.getProperties().set("iconFixedSize", tamanhoIcone);

    undoButton.setDrawBorder(false);
    redoButton.setDrawBorder(false);

    // 3. Compasso (Esquerda)
    int gridWidth = 50;
    timeSigControl.setBounds(15, topMargin - 2, gridWidth, handleHeight);

    // 4. BPM (Centro)
    int centerGroupWidth = 100;
    int centerX = waveformBounds.getCentreX() - (centerGroupWidth / 2);
    bpmControl.setBounds(centerX, topMargin, 50, handleHeight);

    // 5. TAP (Ao lado do BPM)
    tapButton.setBounds(bpmControl.getRight() + 4, topMargin + 1, 35, 21);

    // Visibilidade
    timeSigControl.setVisible(true);
    bpmControl.setVisible(true);
    tapButton.setVisible(true);
    undoButton.setVisible(true);
    redoButton.setVisible(true);
  } else {
    // Esconde tudo se não tiver áudio carregado
    fileDragHandle.setVisible(false);
    timeSigControl.setVisible(false);
    bpmControl.setVisible(false);
    tapButton.setVisible(false);
    undoButton.setVisible(false);
    redoButton.setVisible(false);
  }

  // ========================================
  // LAYOUT DOS CONTROLES INFERIORES (PLAYER)
  // ========================================
  int labelHeight = 18;
  int labelWidth = 120;
  auto middleArea = bounds.removeFromTop(labelHeight);
  timeLabel.setBounds(middleArea.getCentreX() - labelWidth / 2,
                      middleArea.getCentreY() - labelHeight / 2 - 0.5,
                      labelWidth, labelHeight);

  auto controlsArea = bounds.reduced(15, 5);
  int stretchBoxWidth = 90;
  int stretchBoxHeight = 24;
  int knobButtonSize = 38;
  int knobValueLabelHeight = 16;

  int verticalOffset = -10;
  int stretchButtonY =
      middleArea.getCentreY() - stretchBoxHeight / 2 + verticalOffset + 10;
  int columnWidth = controlsArea.getWidth() / 3;
  int leftColumnX = controlsArea.getX();
  int leftColumnCenterX = leftColumnX + columnWidth / 2;

  int knobOffsetY = 10;
  int stretchGroupOffsetX = -1;
  int stretchButtonX =
      (leftColumnCenterX - stretchBoxWidth / 2) + stretchGroupOffsetX;

  stretchButton.setBounds(stretchButtonX, stretchButtonY, stretchBoxWidth,
                          stretchBoxHeight);

  int labelX = stretchButtonX + 8;
  stretchModeLabel.setBounds(labelX, stretchButtonY, 55, stretchBoxHeight);

  int knobGroupHeight = knobButtonSize + 4 + knobValueLabelHeight;
  int knobGroupY = controlsArea.getCentreY() - knobGroupHeight / 2 +
                   verticalOffset + knobOffsetY;

  knobButton.setBounds((leftColumnCenterX - knobButtonSize / 2) +
                           stretchGroupOffsetX,
                       knobGroupY, knobButtonSize, knobButtonSize);
  knobValueLabel.setBounds((leftColumnCenterX - 40) + stretchGroupOffsetX,
                           knobGroupY + knobButtonSize + 5, 80,
                           knobValueLabelHeight);

  int centerColumnX = controlsArea.getX() + columnWidth;
  int centerColumnCenterX = centerColumnX + columnWidth / 2;

  int loopSize = 40;
  int playSize = 40;
  int magnetSize = 40;

  int loopOffsetX = -64;
  int playOffsetX = 1;
  int magnetOffsetX = 63;
  int centerGroupOffsetY = verticalOffset;
  int buttonsCenterY = controlsArea.getCentreY() + centerGroupOffsetY;

  loopButton.setBounds((centerColumnCenterX - loopSize / 2) + loopOffsetX,
                       buttonsCenterY - (loopSize / 2), loopSize, loopSize);

  playButton.setBounds((centerColumnCenterX - playSize / 2) + playOffsetX,
                       buttonsCenterY - (playSize / 2), playSize, playSize);

  magnetButton.setBounds((centerColumnCenterX - magnetSize / 2) + magnetOffsetX,
                         buttonsCenterY - (magnetSize / 2) - 1, magnetSize,
                         magnetSize);

  int volumeKnobSize = 38;
  int rightEdge = controlsArea.getRight() - 57;
  int volumeY = buttonsCenterY - (volumeKnobSize / 2);
  int labelY = volumeY + volumeKnobSize - 2;

  volumeKnob.setBounds(rightEdge - volumeKnobSize, volumeY, volumeKnobSize,
                       volumeKnobSize);
  volumeValueLabel.setBounds(rightEdge - volumeKnobSize - 10, labelY + 8,
                             volumeKnobSize + 20, 14);
}
// ==============================================================================
// LOAD AUDIO FILE (ATUALIZADA)
// ==============================================================================
void AudioPlayerComponent::loadAudioFile(const juce::File &file,
                                         const juce::String &originalName) {
  if (transportSource.isPlaying())
    transportSource.stop();

  audioSourcePlayer.setSource(nullptr);
  transportSource.setSource(nullptr);
  auto *reader = formatManager.createReaderFor(file);

  if (reader != nullptr) {
    currentFile = file;

    // CORREÇÃO: Usa o nome original se fornecido
    if (originalName.isNotEmpty()) {
      currentOriginalName = originalName;
    } else {
      currentOriginalName = file.getFileNameWithoutExtension();
    }

    fileDragHandle.setFileTypeLabel(file.getFileExtension());
    readerSource.reset(new juce::AudioFormatReaderSource(reader, true));
    transportSource.setSource(readerSource.get(), 0, nullptr,
                              reader->sampleRate);
    thumbnail.setSource(new juce::FileInputSource(file));
    isLoaded = true;
    zoomLevel = 1.0;
    viewStartTime = 0.0;
    hasSelection = false;
    selectionStartTime = -1.0;
    selectionEndTime = -1.0;
    speedSlider.setValue(1.0, juce::dontSendNotification);
    baseBpm = 0.0;
    currentBpm = 120.0;
    bpmControl.setValue(120.0);
    audioSourcePlayer.setSource(resampleSource.get());

    transportSource.setGain(volumeSlider.getValue());

    if (isShowing()) {
      grabKeyboardFocus();
    }

    juce::Timer::callAfterDelay(100, [this]() {
      if (isLoaded && !transportSource.isPlaying()) {
        transportSource.start();
        playButton.setDrawable(pauseIcon.get());
      }
    });

    resized();
    repaint();
  } else {
    isLoaded = false;
    fileDragHandle.setVisible(false);
    audioSourcePlayer.setSource(resampleSource.get());
  }
}

void AudioPlayerComponent::restoreAudioFileState(const juce::File &file) {
  if (transportSource.isPlaying())
    transportSource.stop();

  audioSourcePlayer.setSource(nullptr);
  transportSource.setSource(nullptr);
  auto *reader = formatManager.createReaderFor(file);

  if (reader != nullptr) {
    currentFile = file;
    fileDragHandle.setFileTypeLabel(file.getFileExtension());
    readerSource.reset(new juce::AudioFormatReaderSource(reader, true));
    transportSource.setSource(readerSource.get(), 0, nullptr,
                              reader->sampleRate);
    thumbnail.setSource(new juce::FileInputSource(file));
    isLoaded = true;
    zoomLevel = 1.0;
    viewStartTime = 0.0;
    audioSourcePlayer.setSource(resampleSource.get());

    transportSource.setGain(volumeSlider.getValue());

    resized();
    repaint();

    if (onFileChangedByUndo)
      onFileChangedByUndo(file);
  } else {
    audioSourcePlayer.setSource(resampleSource.get());
  }
}

void AudioPlayerComponent::setDragAndDropCallback(
    std::function<void(const juce::File &, double, double)> callback) {
  dragAndDropCallback = std::move(callback);
}
bool AudioPlayerComponent::isInterestedInFileDrag(
    const juce::StringArray &files) {
  return !files.isEmpty();
}
void AudioPlayerComponent::fileDragEnter(const juce::StringArray &, int, int) {
  isFileDragOver = true;
  repaint();
}
void AudioPlayerComponent::fileDragExit(const juce::StringArray &) {
  isFileDragOver = false;
  repaint();
}
void AudioPlayerComponent::filesDropped(const juce::StringArray &files, int,
                                        int) {
  isFileDragOver = false;
  repaint();
  if (files.size() > 0) {
    if (isLoaded) {
      saveState();
    } else {
      undoStack.clear();
      redoStack.clear();
      updateUndoRedoButtons();
    }
    loadAudioFile(juce::File(files[0]));
  }
}

void AudioPlayerComponent::mouseDown(const juce::MouseEvent &event) {
  resetMouseState();
  if (isLoaded && event.mods.isLeftButtonDown()) {
    if (event.getNumberOfClicks() == 2) {
      if (hasSelection) {
        saveState();
        hasSelection = false;
        selectionStartTime = -1.0;
        selectionEndTime = -1.0;
        repaint();
      }
      return;
    }
    auto bounds = getLocalBounds();
    int waveformHeight = static_cast<int>(bounds.getHeight() * 0.60f);
    auto waveformBounds = bounds.removeFromTop(waveformHeight);
    auto waveformArea = waveformBounds.reduced(25, 15);

    if (waveformArea.contains(event.getPosition())) {
      auto clickedTime =
          xToTime((float)event.getPosition().getX(), waveformArea);
      clickedTime = juce::jlimit(0.0, thumbnail.getTotalLength(), clickedTime);
      if (isMouseOverStartEdge || isMouseOverEndEdge) {
        saveState();
        if (isMouseOverStartEdge)
          isResizingStart = true;
        if (isMouseOverEndEdge)
          isResizingEnd = true;
        return;
      }
      if (hasSelection) {
        double start = std::min(selectionStartTime, selectionEndTime);
        double end = std::max(selectionStartTime, selectionEndTime);
        float xStart = timeToX(start, waveformArea);
        float xEnd = timeToX(end, waveformArea);
        float mX = (float)event.getPosition().getX();
        if (mX > xStart && mX < xEnd) {
          isMouseOverSelection = true;
          return;
        }
      }
      isMouseOverSelection = false;
      dragStartTime = clickedTime;
    }
  }
}

void AudioPlayerComponent::mouseDrag(const juce::MouseEvent &event) {
  if (!isLoaded)
    return;
  auto bounds = getLocalBounds();
  int waveformHeight = static_cast<int>(bounds.getHeight() * 0.60f);
  auto waveformBounds = bounds.removeFromTop(waveformHeight);
  auto waveformArea = waveformBounds.reduced(25, 15);

  auto currentTime = xToTime((float)event.getPosition().getX(), waveformArea);
  currentTime = juce::jlimit(0.0, thumbnail.getTotalLength(), currentTime);

  if (isResizingStart || isResizingEnd) {
    if (isResizingStart)
      selectionStartTime = currentTime;
    else if (isResizingEnd)
      selectionEndTime = currentTime;
    repaint();
    return;
  }
  if (isMouseOverSelection) {
    if (!isDraggingSelection && event.getDistanceFromDragStart() > 10) {
      isDraggingSelection = true;
      juce::File tempFile = renderSelectedRegionToFile();
      if (tempFile.existsAsFile()) {
        juce::StringArray files;
        files.add(tempFile.getFullPathName());
        juce::DragAndDropContainer::performExternalDragDropOfFiles(files, false,
                                                                   nullptr);
        // juce::DragAndDropContainer::performExternalDragDropOfFiles(files,
        // false, this);
        juce::MessageManager::callAsync([this]() {
          resetMouseState();
          repaint();
        });
      }
    }
    return;
  }
  if (!isMouseOverSelection && !isResizingStart && !isResizingEnd) {
    if (!isDragging && event.getDistanceFromDragStart() > 10) {
      saveState();
      isDragging = true;
      hasSelection = true;
      selectionStartTime = dragStartTime;
      transportSource.setPosition(dragStartTime);
    }
    if (isDragging) {
      selectionEndTime = currentTime;
      repaint();
    }
  }
}

void AudioPlayerComponent::mouseUp(const juce::MouseEvent &event) {
  if (isDragging || isResizingStart || isResizingEnd) {
    if (selectionStartTime > selectionEndTime)
      std::swap(selectionStartTime, selectionEndTime);

    // Fix: Allow very small selections (down to 1 sample or effectively 0 time
    // if desired, effectively just needs to be non-zero).
    if (std::abs(selectionEndTime - selectionStartTime) < 0.000001)
      hasSelection = false;
    else
      hasSelection = true;
    updateLoopState();
    repaint();
  } else if (!isDraggingSelection) {
    auto bounds = getLocalBounds();
    int waveformHeight = static_cast<int>(bounds.getHeight() * 0.60f);
    auto waveformBounds = bounds.removeFromTop(waveformHeight);
    auto waveformArea = waveformBounds.reduced(25, 15);
    if (waveformArea.contains(event.getPosition())) {
      auto clickTime = xToTime((float)event.getPosition().getX(), waveformArea);
      clickTime = juce::jlimit(0.0, thumbnail.getTotalLength(), clickTime);
      transportSource.setPosition(clickTime);
    }
  }
  resetMouseState();
  mouseMove(event);
}

void AudioPlayerComponent::mouseMove(const juce::MouseEvent &event) {
  if (!isLoaded)
    return;
  auto bounds = getLocalBounds();
  int waveformHeight = static_cast<int>(bounds.getHeight() * 0.60f);
  auto waveformBounds = bounds.removeFromTop(waveformHeight);
  auto waveformArea = waveformBounds.reduced(25, 15);

  auto mPos = event.getPosition();
  if (waveformArea.contains(mPos)) {
    if (hasSelection) {
      double start = std::min(selectionStartTime, selectionEndTime);
      double end = std::max(selectionStartTime, selectionEndTime);
      float xStart = timeToX(start, waveformArea);
      float xEnd = timeToX(end, waveformArea);
      float tolerance = 5.0f;

      isMouseOverStartEdge = std::abs(mPos.getX() - xStart) < tolerance;
      isMouseOverEndEdge = std::abs(mPos.getX() - xEnd) < tolerance;

      if (isMouseOverStartEdge || isMouseOverEndEdge)
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
      else if (mPos.getX() > xStart && mPos.getX() < xEnd)
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
      else
        setMouseCursor(juce::MouseCursor::NormalCursor);
    } else {
      setMouseCursor(juce::MouseCursor::NormalCursor);
      isMouseOverStartEdge = false;
      isMouseOverEndEdge = false;
    }
  } else {
    setMouseCursor(juce::MouseCursor::NormalCursor);
  }
  repaint();
}

void AudioPlayerComponent::mouseWheelMove(
    const juce::MouseEvent &event, const juce::MouseWheelDetails &wheel) {
  if (!isLoaded)
    return;
  auto bounds = getLocalBounds();
  int waveformHeight = static_cast<int>(bounds.getHeight() * 0.60f);
  auto waveformBounds = bounds.removeFromTop(waveformHeight);
  auto waveformArea = waveformBounds.reduced(25, 15);
  if (waveformArea.contains(event.getPosition())) {
    double zoomFactor = 1.0 + (wheel.deltaY * 0.5);

    // Calculate Dynamic Max Zoom:
    // We want to be able to see individual samples.
    // Max Zoom = Total Duration / (Samples needed for filling width at 1
    // sample/pixel) Actually, simply limiting to a very small visible duration
    // is better. Let's say MINIMUM visible duration is 10ms (0.01s) or even
    // 1ms. If we want to see samples, we might need 0.001s visible.

    double minVisibleDuration = 0.001; // 1ms
    double maxZoom = thumbnail.getTotalLength() / minVisibleDuration;
    // Cap at reasonable expected limit just in case (e.g. 10000x)
    maxZoom = juce::jmax(20.0, maxZoom);

    double newZoom = juce::jlimit(1.0, maxZoom, zoomLevel * zoomFactor);

    if (newZoom != zoomLevel) {
      auto totalLength = thumbnail.getTotalLength();
      auto visibleDuration = totalLength / zoomLevel;
      auto mouseProportionInView =
          (event.getPosition().getX() - waveformArea.getX()) /
          static_cast<double>(waveformArea.getWidth());
      auto timeAtMouse =
          viewStartTime + (mouseProportionInView * visibleDuration);
      zoomLevel = newZoom;
      auto newVisibleDuration = totalLength / zoomLevel;
      if (isMagnetActive && transportSource.isPlaying()) {
        auto currentPos = transportSource.getCurrentPosition();
        viewStartTime = currentPos - (newVisibleDuration / 2.0);
      } else {
        viewStartTime =
            timeAtMouse - (mouseProportionInView * newVisibleDuration);
      }
      viewStartTime =
          juce::jlimit(0.0, juce::jmax(0.0, totalLength - newVisibleDuration),
                       viewStartTime);
      repaint();
    }
  }
}

void AudioPlayerComponent::clear() {
  audioSourcePlayer.setSource(nullptr);
  audioDeviceManager.removeAudioCallback(&audioSourcePlayer);
  transportSource.stop();
  transportSource.setSource(nullptr);
  readerSource.reset();
  thumbnail.clear();
  isLoaded = false;
  zoomLevel = 1.0;
  viewStartTime = 0.0;
  hasSelection = false;
  selectionStartTime = -1.0;
  selectionEndTime = -1.0;
  baseBpm = 0.0;
  fileDragHandle.setVisible(false);
  undoButton.setVisible(false);
  redoButton.setVisible(false);
  timeSigControl.setVisible(false);
  bpmControl.setVisible(false);
  tapButton.setVisible(false);
  playButton.setDrawable(playIcon.get());
  timeLabel.setText("0:00 / 0:00", juce::dontSendNotification);
  audioDeviceManager.addAudioCallback(&audioSourcePlayer);
  repaint();
}

void AudioPlayerComponent::changeListenerCallback(
    juce::ChangeBroadcaster *source) {
  if (source == &transportSource) {
    if (!transportSource.isPlaying()) {
      if (transportSource.getCurrentPosition() >=
              transportSource.getLengthInSeconds() &&
          isLoaded) {
        if (isLooping) {
          if (hasSelection && selectionStartTime >= 0.0 &&
              selectionEndTime > selectionStartTime)
            transportSource.setPosition(selectionStartTime);
          else
            transportSource.setPosition(0.0);

          transportSource.start();
          playButton.setDrawable(pauseIcon.get());
        } else {
          transportSource.setPosition(0.0);
          playButton.setDrawable(playIcon.get());
        }
      }
    }
  } else if (source == &thumbnail) {
    repaint();
  }
}

void AudioPlayerComponent::timerCallback() {
  // Update button animations (30fps)
  loopButton.update();
  magnetButton.update();

  if (volumeSlider.isVisible()) {
    auto mousePos = getMouseXYRelative();
    juce::Rectangle<int> safeZone =
        muteButton.getBounds().getUnion(volumeSlider.getBounds());
    safeZone.expand(15, 15);
    if (!safeZone.contains(mousePos) && !volumeSlider.isMouseOverOrDragging())
      volumeSlider.setVisible(false);
  } else {
    if (muteButton.isMouseOver()) {
      volumeSlider.setVisible(true);
      volumeSlider.toFront(false);
    }
  }

  auto totalLength = transportSource.getLengthInSeconds();
  auto currentPosition = transportSource.getCurrentPosition();

  if (isLoaded) {
    // OLD MANUAL LOOP LOGIC REMOVED - NOW HANDLED BY SOUNDTOUCH SOURCE

    // Ensure we sync if length changes or something weird happens,
    // but typically updateLoopState is event driven.

    if (currentPosition >= totalLength &&
        !isLooping) // Just auto-stop/rewind at end of file if NOT looping
      transportSource.setPosition(0.0);
    if (isMagnetActive && transportSource.isPlaying() && zoomLevel > 1.0 &&
        !isDragging) {
      auto visibleDuration = thumbnail.getTotalLength() / zoomLevel;
      auto targetViewStartTime = currentPosition - (visibleDuration / 2.0);
      viewStartTime = juce::jmax(0.0, targetViewStartTime);
      viewStartTime =
          juce::jmin(viewStartTime, juce::jmax(0.0, thumbnail.getTotalLength() -
                                                        visibleDuration));
    }
    auto totalTime = juce::String::formatted(
        "%d:%02d.%03d", static_cast<int>(totalLength) / 60,
        static_cast<int>(totalLength) % 60,
        static_cast<int>(totalLength * 1000) % 1000);
    auto currentTime = juce::String::formatted(
        "%d:%02d.%03d", static_cast<int>(currentPosition) / 60,
        static_cast<int>(currentPosition) % 60,
        static_cast<int>(currentPosition * 1000) % 1000);
    timeLabel.setText(currentTime + " / " + totalTime,
                      juce::dontSendNotification);
    repaint();
  }
}

void AudioPlayerComponent::playButtonClicked() {
  if (!isLoaded)
    return;
  if (transportSource.isPlaying()) {
    transportSource.stop();
    playButton.setDrawable(playIcon.get());
    playButton.repaint();
  } else {
    if (transportSource.getCurrentPosition() >=
        transportSource.getLengthInSeconds())
      transportSource.setPosition(0.0);

    if (hasSelection && selectionStartTime >= 0.0)
      transportSource.setPosition(selectionStartTime);

    transportSource.start();
    playButton.setDrawable(pauseIcon.get());
    playButton.repaint();
  }
}

void AudioPlayerComponent::setSpeed(double ratio) {
  if (!resampleSource)
    return;
  int mode = speedModeComboBox.getSelectedId();
  resampleSource->setTempo(1.0);
  resampleSource->setRate(1.0);
  resampleSource->setPitch(1.0);

  if (mode == 1)
    resampleSource->setTempo(ratio);
  else if (mode == 2)
    resampleSource->setPitch(ratio);
  else if (mode == 3)
    resampleSource->setRate(ratio);
}

void AudioPlayerComponent::speedSliderChanged() {
  auto ratio = speedSlider.getValue();
  setSpeed(ratio);
}
void AudioPlayerComponent::speedModeChanged() { speedSliderChanged(); }
void AudioPlayerComponent::sliderValueChanged(juce::Slider *slider) {
  if (slider == &speedSlider) {
    auto value = speedSlider.getValue();
    setSpeed(value);
    knobButton.setRotationFromValue(value);
    knobValueLabel.setText(juce::String(value, 2) + "x",
                           juce::dontSendNotification);
  }
}

void AudioPlayerComponent::resetMouseState() {
  isDraggingSelection = false;
  isMouseOverSelection = false;
  isDragging = false;
  isResizingStart = false;
  isResizingEnd = false;
}

void AudioPlayerComponent::showKnobMenu() {
  juce::PopupMenu menu;
  menu.addItem(1, "Copiar Valor");
  menu.addItem(2, "Colar Valor");
  menu.addSeparator();
  menu.addItem(3, "Digitar Valor...");
  menu.showMenuAsync(
      juce::PopupMenu::Options().withTargetComponent(&knobButton),
      [this](int result) {
        if (result == 1)
          juce::SystemClipboard::copyTextToClipboard(
              juce::String(speedSlider.getValue()));
        else if (result == 2) {
          saveState();
          juce::String text = juce::SystemClipboard::getTextFromClipboard();
          double val = text.replace(",", ".").getDoubleValue();
          if (val >= 0.1)
            speedSlider.setValue(juce::jlimit(0.5, 2.0, val),
                                 juce::sendNotification);
        } else if (result == 3) {
          auto *content =
              new PitchInputPanel(speedSlider.getValue(), [this](double val) {
                if (val >= 0.1 && val <= 4.0) {
                  saveState();
                  speedSlider.setValue(juce::jlimit(0.5, 2.0, val),
                                       juce::sendNotification);
                }
              });
          content->setSize(160, 60);
          juce::CallOutBox::launchAsynchronously(
              std::unique_ptr<juce::Component>(content),
              knobButton.getScreenBounds(), nullptr);
        }
      });
}

void AudioPlayerComponent::drawRawWaveform(juce::Graphics &g,
                                           juce::Rectangle<int> area) {
  if (!currentFile.existsAsFile())
    return;

  // Optimisation: Cache reader if possible, but for now create fresh (safe
  // for GUI)
  std::unique_ptr<juce::AudioFormatReader> reader(
      formatManager.createReaderFor(currentFile));

  if (!reader)
    return;

  auto totalLength = thumbnail.getTotalLength();
  auto visibleDuration = totalLength / zoomLevel;

  double sampleRate = reader->sampleRate;
  // Calculate start sample
  juce::int64 startSample = (juce::int64)(viewStartTime * sampleRate);
  // Calculate num samples to read
  juce::int64 numSamples = (juce::int64)(visibleDuration * sampleRate) + 2;

  startSample = juce::jmax((juce::int64)0, startSample);
  // Clamp end
  if (startSample + numSamples > reader->lengthInSamples)
    numSamples = reader->lengthInSamples - startSample;

  if (numSamples <= 1)
    return;

  // Safety cap for memory/perf (though visibleDuration < 0.1s ensures small
  // count)
  if (numSamples > 100000)
    numSamples = 100000;

  juce::AudioBuffer<float> buffer(1, (int)numSamples);
  reader->read(&buffer, 0, (int)numSamples, startSample, true, true);

  auto *samples = buffer.getReadPointer(0);
  float w = (float)area.getWidth();
  float h = (float)area.getHeight();
  float midY = (float)area.getY() + h * 0.5f;
  float yScale = h * 0.5f;

  juce::Path p;
  // Map first point
  // t=0 corresponds to startSample
  // t=visibleDuration corresponds to startSample + (visibleDuration*SR)

  // We want to map sample index 'i' to X coordinate.
  // i=0 -> area.getX()
  // i=numSamples -> area.getRight() (approx)

  // Precise mapping:
  // time = startSample/SR + i/SR
  // x = timeToX(time)
  // simplified: x = area.getX() + (i / (visibleDuration * SR)) * w

  double samplesInView = visibleDuration * sampleRate;
  double pixelPerSample = w / samplesInView;

  float startX = (float)area.getX();

  float firstVal = samples[0];
  if (firstVal > 1.0f)
    firstVal = 1.0f;
  if (firstVal < -1.0f)
    firstVal = -1.0f;

  p.startNewSubPath(startX, midY - firstVal * yScale);

  for (int i = 1; i < numSamples; ++i) {
    float val = samples[i];
    if (val > 1.0f)
      val = 1.0f;
    if (val < -1.0f)
      val = -1.0f;

    // Calculate X relative to the view start
    // Note: 'i' is offset from startSample.
    float x = startX + (float)((double)i * pixelPerSample);
    float y = midY - val * yScale;

    p.lineTo(x, y);
  }

  g.setColour(waveformColour);
  g.strokePath(p, juce::PathStrokeType(1.5f)); // Thinner, crisp line

  // Draw points if we have enough pixels per sample to see them clearly
  if (pixelPerSample > 5.0) {
    for (int i = 0; i < numSamples; ++i) {
      float val = samples[i];
      if (val > 1.0f)
        val = 1.0f;
      if (val < -1.0f)
        val = -1.0f;
      float x = startX + (float)((double)i * pixelPerSample);
      float y = midY - val * yScale;
      g.fillEllipse(x - 2.0f, y - 2.0f, 4.0f, 4.0f);
    }
  }
}

void AudioPlayerComponent::updateLoopState() {
  if (!resampleSource)
    return;

  if (isLooping) {
    if (hasSelection && selectionEndTime > selectionStartTime) {
      double start = selectionStartTime;
      double end = selectionEndTime;

      // Safety: ensure reasonable duration (e.g. > 1 sample at 192k)
      // The SoundTouch implementation handles small loops but let's be safe
      if (end - start < 0.000001)
        end = start + 0.000001;

      resampleSource->setLoopPoints(start, end);
      resampleSource->setLooping(true);
    } else {
      // Loop entire file
      auto len = transportSource.getLengthInSeconds();
      if (len > 0) {
        resampleSource->setLoopPoints(0.0, len);
        resampleSource->setLooping(true);
      } else {
        resampleSource->setLooping(false);
      }
    }
  } else {
    resampleSource->setLooping(false);
  }
}
