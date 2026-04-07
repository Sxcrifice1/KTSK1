/* --- START OF FILE FlatButtonLookAndFeel.h --- */

#pragma once

#include <JuceHeader.h>

/**
 * @brief LookAndFeel customizado para o KitSync.
 * Define o estilo visual dos Botões, Menus de Contexto e Alertas.
 */
class FlatButtonLookAndFeel : public juce::LookAndFeel_V4 {
public:
  FlatButtonLookAndFeel() {
    setDefaultSansSerifTypefaceName("Segoe UI");

    // Cores globais do AlertWindow
    setColour(juce::AlertWindow::backgroundColourId, juce::Colour(0xff0d1117));
    setColour(juce::AlertWindow::textColourId, juce::Colours::white);
    setColour(juce::AlertWindow::outlineColourId, juce::Colour(0xff30363d));

    // Cor de fundo do Menu (Transparente para evitar o quadrado branco)
    setColour(juce::PopupMenu::backgroundColourId,
              juce::Colours::transparentBlack);
    setColour(juce::PopupMenu::textColourId, juce::Colours::white);
  }

  // ==============================================================================
  // 1. ESTILIZAÇÃO DOS BOTÕES
  // ==============================================================================

  void drawButtonBackground(juce::Graphics &g, juce::Button &button,
                            const juce::Colour &backgroundColour,
                            bool isMouseOverButton,
                            bool isButtonDown) override {
    juce::Colour baseColour = backgroundColour;
    if (dynamic_cast<juce::AlertWindow *>(button.getTopLevelComponent()))
      baseColour = juce::Colour(0xff21262d);

    auto bounds = button.getLocalBounds().toFloat();
    float cornerRadius = 5.0f;
    if (button.getProperties().contains("cornerRadius"))
      cornerRadius = (float)button.getProperties()["cornerRadius"];

    g.setColour(baseColour);
    g.fillRoundedRectangle(bounds, cornerRadius);

    if (isMouseOverButton) {
      if (backgroundColour.getAlpha() == 0) {
        // Special case for transparent buttons (Hitboxes over images)
        // User requested: Darker (Black 0.2)
        g.setColour(juce::Colours::black.withAlpha(0.2f));
        g.fillRoundedRectangle(bounds, cornerRadius);
      } else {
        // Default highlight for colored buttons
        g.setColour(juce::Colours::white.withAlpha(0.1f));
        g.fillRoundedRectangle(bounds, 5.0f);
      }
    }
  }

  void drawDrawableButton(juce::Graphics &g, juce::DrawableButton &button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override {

    // Check if the button has a specific background color set
    juce::Colour bgCol = button.findColour(
        button.getToggleState() ? juce::DrawableButton::backgroundOnColourId
                                : juce::DrawableButton::backgroundColourId);

    // If transparent/default, fallback to dark theme color ONLY IF user hasn't
    // explicitly set transparent However, since we want to support transparent
    // buttons, we rely on the button's property. Legacy fallback: If mostly
    // transparent and NOT toggled, use the dark BG? No, let's respect the
    // color. If it's transparent, we draw nothing. BUT, existing buttons might
    // rely on the LF drawing the background. Let's assume if it is EXACTLY
    // transparentBlack (default), we might want the old behavior? Actually,
    // safest way implies checking if the property was set. Compromise: If it is
    // transparent, we draw nothing (fixing the square background issue). If we
    // want the old gray background, the button should set it. BUT, for safety
    // of existing code (if any rely on it), maybe we keep the gray if no color
    // is set? AudioPlayerComponent's usage doesn't seem to rely on
    // DrawableButton visibility (stretchButton is 0 alpha). So we can safely
    // use the color from the button.

    if (!bgCol.isTransparent()) {
      auto bounds = button.getLocalBounds().toFloat();
      // "Deixe menor o fundo" -> Reduced background
      auto bgBounds = bounds.reduced(2.0f);

      g.setColour(bgCol);
      g.fillRoundedRectangle(bgBounds, 8.0f); // Rounder corners
    }

    // Highlight logic (Hover)
    if (shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown) {
      auto bounds = button.getLocalBounds().toFloat();
      auto bgBounds = bounds.reduced(2.0f);
      g.setColour(juce::Colours::white.withAlpha(0.05f));
      g.fillRoundedRectangle(bgBounds, 8.0f);
    }

    juce::Drawable *image = button.getNormalImage();
    if (image == nullptr)
      return;

    auto bounds = button.getLocalBounds().toFloat();
    bool isMouseOver = button.isMouseOver();
    bool isMouseDown = button.isMouseButtonDown();

    float scale = 0.70f;
    if (isMouseOver && !isMouseDown)
      scale = 0.80f;
    else if (isMouseDown)
      scale = 0.65f;

    auto scaledWidth = bounds.getWidth() * scale;
    auto scaledHeight = bounds.getHeight() * scale;

    auto imageBounds = juce::Rectangle<float>(
        bounds.getCentreX() - scaledWidth * 0.5f,
        bounds.getCentreY() - scaledHeight * 0.5f, scaledWidth, scaledHeight);

    auto drawableCopy = image->createCopy();
    juce::Colour iconColour = juce::Colours::white;
    float opacity = 1.0f;

    if (!button.isEnabled())
      opacity = 0.3f;
    else if (button.getToggleState())
      iconColour = juce::Colour(0xff00d9ff);
    else if (isMouseDown || isMouseOver)
      opacity = 0.85f;

    drawableCopy->replaceColour(juce::Colours::black,
                                iconColour.withAlpha(opacity));
    drawableCopy->replaceColour(juce::Colours::white,
                                iconColour.withAlpha(opacity));
    drawableCopy->replaceColour(juce::Colour(0xff000000),
                                iconColour.withAlpha(opacity));

    drawableCopy->drawWithin(g, imageBounds, juce::RectanglePlacement::centred,
                             opacity);
  }

  // ==============================================================================
  // 2. ESTILIZAÇÃO DO MENU DE OPÇÕES (POPUP)
  // ==============================================================================

  // Correção para as pontas brancas: Recortamos a região de desenho
  void drawPopupMenuBackground(juce::Graphics &g, int width,
                               int height) override {
    auto area = juce::Rectangle<float>(0, 0, (float)width, (float)height);

    g.saveState();
    // Cria um caminho arredondado
    juce::Path clipPath;
    clipPath.addRoundedRectangle(area, 8.0f);

    // Reduz a área de desenho para esse caminho (corta as pontas quadradas)
    g.reduceClipRegion(clipPath);

    // Fundo Escuro com transparência
    g.setColour(juce::Colour(0xff0d1117).withAlpha(0.95f));
    g.fillAll(); // Preenche tudo dentro do clip

    // Borda
    g.setColour(juce::Colour(0xff30363d));
    g.drawRoundedRectangle(area, 8.0f, 1.0f);

    g.restoreState();
  }

  void drawPopupMenuItem(juce::Graphics &g, const juce::Rectangle<int> &area,
                         bool isSeparator, bool isActive, bool isHighlighted,
                         bool isTicked, bool hasSubMenu,
                         const juce::String &text,
                         const juce::String &shortcutKeyText,
                         const juce::Drawable *icon,
                         const juce::Colour *textColour) override {
    if (isSeparator) {
      auto r = area.reduced(10, 0);
      g.setColour(juce::Colour(0xff30363d));
      g.fillRect(r.getX(), area.getCentreY(), r.getWidth(), 1);
      return;
    }

    auto r = area.toFloat();

    if (isHighlighted && isActive) {
      g.setColour(juce::Colour(0xff00d9ff).withAlpha(0.15f));
      g.fillRoundedRectangle(r.reduced(4.0f, 1.0f), 4.0f);
    }

    juce::Colour textCol = juce::Colours::grey;
    if (isActive) {
      if (isHighlighted)
        textCol = juce::Colour(0xff00d9ff);
      else
        textCol = juce::Colours::white;
    }

    g.setColour(textCol);
    g.setFont(getPopupMenuFont());

    auto textBounds = r.reduced(12, 0);
    g.drawFittedText(text, textBounds.toNearestInt(),
                     juce::Justification::centredLeft, 1);

    if (isTicked) {
      g.setColour(isActive ? (isHighlighted ? juce::Colour(0xff00d9ff)
                                            : juce::Colours::white)
                           : juce::Colours::grey);
      auto tickBounds = r.removeFromRight(20).reduced(5).toFloat();
      g.fillEllipse(tickBounds.getCentreX() - 3, tickBounds.getCentreY() - 3, 6,
                    6);
    }
  }

  juce::Font getPopupMenuFont() override {
    return juce::Font("Segoe UI", 14.0f, juce::Font::plain);
  }
  int getPopupMenuBorderSize() override { return 0; }

  // ==============================================================================
  // 3. ESTILIZAÇÃO DA JANELA DE ALERTA (ALERT BOX)
  // ==============================================================================

  void drawAlertBox(juce::Graphics &g, juce::AlertWindow &alert,
                    const juce::Rectangle<int> &textArea,
                    juce::TextLayout &textLayout) override {
    auto bounds = alert.getLocalBounds().toFloat();

    g.setColour(juce::Colour(0xff0d1117));
    g.fillRoundedRectangle(bounds, 10.0f);

    g.setColour(juce::Colour(0xff30363d));
    g.drawRoundedRectangle(bounds, 10.0f, 1.0f);

    g.setColour(juce::Colours::white);
    g.setFont(getAlertWindowHeaderFont());

    auto headerArea = bounds.removeFromTop(40.0f).reduced(15.0f, 0);
    g.drawText(alert.getName(), headerArea, juce::Justification::centredLeft,
               true);

    g.setColour(juce::Colour(0xff30363d));
    g.drawLine(bounds.getX(), bounds.getY(), bounds.getRight(), bounds.getY(),
               1.0f);

    g.setColour(juce::Colours::lightgrey);
    textLayout.draw(g, textArea.toFloat());
  }

  juce::Font getAlertWindowMessageFont() {
    return juce::Font("Segoe UI", 14.0f, juce::Font::plain);
  }
  juce::Font getAlertWindowHeaderFont() {
    return juce::Font("Segoe UI", 16.0f, juce::Font::bold);
  }
  // ==============================================================================
  // 4. ESTILIZAÇÃO DA SCROLLBAR
  // ==============================================================================

  int getDefaultScrollbarWidth() override {
    return 5;
  } // Mais fina (padrão é ~14-16)

  void drawScrollbar(juce::Graphics &g, juce::ScrollBar &scrollbar, int x,
                     int y, int width, int height, bool isScrollbarVertical,
                     int thumbStartPosition, int thumbSize, bool isMouseOver,
                     bool isMouseDown) override {

    // 1. Fundo da Scrollbar (Track)
    // Imperceptível ou muito sutil
    // g.fillAll(juce::Colour(0xff0d1117)); // Se quiser fundo

    // 2. Thumb (A barra que mexe)
    if (thumbSize > 0) {
      juce::Rectangle<int> thumbBounds;

      if (isScrollbarVertical) {
        thumbBounds =
            juce::Rectangle<int>(x, thumbStartPosition, width, thumbSize);
      } else {
        thumbBounds =
            juce::Rectangle<int>(thumbStartPosition, y, thumbSize, height);
      }

      // Cor do Thumb
      // Azul se mouse over/down, cinza escuro se idle? Ou sempre azul style?
      // O usuário pediu "azul" no começo ("quadradinho azul") mas mudou
      // favorito. Vamos manter consistente com o tema (Cyan 0xff00d9ff) ou
      // cinza discreto? Imagem mostrava azul. Vamos usar o Cyan do tema com
      // opacidade.

      juce::Colour thumbCol = juce::Colours::white.withAlpha(0.5f);

      g.setColour(thumbCol);

      // Desenhar formato customizado:
      // "pontas da esquerda pontudas e as pontas da direita sejam arredondadas"
      // Isso faz sentido para scrollbar vertical na direita.

      if (isScrollbarVertical) {
        // Use full width (remove padding) for better proportion
        auto rb = thumbBounds.toFloat();

        // Reverting to fully rounded on both sides
        // Radius = half of width ensures a perfect "pill" shape
        float cornerSize = rb.getWidth() * 0.5f;

        g.fillRoundedRectangle(rb, cornerSize);
      } else {
        // Horizontal (fallback simples arredondado)
        g.fillRoundedRectangle(thumbBounds.toFloat(), 4.0f);
      }
    }
  }

  juce::Font getAlertWindowFont() override {
    return getAlertWindowMessageFont();
  }
};

/* --- END OF FILE FlatButtonLookAndFeel.h --- */