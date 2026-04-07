/* --- START OF FILE AudioPlayerComponent.h --- */

#pragma once

#include "FlatButtonLookAndFeel.h"
#include "SoundTouchAudioSource.h"
#include <JuceHeader.h>
#include <cmath> // Necessário para log2
#include <vector>

// ==============================================================================
// 1. COMPONENTE: BOTÃO DE ARRASTAR ARQUIVO
// ==============================================================================
class FileDragHandle : public juce::Component {
public:
  FileDragHandle() {
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setOpaque(false);
  }

  std::function<juce::File()> onDragRequest;

  void setFileTypeLabel(const juce::String &ext) {
    fileTypeLabel = ext.replace(".", "").toUpperCase();
    if (fileTypeLabel.isEmpty())
      fileTypeLabel = "FILE";
    repaint();
  }

  void setIcon(const juce::Drawable *icon) {
    if (icon != nullptr) {
      drawableIcon = icon->createCopy();
    }
    repaint();
  }

  void paint(juce::Graphics &g) override {
    auto bounds = getLocalBounds().toFloat();

    // Fundo (Transparente - nenhuma cor aplicada a menos que clique ou hover se
    // desejado) Aqui removemos completamente juce::Colour bgColour =
    // juce::Colours::transparentBlack; g.setColour(bgColour);
    // g.fillRoundedRectangle(bounds, 4.0f);

    // Borda (Transparente ou sutil)
    // g.setColour(juce::Colours::white.withAlpha(0.15f));
    // g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

    // Cor de destaque
    juce::Colour fgColour = juce::Colours::white;
    if (isMouseOver() || isMouseButtonDown())
      fgColour = juce::Colours::white.brighter(
          0.3f); // Slightly brighter white on hover

    g.setColour(fgColour);

    // --- CENTERING LOGIC ---
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    int textWidth = g.getCurrentFont().getStringWidth(fileTypeLabel);
    float iconSize = 12.0f; // Reduced from 14.0f to prevent clipping
    float padding = 8.0f;

    // Total width of content
    float totalWidth = textWidth + padding + iconSize;

    // Calculate starting X to center everything
    float startX = (bounds.getWidth() - totalWidth) / 2.0f;

    // Draw Text
    auto textRect =
        juce::Rectangle<float>(startX, 0, (float)textWidth, bounds.getHeight());
    g.drawText(fileTypeLabel, textRect, juce::Justification::centred, false);

    // Draw Icon
    auto iconRect = juce::Rectangle<float>(
        startX + textWidth + padding, bounds.getCentreY() - iconSize / 2.0f,
        iconSize, iconSize);

    if (drawableIcon != nullptr) {
      std::unique_ptr<juce::Drawable> tempIcon = drawableIcon->createCopy();
      tempIcon->replaceColour(juce::Colours::black, fgColour);
      tempIcon->replaceColour(juce::Colour(0xff000000), fgColour);
      tempIcon->drawWithin(g, iconRect, juce::RectanglePlacement::centred,
                           1.0f);
    }
  }

  void mouseDown(const juce::MouseEvent &) override { repaint(); }
  void mouseUp(const juce::MouseEvent &) override { repaint(); }
  void mouseEnter(const juce::MouseEvent &) override { repaint(); }
  void mouseExit(const juce::MouseEvent &) override { repaint(); }

  void mouseDrag(const juce::MouseEvent &e) override {
    if (onDragRequest && e.getDistanceFromDragStart() > 5) {
      juce::File fileToDrag = onDragRequest();

      if (fileToDrag.existsAsFile()) {
        juce::StringArray files;
        files.add(fileToDrag.getFullPathName());
        juce::DragAndDropContainer::performExternalDragDropOfFiles(files, false,
                                                                   nullptr);

        juce::MessageManager::callAsync([this]() {
          this->setVisible(true);
          this->toFront(false);
          this->repaint();
          if (auto *p = getParentComponent())
            p->repaint();
        });
      }
    }
  }

private:
  juce::String fileTypeLabel;
  std::unique_ptr<juce::Drawable> drawableIcon;
};

// ==============================================================================
// 2. CONTROLE DE BPM
// ==============================================================================
class BPMControl : public juce::Component, public juce::TextEditor::Listener {
public:
  BPMControl() {
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    editor.addListener(this);
    editor.setJustification(juce::Justification::centred);
    editor.setVisible(false);
    editor.setColour(juce::TextEditor::backgroundColourId,
                     juce::Colours::black);
    editor.setColour(juce::TextEditor::textColourId, juce::Colours::white);
    editor.setColour(juce::TextEditor::outlineColourId, juce::Colours::white);
    editor.setInputRestrictions(5, "0123456789.");
    addChildComponent(editor);
  }

  void setValue(double bpm) {
    currentBpm = juce::jlimit(40.0, 300.0, bpm);
    repaint();
  }

  double getValue() const { return currentBpm; }

  void paint(juce::Graphics &g) override {
    if (editor.isVisible())
      return;

    auto bounds = getLocalBounds().toFloat();

    // Fundo Transparente
    // Removido preenchimento
    // if (isMouseButtonDown()) {
    //  g.setColour(juce::Colours::black.withAlpha(0.0f));
    //  g.fillRoundedRectangle(bounds, 4.0f);
    // }
    // else if (isMouseOver()) { ... } // Se quiser hover

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(15.0f, juce::Font::bold));
    g.drawText(juce::String(std::round(currentBpm)), getLocalBounds(),
               juce::Justification::centred, false);
  }

  void mouseDown(const juce::MouseEvent &e) override {
    lastMouseY = e.getPosition().y;
  }
  void mouseDrag(const juce::MouseEvent &e) override {
    if (editor.isVisible())
      return;
    int distance = lastMouseY - e.getPosition().y;
    if (std::abs(distance) > 5) {
      double delta = (distance > 0) ? 1.0 : -1.0;
      setValue(currentBpm + delta);
      lastMouseY = e.getPosition().y;
      if (onBpmChanged)
        onBpmChanged(currentBpm);
    }
  }
  void mouseDoubleClick(const juce::MouseEvent &) override {
    editor.setBounds(getLocalBounds());
    editor.setText(juce::String(std::round(currentBpm)), false);
    editor.setVisible(true);
    editor.grabKeyboardFocus();
    editor.selectAll();
  }

  void textEditorReturnKeyPressed(juce::TextEditor &) override {
    confirmEdit();
  }
  void textEditorEscapeKeyPressed(juce::TextEditor &) override {
    editor.setVisible(false);
  }
  void textEditorFocusLost(juce::TextEditor &) override { confirmEdit(); }

  std::function<void(double)> onBpmChanged;

private:
  double currentBpm = 120.0;
  int lastMouseY = 0;
  juce::TextEditor editor;

  void confirmEdit() {
    double val = editor.getText().getDoubleValue();
    if (val >= 40.0 && val <= 300.0) {
      setValue(val);
      if (onBpmChanged)
        onBpmChanged(currentBpm);
    }
    editor.setVisible(false);
  }
};

// ==============================================================================
// 3. CONTROLE DE TIME SIGNATURE
// ==============================================================================
class TimeSignatureControl : public juce::Component,
                             public juce::TextEditor::Listener {
public:
  struct TimeSig {
    int numerator;
    int denominator;
  };
  TimeSignatureControl() {
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    editor.addListener(this);
    editor.setJustification(juce::Justification::centred);
    editor.setVisible(false);
    editor.setColour(juce::TextEditor::backgroundColourId,
                     juce::Colours::black);
    editor.setColour(juce::TextEditor::textColourId, juce::Colours::white);
    editor.setColour(juce::TextEditor::outlineColourId, juce::Colours::white);
    addChildComponent(editor);
  }

  void paint(juce::Graphics &g) override {
    if (editor.isVisible())
      return;
    auto bounds = getLocalBounds().toFloat();

    // Fundo Transparente
    // Removido preenchimento
    // if (isMouseButtonDown()) {
    //   g.setColour(juce::Colours::black.withAlpha(0.5f));
    //   g.fillRoundedRectangle(bounds, 4.0f);
    // }

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(15.0f, juce::Font::bold));
    juce::String text = juce::String(currentSig.numerator) + "/" +
                        juce::String(currentSig.denominator);
    g.drawText(text, getLocalBounds(), juce::Justification::centred, false);
  }

  void mouseDown(const juce::MouseEvent &e) override {
    lastMouseY = e.getPosition().y;
  }
  void mouseDrag(const juce::MouseEvent &e) override {
    if (editor.isVisible())
      return;
    int distance = lastMouseY - e.getPosition().y;
    if (std::abs(distance) > 20) {
      if (distance > 0)
        changeIndex(1);
      else
        changeIndex(-1);
      lastMouseY = e.getPosition().y;
    }
  }
  void mouseDoubleClick(const juce::MouseEvent &) override {
    editor.setBounds(getLocalBounds());
    editor.setText(juce::String(currentSig.numerator) + "/" +
                       juce::String(currentSig.denominator),
                   false);
    editor.setVisible(true);
    editor.grabKeyboardFocus();
    editor.selectAll();
  }

  void textEditorReturnKeyPressed(juce::TextEditor &) override {
    confirmEdit();
  }
  void textEditorEscapeKeyPressed(juce::TextEditor &) override {
    editor.setVisible(false);
  }
  void textEditorFocusLost(juce::TextEditor &) override { confirmEdit(); }

  TimeSig getCurrentSignature() const { return currentSig; }
  std::function<void()> onSignatureChanged;

private:
  std::vector<TimeSig> signatures = {{4, 4},  {3, 4}, {2, 4}, {6, 8},
                                     {12, 8}, {5, 4}, {7, 8}};
  int currentIndex = 0;
  TimeSig currentSig = {4, 4};
  int lastMouseY = 0;
  juce::TextEditor editor;

  void changeIndex(int delta) {
    currentIndex += delta;
    if (currentIndex < 0)
      currentIndex = (int)signatures.size() - 1;
    if (currentIndex >= (int)signatures.size())
      currentIndex = 0;
    currentSig = signatures[currentIndex];
    repaint();
    if (onSignatureChanged)
      onSignatureChanged();
  }

  void confirmEdit() {
    juce::String txt = editor.getText();
    int slashPos = txt.indexOf("/");
    if (slashPos > 0) {
      int num = txt.substring(0, slashPos).getIntValue();
      int den = txt.substring(slashPos + 1).getIntValue();
      if (num > 0 && den > 0) {
        currentSig = {num, den};
        repaint();
        if (onSignatureChanged)
          onSignatureChanged();
      }
    }
    editor.setVisible(false);
  }
};

// ==============================================================================
// HELPERS UI
// ==============================================================================
class ClickableLabel : public juce::Label {
public:
  ClickableLabel(const juce::String &componentName = juce::String(),
                 const juce::String &labelText = juce::String())
      : juce::Label(componentName, labelText) {}
  std::function<void()> onClick;

protected:
  void mouseDown(const juce::MouseEvent &event) override {
    if (onClick)
      onClick();
  }
};

/* --- EM AudioPlayerComponent.h --- */

class AnimatedIconButton : public juce::Component {
public:
  AnimatedIconButton() { setInterceptsMouseClicks(true, true); }
  void setDrawBorder(bool draw) {
    shouldDrawBorder = draw;
    repaint();
  }

  void paint(juce::Graphics &g) override {
    auto bounds = getLocalBounds().toFloat();

    if (shouldDrawBorder) {
      g.setColour(juce::Colours::white.withAlpha(0.15f));
      g.drawRoundedRectangle(bounds, 4.0f, 1.0f);
    }

    if (iconDrawable != nullptr) {
      // --- PROPRIEDADES VISUAIS ---
      bool isArrow = getProperties().getWithDefault("isArrow", false);
      juce::String shape = getProperties().getWithDefault("shape", "circle");
      float hoverAlpha = getProperties().getWithDefault("hoverAlpha", 0.6f);
      float clickAlpha = getProperties().getWithDefault("clickAlpha", 0.2f);

      // Escala do ícone
      float defaultScale = 0.9f;
      if (shape.contains("Pill"))
        defaultScale = 0.7f; // Ícone menor na pílula
      float scale = getProperties().getWithDefault("iconScale", defaultScale);

      // --- 1. CONFIGURAÇÃO DA SOMBRA (BACKGROUND) ---
      // Aqui você define o tamanho real da "pílula" de fundo
      float shadowW =
          getProperties().getWithDefault("shadowWidth", bounds.getWidth());
      float shadowH =
          getProperties().getWithDefault("shadowHeight", bounds.getHeight());

      // Centraliza a sombra no componente
      auto bgBounds = bounds.withSizeKeepingCentre(shadowW, shadowH);

      juce::Path outlinePath;
      float r = bgBounds.getHeight() /
                2.0f; // Raio para ficar totalmente redondo (pílula)

      // LÓGICA DE FORMATO (SHAPE)
      if (shape == "leftPill") {
        // Arredonda Esquerda-Topo e Esquerda-Baixo. Direita fica reta.
        // (x, y, w, h, cornerRadiusX, cornerRadiusY, topLeft, topRight,
        // bottomLeft, bottomRight)
        outlinePath.addRoundedRectangle(
            bgBounds.getX(), bgBounds.getY(), bgBounds.getWidth(),
            bgBounds.getHeight(), r, r, true,
            false,      // TopLeft (Sim), TopRight (Não)
            true, false // BottomLeft (Sim), BottomRight (Não)
        );
      } else if (shape == "rightPill") {
        // Arredonda Direita-Topo e Direita-Baixo. Esquerda fica reta.
        outlinePath.addRoundedRectangle(
            bgBounds.getX(), bgBounds.getY(), bgBounds.getWidth(),
            bgBounds.getHeight(), r, r, false,
            true,       // TopLeft (Não), TopRight (Sim)
            false, true // BottomLeft (Não), BottomRight (Sim)
        );
      } else {
        // Padrão (Círculo ou Retângulo Arredondado completo)
        if (isArrow || shape == "circle") {
          outlinePath.addEllipse(bgBounds);
        } else {
          outlinePath.addRoundedRectangle(bgBounds, 4.0f);
        }
      }

      // --- 2. DESENHAR O FUNDO (Sombra/Background) ---

      // Hover (Mouse em cima) - Escurece levemente
      if (isMouseOver() && !isMouseButtonDown()) {
        g.setColour(juce::Colours::black.withAlpha(0.3f));
        g.fillPath(outlinePath);
      }

      // Click (Pressionado)
      if (isMouseButtonDown()) {
        g.setColour(juce::Colours::black.withAlpha(clickAlpha));
        g.fillPath(outlinePath);
      }
      // Toggle Ativo (se for botão de ligar/desligar)
      else if (isToggleButton && isToggled) {
        g.setColour(juce::Colours::black.withAlpha(0.3f));
        g.fillPath(outlinePath);
      }
      // Estado Normal (Fundo padrão das setas, se quiser sempre visível)
      else if (shape.contains("Pill")) {
        // Se quiser que a pílula tenha fundo sempre, descomente abaixo:
        g.setColour(juce::Colours::black.withAlpha(0.2f));
        g.fillPath(outlinePath);
      }

      // --- 3. DESENHAR O ÍCONE ---
      float iconFixedSize =
          getProperties().getWithDefault("iconFixedSize", 0.0f);
      juce::Rectangle<float> iconBounds;

      if (iconFixedSize > 0.0f) {
        iconBounds = bounds.withSizeKeepingCentre(iconFixedSize, iconFixedSize);
      } else {
        iconBounds = bounds.reduced(2.0f);
      }

      // Aplica escala extra se definida
      if (scale != 1.0f) {
        iconBounds = iconBounds.withSizeKeepingCentre(
            iconBounds.getWidth() * scale, iconBounds.getHeight() * scale);
      }

      iconDrawable->drawWithin(g, iconBounds, juce::RectanglePlacement::centred,
                               1.0f);
    }
  }

  // (Mantém o restante dos métodos inalterados...)
  void setDrawable(juce::Drawable *drawable) {
    iconDrawable = drawable;
    repaint();
  }
  void setToggleButton(bool shouldBeToggle) { isToggleButton = shouldBeToggle; }
  void setToggleState(bool shouldBeToggled) {
    isToggled = shouldBeToggled;
    repaint();
  }
  bool getToggleState() const { return isToggled; }
  void setRepaintsOnMouseActivity(bool shouldRepaint) {
    repaintsOnMouseActivity = shouldRepaint;
  }

  void update() { /* ... código de animação existente ... */ }

  void mouseEnter(const juce::MouseEvent &) override {
    if (repaintsOnMouseActivity)
      repaint();
  }
  void mouseExit(const juce::MouseEvent &) override {
    if (repaintsOnMouseActivity)
      repaint();
  }
  void mouseDown(const juce::MouseEvent &) override {
    if (repaintsOnMouseActivity)
      repaint();
    if (isEnabled() && onClick)
      onClick();
  }
  void mouseUp(const juce::MouseEvent &) override {
    if (repaintsOnMouseActivity)
      repaint();
  }

  std::function<void()> onClick;

private:
  juce::Drawable *iconDrawable = nullptr;
  bool isToggleButton = false;
  bool isToggled = false;
  bool repaintsOnMouseActivity = false;
  bool shouldDrawBorder = false;
  float animTime = 0.0f;
  float currentGlowAlpha = 0.0f;
  float currentGlowScale = 0.5f;
};

class RotaryKnob : public juce::Component {
public:
  RotaryKnob() { setInterceptsMouseClicks(true, true); }
  void paint(juce::Graphics &g) override {
    if (knobDrawable != nullptr) {
      auto bounds = getLocalBounds().toFloat();
      auto centerX = bounds.getCentreX();
      auto centerY = bounds.getCentreY();

      float scale = 0.85f;

      auto scaledWidth = bounds.getWidth() * scale;
      auto scaledHeight = bounds.getHeight() * scale;
      auto scaledBounds = juce::Rectangle<float>(
          bounds.getX() + (bounds.getWidth() - scaledWidth) / 2,
          bounds.getY() + (bounds.getHeight() - scaledHeight) / 2, scaledWidth,
          scaledHeight);

      g.saveState();
      g.addTransform(juce::AffineTransform::translation(-centerX, -centerY)
                         .rotated(currentRotation)
                         .translated(centerX, centerY));
      auto drawableCopy = knobDrawable->createCopy();
      drawableCopy->replaceColour(juce::Colours::black,
                                  juce::Colours::white.withAlpha(0.85f));
      drawableCopy->replaceColour(juce::Colours::white,
                                  juce::Colours::white.withAlpha(0.85f));
      drawableCopy->drawWithin(g, scaledBounds,
                               juce::RectanglePlacement::centred, 0.85f);
      g.restoreState();
    }
  }

  void setDrawable(juce::Drawable *drawable) {
    knobDrawable = drawable;
    repaint();
  }

  void setRotationByPercentage(float percentage) {
    float p = juce::jlimit(0.0f, 1.0f, percentage);
    currentRotation = -2.356f + (p * 4.712f);
    repaint();
  }

  void setRotationFromValue(double value) {
    if (value <= 0.0) {
      setRotationByPercentage(0.0f);
      return;
    }
    // Logarithmic mapping for Speed (0.5 to 2.0) so 1.0 is Center (0.5)
    // log2(0.5) = -1, log2(2.0) = 1. Range [-1, 1] mapped to [0, 1].
    double logVal = std::log2(value);
    double normalized = (logVal + 1.0) / 2.0;
    setRotationByPercentage((float)normalized);
  }

  void setRepaintsOnMouseActivity(bool shouldRepaint) {
    repaintsOnMouseActivity = shouldRepaint;
  }
  // ... [rest of RotaryKnob] ...

  void mouseEnter(const juce::MouseEvent &event) override {
    if (repaintsOnMouseActivity)
      repaint();
  }
  void mouseExit(const juce::MouseEvent &event) override {
    if (repaintsOnMouseActivity)
      repaint();
  }
  void mouseDown(const juce::MouseEvent &event) override {
    if (repaintsOnMouseActivity)
      repaint();
    if (onMouseDown)
      onMouseDown(event);
  }
  void mouseDrag(const juce::MouseEvent &event) override {
    if (onMouseDrag)
      onMouseDrag(event);
  }
  void mouseUp(const juce::MouseEvent &event) override {
    if (repaintsOnMouseActivity)
      repaint();
    if (onMouseUp)
      onMouseUp(event);
  }
  void mouseDoubleClick(const juce::MouseEvent &event) override {
    if (onMouseDoubleClick)
      onMouseDoubleClick();
  }
  void mouseWheelMove(const juce::MouseEvent &event,
                      const juce::MouseWheelDetails &wheel) override {
    if (onMouseWheel)
      onMouseWheel(event, wheel);
  }

  std::function<void(const juce::MouseEvent &)> onMouseDown;
  std::function<void(const juce::MouseEvent &)> onMouseDrag;
  std::function<void(const juce::MouseEvent &)> onMouseUp;
  std::function<void()> onMouseDoubleClick;
  std::function<void(const juce::MouseEvent &, const juce::MouseWheelDetails &)>
      onMouseWheel;

private:
  juce::Drawable *knobDrawable = nullptr;
  float currentRotation = 0.0f;
  bool repaintsOnMouseActivity = false;
};

// ==============================================================================
// CLASSE PRINCIPAL
// ==============================================================================
// ==============================================================================
// CLASSE PRINCIPAL
// ==============================================================================
class AudioPlayerComponent : public juce::Component,
                             public juce::ChangeListener,
                             public juce::Timer,
                             public juce::Slider::Listener,
                             public juce::FileDragAndDropTarget {
public:
  AudioPlayerComponent(juce::AudioDeviceManager &deviceManager);
  ~AudioPlayerComponent() override;

  void paint(juce::Graphics &g) override;
  void resized() override;
  void moved() override;
  bool keyPressed(const juce::KeyPress &key) override;

  std::function<void(const juce::File &)> onFileChangedByUndo;

  void setDragAndDropCallback(
      std::function<void(const juce::File &, double, double)> callback);

  // --- ALTERADO: Adicionado parâmetro opcional originalName ---
  void loadAudioFile(const juce::File &file,
                     const juce::String &originalName = "");

  void stop();
  void play();
  void setGain(float gain);

  juce::File getLoadedFile() const { return currentFile; }
  bool isRegionActive() const { return hasSelection; }

  float getPitchSemiTones() const {
    int mode = const_cast<juce::ComboBox &>(speedModeComboBox).getSelectedId();
    double ratio = const_cast<juce::Slider &>(speedSlider).getValue();
    if ((mode == 2 || mode == 3) && ratio > 0.0) {
      return (float)(12.0 * std::log2(ratio));
    }
    return 0.0f;
  }

  void restoreAudioFileState(const juce::File &file);
  void clear();

  void mouseDown(const juce::MouseEvent &event) override;
  void mouseDrag(const juce::MouseEvent &event) override;
  void mouseUp(const juce::MouseEvent &event) override;
  void mouseMove(const juce::MouseEvent &event) override;
  void mouseWheelMove(const juce::MouseEvent &event,
                      const juce::MouseWheelDetails &wheel) override;

  bool isInterestedInFileDrag(const juce::StringArray &files) override;
  void filesDropped(const juce::StringArray &files, int x, int y) override;
  void fileDragEnter(const juce::StringArray &files, int x, int y) override;
  void fileDragExit(const juce::StringArray &files) override;

private:
  void changeListenerCallback(juce::ChangeBroadcaster *source) override;
  void timerCallback() override;

  FlatButtonLookAndFeel flatLookAndFeel;

  void rewindButtonClicked();
  void playButtonClicked();
  void speedSliderChanged();
  void speedModeChanged();
  void setSpeed(double ratio);
  void sliderValueChanged(juce::Slider *slider) override;
  void showKnobMenu();
  void volumeChanged();
  void muteClicked();
  void tapButtonClicked();
  void drawGrid(juce::Graphics &g, juce::Rectangle<int> area);
  void drawRawWaveform(juce::Graphics &g, juce::Rectangle<int> area);

  void updateLoopState(); // Call to sync UI loop state with AudioSource

  juce::File renderSelectedRegionToFile();
  juce::File prepareWholeFileForDrag();
  void resetMouseState();

  float timeToX(double time, const juce::Rectangle<int> &area) const;
  double xToTime(float x, const juce::Rectangle<int> &area) const;

  struct PlayerState {
    juce::String filePath;
    double selectionStart = -1.0;
    double selectionEnd = -1.0;
    bool hasSelection = false;
    double speed = 1.0;
    double detectedBpm = 120.0;
    // Adicionado para Undo funcionar com nomes limpos
    juce::String originalNameState;

    bool operator==(const PlayerState &other) const {
      return filePath == other.filePath &&
             std::abs(selectionStart - other.selectionStart) < 0.001 &&
             std::abs(selectionEnd - other.selectionEnd) < 0.001 &&
             hasSelection == other.hasSelection &&
             std::abs(speed - other.speed) < 0.001 &&
             std::abs(detectedBpm - other.detectedBpm) < 0.001;
    }
  };

  std::vector<PlayerState> undoStack;
  std::vector<PlayerState> redoStack;

  void saveState();
  void performUndo();
  void performRedo();
  void updateUndoRedoButtons();
  PlayerState getCurrentState() const;
  void applyState(const PlayerState &state);

  juce::DrawableButton stretchButton;
  RotaryKnob knobButton;
  RotaryKnob volumeKnob;
  juce::Label volumeValueLabel; // NEW: Volume dB Label
  AnimatedIconButton magnetButton;
  AnimatedIconButton playButton;
  AnimatedIconButton loopButton;
  AnimatedIconButton undoButton;
  AnimatedIconButton redoButton;
  AnimatedIconButton muteButton;
  juce::Slider volumeSlider;
  double previousVolume = 1.0;
  juce::Label timeLabel;
  ClickableLabel stretchModeLabel;
  juce::Label knobValueLabel;
  TimeSignatureControl timeSigControl;
  BPMControl bpmControl;
  juce::TextButton tapButton;
  FileDragHandle fileDragHandle;

  // ... (Icones mantidos iguais) ...
  std::unique_ptr<juce::Drawable> setabaixoIcon;
  std::unique_ptr<juce::Drawable> knobIcon;
  std::unique_ptr<juce::Drawable> magnetIcon;
  std::unique_ptr<juce::Drawable> playIcon;
  std::unique_ptr<juce::Drawable> pauseIcon;
  std::unique_ptr<juce::Drawable> loopIcon;
  std::unique_ptr<juce::Drawable> shareIcon;
  std::unique_ptr<juce::Drawable> undoIcon;
  std::unique_ptr<juce::Drawable> redoIcon;
  std::unique_ptr<juce::Drawable> volumeIcon;
  std::unique_ptr<juce::Drawable> muteIcon;

  juce::Slider speedSlider;
  juce::ComboBox speedModeComboBox;

  juce::AudioFormatManager formatManager;
  juce::AudioThumbnailCache thumbnailCache;
  juce::AudioThumbnail thumbnail;
  juce::AudioTransportSource transportSource;
  std::unique_ptr<juce::AudioFormatReaderSource> readerSource;

  juce::AudioDeviceManager &audioDeviceManager;
  juce::AudioSourcePlayer audioSourcePlayer;
  std::unique_ptr<SoundTouchAudioSource> resampleSource;

  // ... (Variáveis de controle) ...
  bool isDragging = false;
  juce::Point<int> dragStartPosition;
  double dragStartTime = 0.0;
  std::function<void(const juce::File &, double, double)> dragAndDropCallback;
  bool isDraggingSelection = false;
  bool isMouseOverSelection = false;
  bool isFileDragOver = false;
  bool isResizingStart = false;
  bool isResizingEnd = false;
  bool isMouseOverStartEdge = false;
  bool isMouseOverEndEdge = false;
  bool isKnobDragging = false;
  juce::Point<int> knobDragStartPos;
  double knobDragStartValue = 1.0;
  bool isLoaded = false;
  bool isLooping = false;
  bool isMagnetActive = false;
  juce::File currentFile;

  // --- NOVO: Variável para guardar o nome limpo do arquivo ---
  juce::String currentOriginalName;

  double zoomLevel = 1.0;
  double viewStartTime = 0.0;
  double selectionStartTime = -1.0;
  double selectionEndTime = -1.0;
  bool hasSelection = false;
  std::vector<double> tapTimes;
  double lastTapTime = 0.0;
  double baseBpm = 0.0;
  double currentBpm = 120.0;
  juce::Colour waveformColour;
  juce::Colour playedWaveformColour;
  juce::Colour backgroundColour;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPlayerComponent)
};
/* --- END OF FILE AudioPlayerComponent.h --- */