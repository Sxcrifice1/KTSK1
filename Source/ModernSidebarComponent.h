/* --- START OF FILE ModernSidebarComponent.h --- */

#pragma once
#include <JuceHeader.h>

// ==================== BOTÃO DE NAVEGAÇÃO NO MENU ====================
class CompactNavButton : public juce::Component {
public:
  CompactNavButton(const juce::String &text, const juce::String &iconTxt,
                   int idx, std::unique_ptr<juce::Drawable> svgIcon = nullptr)
      : buttonText(text), iconText(iconTxt), index(idx), isActive(false),
        isHovered(false), drawableIcon(std::move(svgIcon)) {
    setInterceptsMouseClicks(true, false);

    if (drawableIcon != nullptr) {
      drawableIcon->replaceColour(juce::Colours::black, juce::Colours::white);
    }
  }

  void paint(juce::Graphics &g) override {
    auto bounds = getLocalBounds().toFloat();
    auto cornerSize = 10.0f;
    auto rect = bounds.reduced(2);

    // --- LÓGICA DE CORES (Igual ao anterior) ---
    juce::Colour colTop, colBot;
    float borderAlpha = 0.0f;

    if (isActive) {
      colTop = juce::Colour(0xff3a3f4a);
      colBot = juce::Colour(0xff181a1f);
      borderAlpha = 0.4f;
    } else {
      colTop = juce::Colour(0xff1f2229);
      colBot = juce::Colour(0xff0a0b0d);
      if (isHovered) {
        colTop = colTop.brighter(0.2f);
        colBot = colBot.brighter(0.2f);
        borderAlpha = 0.3f;
      } else {
        borderAlpha = 0.15f;
      }
    }

    // Fundo e Borda
    juce::ColourGradient grad(colTop, rect.getTopLeft(), colBot,
                              rect.getBottomLeft(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(rect, cornerSize);

    g.setColour(juce::Colours::white.withAlpha(borderAlpha));
    g.drawRoundedRectangle(rect, cornerSize, 1.0f);

    // --- MUDANÇA AQUI: ÍCONE + TEXTO ---

    auto contentArea = rect.reduced(8.0f, 0.0f); // Margem lateral interna

    // 1. Define área do Ícone (Quadrado na esquerda)
    // Reduzi para 24px de largura para ficar menor
    auto iconArea = contentArea.removeFromLeft(30.0f).reduced(0.0f, 8.0f);

    if (drawableIcon != nullptr) {
      // drawWithin vai escalar o path para caber nesse quadrado pequeno
      drawableIcon->drawWithin(g, iconArea, juce::RectanglePlacement::centred,
                               1.0f);
    }

    // 2. Desenha o Texto no espaço que sobrou
    g.setColour(juce::Colours::white);
    g.setFont(
        juce::Font(15.0f, isActive ? juce::Font::bold : juce::Font::plain));

    // Adiciona um pequeno padding à esquerda do texto para não colar no ícone
    contentArea.removeFromLeft(10.0f);

    g.drawText(buttonText, contentArea, juce::Justification::centredLeft, true);
  }

  void mouseEnter(const juce::MouseEvent &) override {
    isHovered = true;
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    repaint();
  }

  void mouseExit(const juce::MouseEvent &) override {
    isHovered = false;
    repaint();
  }

  void mouseDown(const juce::MouseEvent &) override {
    if (onClick)
      onClick();
  }

  void setActive(bool active) {
    isActive = active;
    repaint();
  }

  int getIndex() const { return index; }

  std::function<void()> onClick;

private:
  juce::String buttonText;
  juce::String iconText;
  int index;
  bool isActive;
  bool isHovered;
  std::unique_ptr<juce::Drawable> drawableIcon;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompactNavButton)
};

// ==================== ÁREA CLICÁVEL DO HAMBÚRGUER ====================
class HamburgerClickArea : public juce::Component {
public:
  std::function<void()> onClick;
  std::function<void(bool)> onHoverChange;

  void mouseEnter(const juce::MouseEvent &) override {
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    if (onHoverChange)
      onHoverChange(true);
  }

  void mouseExit(const juce::MouseEvent &) override {
    if (onHoverChange)
      onHoverChange(false);
  }

  void mouseDown(const juce::MouseEvent &) override {
    if (onClick)
      onClick();
  }
};

// ==================== SIDEBAR COM CONTAINER CLICÁVEL ====================
class ModernSidebar : public juce::Component, private juce::Timer {
public:
  ModernSidebar() {
    setInterceptsMouseClicks(false, true);

    clickArea.onClick = [this] { toggleMenu(); };
    clickArea.onHoverChange = [this](bool hovered) {
      isHovered = hovered && !isMenuOpen;
      repaint();
    };
    addAndMakeVisible(clickArea);

    setupNavigation();
  }

  float lerp(float start, float end, float t) {
    return start + (end - start) * t;
  }

  void paint(juce::Graphics &g) override {
    // 1. FUNDO DO CARD (SIDEBAR)
    // Agora recebemos float para usar a precisão de 18.5
    auto bounds = getContainerBounds();

    // --- ARREDONDAMENTO ---
    float cornerRadius = 9.0f;

    g.setColour(juce::Colour(0xff15171c).withAlpha(0.95f));
    g.fillRoundedRectangle(bounds, cornerRadius);

    // Borda do Card
    g.setColour(juce::Colour(0xff30363d).withAlpha(0.8f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), cornerRadius, 1.5f);

    // 2. DEFINE A ÁREA DO ÍCONE
    // Usa as coordenadas float (18.5, 18.0)
    auto iconArea = juce::Rectangle<float>(
        originX, originY, (float)collapsedWidth, (float)collapsedHeight);

    // Lógica de Fundo do Botão (Hover/Open)
    if (isMenuOpen) {
      // Quando aberto, desenha um fundo sutil apenas na area do icone
      g.setColour(juce::Colours::black.withAlpha(0.3f));
      g.fillRoundedRectangle(iconArea, 7.0f);
    } else if (isHovered) {
      // Quando fechado, ilumina o próprio botão (fundo da sidebar)
      g.setColour(juce::Colours::white.withAlpha(0.08f));
      g.fillRoundedRectangle(bounds, cornerRadius);
    }

    // 3. DESENHO DO ÍCONE
    g.setColour(juce::Colours::white);

    float cx = iconArea.getCentreX();
    float cy = iconArea.getCentreY();

    // --- DIMENSÕES DOS RISCOS ---
    float w = 17.0f;
    float h = 2.0f;
    float halfW = w / 2.0f;
    float spacing = 5.5f;

    float anim = hamburgerAnim;

    // Animação X
    float y1 = lerp(cy - spacing, cy, anim);
    float angle1 = lerp(0.0f, juce::MathConstants<float>::pi * 0.25f, anim);

    float y3 = lerp(cy + spacing, cy, anim);
    float angle3 = lerp(0.0f, -juce::MathConstants<float>::pi * 0.25f, anim);

    float midW = lerp(w, 0.0f, anim);
    float midAlpha = lerp(1.0f, 0.0f, anim);

    // Risco Superior
    g.saveState();
    g.addTransform(juce::AffineTransform::rotation(angle1, cx, y1));
    g.fillRoundedRectangle(cx - halfW, y1 - h / 2.0f, w, h, 1.0f);
    g.restoreState();

    // Risco Inferior
    g.saveState();
    g.addTransform(juce::AffineTransform::rotation(angle3, cx, y3));
    g.fillRoundedRectangle(cx - halfW, y3 - h / 2.0f, w, h, 1.0f);
    g.restoreState();

    // Risco do Meio
    if (midAlpha > 0.01f) {
      g.setColour(juce::Colours::white.withAlpha(midAlpha));
      g.fillRoundedRectangle(cx - (midW / 2.0f), cy - h / 2.0f, midW, h, 1.0f);
    }
  }

  void resized() override {
    // Área de clique (converte para int pois setBounds exige inteiros)
    clickArea.setBounds((int)originX, (int)originY, collapsedWidth,
                        collapsedHeight);
    clickArea.toFront(true);

    if (currentExpandedHeight > collapsedHeight) {
      // Converte para int para posicionar componentes filhos
      auto bounds = getContainerBounds().toNearestInt();

      int y = 70;
      int buttonHeight = 50;
      int spacing = 8;
      int sideMargin = 10;

      for (auto *nav : navigation) {
        nav->setBounds(bounds.getX() + sideMargin, y,
                       bounds.getWidth() - (sideMargin * 2), buttonHeight);
        y += buttonHeight + spacing;
      }
    }
  }

  void mouseEnter(const juce::MouseEvent &) override {}
  void mouseMove(const juce::MouseEvent &) override {}
  void mouseExit(const juce::MouseEvent &) override {}
  void mouseDown(const juce::MouseEvent &) override {}

  int getSidebarWidth() const { return 0; }
  bool isSidebarOpen() const { return isMenuOpen; }

  std::function<void(int)> onNavigationChanged;

private:
  juce::OwnedArray<CompactNavButton> navigation;
  HamburgerClickArea clickArea;

  const int buttonWidth = 220;

  // --- DIMENSÕES E POSIÇÃO ---
  const int collapsedHeight = 30;
  const int collapsedWidth = 30;

  // POSIÇÃO DE ORIGEM (FLOAT PARA PRECISÃO):
  // Alterado para 18.5f (mais 0.5 para a direita)
  const float originX = 18.5f;
  const float originY = 13.5f;

  const int expandedHeight = 300;

  int currentExpandedHeight = collapsedHeight;
  int currentExpandedWidth = collapsedWidth;

  float hamburgerAnim = 0.0f;

  bool isMenuOpen = false;
  bool isAnimating = false;
  bool isHovered = false;

  // Retorna Rectangle<float> para desenho preciso
  juce::Rectangle<float> getContainerBounds() {
    return juce::Rectangle<float>(originX, originY, (float)currentExpandedWidth,
                                  (float)currentExpandedHeight);
  }

  void setupNavigation() {
    juce::StringArray navLabels = {
        "KITS", "EXCHANGE", "SETTINGS"}; // Adicionei SETTINGS no texto também

    for (int i = 0; i < navLabels.size(); ++i) {
      std::unique_ptr<juce::Drawable> svg = nullptr;

      if (i == 0) // === KITS ===
      {
        juce::Path p;
        p.startNewSubPath(2.0f, 6.0f);
        p.lineTo(9.0f, 6.0f);
        p.lineTo(11.5f, 3.5f);
        p.lineTo(22.0f, 3.5f);
        p.lineTo(22.0f, 20.0f);
        p.lineTo(2.0f, 20.0f);
        p.closeSubPath();
        p.startNewSubPath(2.0f, 8.0f);
        p.lineTo(22.0f, 8.0f);

        auto d = std::make_unique<juce::DrawablePath>();
        d->setPath(p);
        d->setFill(juce::Colours::transparentBlack);
        d->setStrokeType(juce::PathStrokeType(
            2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        d->setStrokeFill(juce::Colours::white);
        svg = std::move(d);
      } else if (i == 1) // === EXCHANGE ===
      {
        juce::Path p;
        p.startNewSubPath(4.0f, 8.0f);
        p.lineTo(16.0f, 8.0f);
        p.lineTo(16.0f, 5.0f);
        p.lineTo(21.0f, 9.5f);
        p.lineTo(16.0f, 14.0f);
        p.lineTo(16.0f, 11.0f);
        p.lineTo(4.0f, 11.0f);
        p.closeSubPath();

        p.startNewSubPath(20.0f, 17.0f);
        p.lineTo(8.0f, 17.0f);
        p.lineTo(8.0f, 20.0f);
        p.lineTo(3.0f, 15.5f);
        p.lineTo(8.0f, 11.0f);
        p.lineTo(8.0f, 14.0f);
        p.lineTo(20.0f, 14.0f);
        p.closeSubPath();

        auto d = std::make_unique<juce::DrawablePath>();
        d->setPath(p);
        d->setFill(juce::Colours::white);
        svg = std::move(d);
      } else if (i == 2) // === SETTINGS ===
      {
        juce::File assetsDir("C:/Users/User/Desktop/KTSK1/Source/assets");
        juce::File svgFile = assetsDir.getChildFile("SVGFILES/settings.svg");
        if (svgFile.existsAsFile())
          svg = std::unique_ptr<juce::Drawable>(
              juce::Drawable::createFromImageFile(svgFile));
        // Se não tiver o SVG, ele vai desenhar só o texto "SETTINGS"
      }

      // MUDANÇA AQUI: Passamos 'navLabels[i]' no primeiro argumento
      // Passamos "" no segundo argumento (iconText) pois não usamos mais emojis
      auto *btn = navigation.add(
          new CompactNavButton(navLabels[i], "", i, std::move(svg)));

      btn->onClick = [this, i] {
        setActiveNav(i);
        if (onNavigationChanged)
          onNavigationChanged(i);
        toggleMenu();
      };

      btn->setVisible(false);
      addAndMakeVisible(btn);
    }

    setActiveNav(0);
  }

  void setActiveNav(int index) {
    for (auto *nav : navigation)
      nav->setActive(nav->getIndex() == index);
  }

  void toggleMenu() {
    if (isAnimating) {
      stopTimer();
      isAnimating = false;
    }

    isMenuOpen = !isMenuOpen;
    isAnimating = true;
    isHovered = false;

    if (isMenuOpen) {
      for (auto *nav : navigation)
        nav->setVisible(true);
    }

    startTimerHz(60);
  }

  void timerCallback() override {
    int targetHeight = isMenuOpen ? expandedHeight : collapsedHeight;
    int targetWidth = isMenuOpen ? buttonWidth : collapsedWidth;
    float targetAnim = isMenuOpen ? 1.0f : 0.0f;

    int diffHeight = targetHeight - currentExpandedHeight;
    int diffWidth = targetWidth - currentExpandedWidth;
    float diffAnim = targetAnim - hamburgerAnim;

    if (std::abs(diffHeight) < 2 && std::abs(diffWidth) < 2 &&
        std::abs(diffAnim) < 0.01f) {
      currentExpandedHeight = targetHeight;
      currentExpandedWidth = targetWidth;
      hamburgerAnim = targetAnim;
      stopTimer();
      isAnimating = false;
      updateMenuVisibility();
    } else {
      float smoothFactor = 0.25f;
      currentExpandedHeight += static_cast<int>(diffHeight * smoothFactor);
      currentExpandedWidth += static_cast<int>(diffWidth * smoothFactor);

      // Animação do ícone
      hamburgerAnim += diffAnim * 0.2f;

      if (!isMenuOpen &&
          currentExpandedHeight < (expandedHeight + collapsedHeight) / 2) {
        for (auto *nav : navigation)
          nav->setVisible(false);
      }
    }

    resized();
    repaint();
  }

  void updateMenuVisibility() {
    if (isMenuOpen) {
      for (auto *nav : navigation) {
        nav->setVisible(true);
        nav->toFront(false);
      }
    } else {
      for (auto *nav : navigation)
        nav->setVisible(false);
    }
    clickArea.toFront(true);
  }

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModernSidebar)
};

/* --- END OF FILE ModernSidebarComponent.h --- */