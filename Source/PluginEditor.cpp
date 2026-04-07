/* --- START OF FILE PluginEditor.cpp --- */

#include "PluginEditor.h"
#include "AssetsHelper.h"
#include "PluginProcessor.h"

// --- CONSTANTES DE LAYOUT ---
static const int kBoxWidth = 300;
static const int kBoxHeight = 35;
static const int kStartY = 128;
static const int kSpacing = 55;
static const int kButtonHeight = 45;

// === URL BASE ===
static const juce::String kBackendBaseURL = "https://api.clydes.com.br";

// === ÍCONE DO GOOGLE (SVG) ===
static const char *kGoogleIconSvg = R"(
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 48 48">
    <path fill="#EA4335" d="M24 9.5c3.54 0 6.71 1.22 9.21 3.6l6.85-6.85C35.9 2.38 30.47 0 24 0 14.62 0 6.51 5.38 2.56 13.22l7.98 6.19C12.43 13.72 17.74 9.5 24 9.5z"/>
    <path fill="#4285F4" d="M46.98 24.55c0-1.57-.15-3.09-.38-4.55H24v9.02h12.94c-.58 2.96-2.26 5.48-4.78 7.18l7.73 6c4.51-4.18 7.09-10.36 7.09-17.65z"/>
    <path fill="#FBBC05" d="M10.53 28.59c-.48-1.45-.76-2.99-.76-4.59s.27-3.14.76-4.59l-7.98-6.19C.92 16.46 0 20.12 0 24c0 3.88.92 7.54 2.56 10.78l7.97-6.19z"/>
    <path fill="#34A853" d="M24 48c6.48 0 11.93-2.13 15.89-5.81l-7.73-6c-2.15 1.45-4.92 2.3-8.16 2.3-6.26 0-11.57-4.22-13.47-9.91l-7.98 6.19C6.51 42.62 14.62 48 24 48z"/>
</svg>
)";

KitSyncAudioProcessorEditor::KitSyncAudioProcessorEditor(
    KitSyncAudioProcessor &p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
  DBG("========== PLUGIN EDITOR CONSTRUCTOR ==========");
  rememberMeToggle.setButtonText("Manter conectado");
  rememberMeToggle.setColour(juce::ToggleButton::textColourId,
                             juce::Colours::white);
  rememberMeToggle.setColour(juce::ToggleButton::tickColourId,
                             juce::Colour(0xff3fb950));
  rememberMeToggle.setToggleState(true, juce::dontSendNotification);
  addAndMakeVisible(rememberMeToggle);

  juce::String token = audioProcessor.getAuthToken();
  auto userInfo = audioProcessor.getUserInfo();
  if (token.isNotEmpty() && userInfo.email.isNotEmpty()) {
    isLoggedIn = true;
    showMainInterface();
  } else {
    isLoggedIn = false;
    showLoginScreen();
  }
  setSize(700, 500);
}

KitSyncAudioProcessorEditor::~KitSyncAudioProcessorEditor() {
  if (authServer) {
    if (authServer->isThreadRunning()) {
      authServer->signalThreadShouldExit();
      authServer->stopThread(2000);
    }
    authServer.reset();
  }

  // Limpar LookAndFeel dos componentes da tela de login para evitar crash
  emailEditor.setLookAndFeel(nullptr);
  passwordEditor.setLookAndFeel(nullptr);
  rememberMeToggle.setLookAndFeel(nullptr);
  loginButton.setLookAndFeel(nullptr);
  googleButton.setLookAndFeel(nullptr);

  mainComponent.reset();
}

void KitSyncAudioProcessorEditor::showLoginScreen() {
  loginTitleLabel.setVisible(false);

  // 1. Configuração dos Inputs
  auto setupEditor = [this](juce::TextEditor &ed, juce::String placeholder) {
    ed.setLookAndFeel(&loginLookAndFeel);
    ed.setTextToShowWhenEmpty(placeholder, juce::Colours::grey.withAlpha(0.4f));
    ed.setColour(juce::TextEditor::backgroundColourId,
                 juce::Colours::transparentBlack);
    ed.setColour(juce::TextEditor::outlineColourId,
                 juce::Colours::transparentBlack);
    ed.setColour(juce::TextEditor::focusedOutlineColourId,
                 juce::Colours::white.withAlpha(0.12f));
    ed.setColour(juce::TextEditor::textColourId, juce::Colours::white);

    // Ajustes de Visual
    ed.setFont(juce::Font(18.0f)); // Revertido para 18px (mais equilibrado)
    ed.setJustification(juce::Justification::centred);
    addAndMakeVisible(ed);
  };

  setupEditor(emailEditor, "Email");
  setupEditor(passwordEditor, "Password");
  passwordEditor.setPasswordCharacter('*');

  rememberMeToggle.setVisible(true);
  rememberMeToggle.setLookAndFeel(&loginLookAndFeel);
  rememberMeToggle.setButtonText("Manter conectado");
  rememberMeToggle.setColour(juce::ToggleButton::textColourId,
                             juce::Colours::grey);
  rememberMeToggle.setColour(juce::ToggleButton::tickColourId,
                             juce::Colour(0xff3fb950));

  // 2. Configuração dos Botões
  auto setupBtn = [this](juce::TextButton &btn, juce::String text) {
    btn.setLookAndFeel(&loginLookAndFeel);
    btn.setButtonText(text);
    btn.setColour(juce::TextButton::buttonColourId,
                  juce::Colours::transparentBlack);
    btn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible(btn);
  };

  setupBtn(loginButton, "ENTRAR");
  loginButton.onClick = [this] { handleLogin(); };

  setupBtn(googleButton, "Login com Google");
  googleButton.onClick = [this] { handleGoogleLogin(); };

  statusLabel.setJustificationType(juce::Justification::centred);
  statusLabel.setColour(juce::Label::textColourId, juce::Colours::white);
  addAndMakeVisible(statusLabel);
}

void KitSyncAudioProcessorEditor::showMainInterface() {
  emailEditor.setVisible(false);
  passwordEditor.setVisible(false);
  rememberMeToggle.setVisible(false);
  loginButton.setVisible(false);
  googleButton.setVisible(false);
  statusLabel.setVisible(false);

  if (audioProcessor.getAuthToken().isEmpty()) {
    isLoggedIn = false;
    showLoginScreen();
    return;
  }

  mainComponent = std::make_unique<MainComponent>(audioProcessor);

  mainComponent->onLogoutRequest = [this]() {
    // 1. Desconecta logicamente
    audioProcessor.logout();
    isLoggedIn = false;

    // 2. Remove o componente da tela e esconde IMEDIATAMENTE
    // Isso garante que ele pare de desenhar antes de ser deletado
    if (mainComponent != nullptr) {
      mainComponent->setVisible(false);
      removeChildComponent(mainComponent.get());
    }

    // 3. Deleta a memória de forma segura na thread de mensagem
    juce::MessageManager::callAsync([this] {
      // Aqui o componente já não é mais visível nem pai de ninguém
      mainComponent.reset();

      showLoginScreen();
      resized();
    });
  };

  addAndMakeVisible(mainComponent.get());
  resized();
}

void KitSyncAudioProcessorEditor::handleLogin() {
  auto email = emailEditor.getText();
  auto password = passwordEditor.getText();
  if (email.isEmpty() || password.isEmpty()) {
    statusLabel.setText("Preencha todos os campos", juce::dontSendNotification);
    statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xfff85149));
    return;
  }
  statusLabel.setText("Conectando...", juce::dontSendNotification);
  loginButton.setEnabled(false);
  googleButton.setEnabled(false);
  rememberMeToggle.setEnabled(false);
  audioProcessor.getAPI().login(
      email, password,
      [this](bool success, juce::String token, juce::String errorMsg) {
        if (success) {
          bool shouldPersist = rememberMeToggle.getToggleState();
          audioProcessor.setAuthToken(token, shouldPersist);
          auto userInfo = audioProcessor.getAPI().getUserInfoFromToken(token);
          audioProcessor.setUserInfo(userInfo);
          statusLabel.setText("Login Sucesso!", juce::dontSendNotification);
          statusLabel.setColour(juce::Label::textColourId,
                                juce::Colour(0xff3fb950));
          juce::Timer::callAfterDelay(1000, [this]() {
            isLoggedIn = true;
            showMainInterface();
          });
        } else {
          statusLabel.setText(errorMsg, juce::dontSendNotification);
          statusLabel.setColour(juce::Label::textColourId,
                                juce::Colour(0xfff85149));
          loginButton.setEnabled(true);
          googleButton.setEnabled(true);
          rememberMeToggle.setEnabled(true);
        }
      });
}

void KitSyncAudioProcessorEditor::handleGoogleLogin() {
  statusLabel.setText("Iniciando conexao...", juce::dontSendNotification);
  loginButton.setEnabled(false);
  googleButton.setEnabled(false);
  rememberMeToggle.setEnabled(false);

  if (authServer) {
    authServer.reset();
  }

  // Cria o servidor
  authServer = std::make_unique<LocalAuthServer>(
      // --- CALLBACK DE SUCESSO ---
      [this](juce::String token) {
        DBG("Token Google Recebido: " + token);
        bool shouldPersist = rememberMeToggle.getToggleState();
        audioProcessor.setAuthToken(token, shouldPersist);
        auto userInfo = audioProcessor.getAPI().getUserInfoFromToken(token);
        audioProcessor.setUserInfo(userInfo);

        juce::MessageManager::callAsync([this] {
          statusLabel.setText("Login Sucesso!", juce::dontSendNotification);
          statusLabel.setColour(juce::Label::textColourId,
                                juce::Colour(0xff3fb950));
          isLoggedIn = true;
          showMainInterface();
          authServer.reset(); // SÓ DESLIGA O SERVIDOR NO SUCESSO
        });
      },
      // --- CALLBACK DE ERRO ---
      [this](juce::String errorMsg) {
        juce::MessageManager::callAsync([this, errorMsg] {
          // AQUI ESTAVA O ERRO: NÃO resetamos o authServer aqui.
          // Mantemos ele vivo para caso o usuário clique em "Tentar Novamente"
          // no navegador.

          statusLabel.setText("Aguardando nova tentativa...",
                              juce::dontSendNotification);
          statusLabel.setColour(juce::Label::textColourId,
                                juce::Colours::orange);

          // Habilitamos os botões caso o usuário queira cancelar pelo plugin e
          // tentar via email
          loginButton.setEnabled(true);
          googleButton.setEnabled(true);
          rememberMeToggle.setEnabled(true);

          // NOTA: Não chamamos authServer.reset() aqui!
        });
      });

  authServer->startThread();

  juce::Thread::launch([this] {
    int attempts = 0;
    while (authServer && authServer->getBoundPort() == 0 && attempts < 20) {
      juce::Thread::sleep(100);
      attempts++;
    }

    if (!authServer || authServer->getBoundPort() == 0) {
      juce::MessageManager::callAsync([this] {
        statusLabel.setText("Erro: Nenhuma porta local disponivel",
                            juce::dontSendNotification);
        loginButton.setEnabled(true);
        googleButton.setEnabled(true);
        rememberMeToggle.setEnabled(true);
      });
      return;
    }

    int chosenPort = authServer->getBoundPort();
    DBG("Plugin: Usando a porta " + juce::String(chosenPort) +
        " para o handshake.");

    juce::String timestamp = juce::String(juce::Time::getMillisecondCounter());
    juce::String apiUrl = kBackendBaseURL + "/api/auth/google/url?port=" +
                          juce::String(chosenPort) + "&t=" + timestamp;

    juce::URL urlObj(apiUrl);
    juce::String jsonResponse;

    try {
      auto options =
          juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
              .withConnectionTimeoutMs(10000);
      auto stream = urlObj.createInputStream(options);
      if (stream)
        jsonResponse = stream->readEntireStreamAsString();
    } catch (...) {
    }

    if (jsonResponse.isNotEmpty()) {
      juce::var jsonVar = juce::JSON::parse(jsonResponse);
      if (jsonVar.hasProperty("url")) {
        juce::String googleAuthUrl = jsonVar["url"].toString();
        juce::URL(googleAuthUrl).launchInDefaultBrowser();

        juce::MessageManager::callAsync([this] {
          statusLabel.setText("Aguardando navegador...",
                              juce::dontSendNotification);
        });
      } else {
        juce::MessageManager::callAsync([this] {
          statusLabel.setText("Erro: Backend nao retornou URL",
                              juce::dontSendNotification);
          loginButton.setEnabled(true);
          googleButton.setEnabled(true);
          rememberMeToggle.setEnabled(true);
        });
      }
    } else {
      juce::MessageManager::callAsync([this] {
        statusLabel.setText("Erro de conexao com a internet",
                            juce::dontSendNotification);
        loginButton.setEnabled(true);
        googleButton.setEnabled(true);
        rememberMeToggle.setEnabled(true);
      });
    }
  });
}

void KitSyncAudioProcessorEditor::drawStyledBox(juce::Graphics &g, int x, int y,
                                                int w, int h) {
  juce::Rectangle<float> rect(x, y, w, h);
  g.setColour(juce::Colour(0x77000000));
  g.fillRoundedRectangle(rect, 8.0f);
  g.setColour(juce::Colour(0x44FFFFFF));
  g.drawRoundedRectangle(rect, 8.0f, 1.0f);
}

void KitSyncAudioProcessorEditor::paint(juce::Graphics &g) {
  // 1. Fundo base (caso a imagem falhe)
  g.fillAll(juce::Colour(0xff0d1117));

  if (!isLoggedIn) {
    // 2. Desenha o seu background do Photoshop
    // Dynamic loading from assets
    juce::File assetsDir = AssetsHelper::findAssetsDirectory();
    auto bgImage =
        juce::ImageCache::getFromFile(assetsDir.getChildFile("LOGIN.png"));
    if (bgImage.isValid()) {
      g.drawImage(bgImage, getLocalBounds().toFloat(),
                  juce::RectanglePlacement::stretchToFit);
    }

    if (googleButton.isVisible()) {
      // Desenha o ícone colorido do Google ao lado do texto
      auto svgXml = juce::XmlDocument::parse(kGoogleIconSvg);
      if (svgXml != nullptr) {
        auto drawable = juce::Drawable::createFromSVG(*svgXml);
        if (drawable != nullptr) {
          int textCenterX = (getWidth() - kBoxWidth) / 2;
          int googleY = googleButton.getY();
          float iconSize = 22.0f; // Aumentado para 22px
          float iconX =
              textCenterX +
              45.0f; // Ajustado levemente para a esquerda para equilibrar
          float iconY =
              googleY + (googleButton.getHeight() - iconSize) / 2.0f - 3.0f;

          drawable->setTransform(
              juce::AffineTransform::translation(iconX, iconY)
                  .scaled(iconSize / 48.0f, iconSize / 48.0f, iconX, iconY));
          drawable->draw(g, 1.0f);
        }
      }
    }
  }
}

void KitSyncAudioProcessorEditor::resized() {
  if (!isLoggedIn) {
    int textCenterX = (getWidth() - kBoxWidth) / 2;
    emailEditor.setBounds(textCenterX, kStartY, kBoxWidth, kBoxHeight);
    passwordEditor.setBounds(textCenterX, kStartY + kSpacing, kBoxWidth,
                             kBoxHeight);
    int checkboxY = kStartY + kSpacing + kBoxHeight +
                    17; // Ajustado um pouco mais para baixo
    // textCenterX - 3: Ajustado um pouco mais para a esquerda
    rememberMeToggle.setBounds(textCenterX - 3, checkboxY, kBoxWidth, 24);
    int loginY = checkboxY + 48;
    loginButton.setBounds(textCenterX, loginY, kBoxWidth, kButtonHeight);
    int googleY = loginY + kButtonHeight + 15;
    googleButton.setBounds(textCenterX, googleY, kBoxWidth, kButtonHeight);
    statusLabel.setBounds(textCenterX, googleY + kButtonHeight + 20, kBoxWidth,
                          30);
  } else if (mainComponent != nullptr) {
    mainComponent->setBounds(getLocalBounds());
  }
}

/* --- END OF FILE PluginEditor.cpp --- */