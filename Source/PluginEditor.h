/* --- START OF FILE PluginEditor.h --- */

#pragma once

#include "MainComponent.h"
#include "PluginProcessor.h"
#include <JuceHeader.h>

// ==============================================================================
// CLASSE AUXILIAR: SERVIDOR LOCAL PARA GOOGLE AUTH
// ==============================================================================
class LocalAuthServer : public juce::Thread {
public:
  LocalAuthServer(std::function<void(juce::String)> onTokenReceived,
                  std::function<void(juce::String)> onError)
      : Thread("AuthServer"), callback(onTokenReceived),
        errorCallback(onError) {}

  ~LocalAuthServer() override {
    signalThreadShouldExit();
    serverSocket.close();
    stopThread(4000);
  }

  int getBoundPort() const { return boundPort; }

  void run() override {
    const int minPort = 12345;
    const int maxPort = 12360;
    int portRange = maxPort - minPort + 1;

    boundPort = 0;

    // 1. TENTATIVA DE BIND
    juce::Random rng(juce::Time::getMillisecondCounter());
    int startOffset = rng.nextInt(portRange);

    for (int i = 0; i < portRange; ++i) {
      if (threadShouldExit())
        return;
      int portToTest = minPort + ((startOffset + i) % portRange);

      // "127.0.0.1" força IPv4
      if (serverSocket.createListener(portToTest, "127.0.0.1")) {
        boundPort = portToTest;
        DBG("LocalAuthServer: SUCESSO! Escutando na porta " +
            juce::String(boundPort));
        break;
      }
    }

    if (boundPort == 0) {
      auto cb = errorCallback;
      if (cb) {
        juce::MessageManager::callAsync(
            [cb] { cb("Erro: Nenhuma porta local disponivel."); });
      }
      return;
    }

    // 2. LOOP DE ESCUTA
    while (!threadShouldExit()) {
      int readyState = serverSocket.waitUntilReady(true, 500);

      if (readyState < 0)
        break; // Erro
      if (readyState == 0)
        continue; // Timeout

      auto *client = serverSocket.waitForNextConnection();
      if (client) {
        std::unique_ptr<juce::StreamingSocket> clientSocket(client);

        if (clientSocket->waitUntilReady(true, 3000) > 0) {
          char buffer[8192] = {0};
          int bytesRead = clientSocket->read(buffer, sizeof(buffer) - 1, false);

          if (bytesRead > 0) {
            juce::String request(buffer, (size_t)bytesRead);

            // --- CASO 1: LOGIN SUCESSO ---
            if (request.contains("token=")) {
              auto token = request.fromFirstOccurrenceOf("token=", false, false)
                               .upToFirstOccurrenceOf(" ", false, false);

              sendSuccessHtml(clientSocket.get());

              auto cb = callback;
              if (cb) {
                juce::MessageManager::callAsync([cb, token] { cb(token); });
              }
              return;
            }
            // --- CASO 2: ERRO OU CANCELAMENTO ---
            // --- CASO 2: ERRO OU CANCELAMENTO ---
            else if (request.contains("error=")) {
              juce::String apiUrl =
                  "https://api.clydes.com.br/api/auth/google/url?port=" +
                  juce::String(boundPort);

              sendErrorHtml(clientSocket.get(), apiUrl);

              auto cb = errorCallback;
              if (cb) {
                juce::MessageManager::callAsync(
                    [cb] { cb("Login cancelado. Verifique o navegador."); });
              }
              // IMPORTANTE: NÃO COLOCAR 'return;' AQUI.
              // O loop deve continuar para aceitar a conexão do "Tentar
              // Novamente".
            } else {
              juce::String notFound =
                  "HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n";
              clientSocket->write(notFound.toRawUTF8(), notFound.length());
              clientSocket->close();
            }
          } else {
            clientSocket->close();
          }
        } else {
          clientSocket->close();
        }
      }
    }
  }

private:
  void sendSuccessHtml(juce::StreamingSocket *socket) {
    // HTML DE SUCESSO
    juce::String htmlContent = juce::String::fromUTF8(R"HTML(
<!DOCTYPE html>
<html lang="pt-br">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
<link rel="icon" type="image/png" href="https://i.postimg.cc/t4Q3L0wt/logo.png">
    <title>CLYDES STUDIO</title>
    <style>
        :root { --text-color: #ffffff; --hover-color: #888; }
        * { margin: 0; padding: 0; box-sizing: border-box; }
        body { background-color: #000; display: flex; flex-direction: column; justify-content: center; align-items: center; min-height: 100vh; overflow: hidden; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif; position: relative; }
        .background { position: fixed; top: 0; left: 0; width: 100%; height: 100%; background-image: url('https://i.postimg.cc/Y9y9PmKj/design.png'); background-size: cover; background-position: center; filter: blur(8px) brightness(0.4); z-index: -1; transform: scale(1.1); }
        .status-container { position: absolute; top: 15%; text-align: center; z-index: 5; }
        .status-msg { display: flex; gap: 2px; color: #fff; font-size: 1rem; letter-spacing: 0.2em; text-transform: uppercase; padding: 15px 40px; border-bottom: 1px solid rgba(255, 255, 255, 0.1); }
        .char { display: inline-block; opacity: 0; animation: waveIn 0.6s cubic-bezier(0.68, -0.55, 0.265, 1.55) forwards, blinkPulse 2s infinite ease-in-out; }
        @keyframes waveIn { 0% { opacity: 0; transform: translateY(-50px) scaleY(1.5); } 70% { transform: translateY(5px) scaleY(0.8); } 100% { opacity: 0.8; transform: translateY(0) scaleY(1); } }
        @keyframes blinkPulse { 0%, 100% { opacity: 0.3; filter: blur(1px); } 50% { opacity: 0.8; filter: blur(0px); } }
        .me { display: block; margin-bottom: 2em; width: 180px; height: auto; position: relative; z-index: 2; background-color: transparent; object-fit: contain; transition: transform 0.6s cubic-bezier(0.165, 0.84, 0.44, 1), filter 0.6s ease; filter: drop-shadow(0 0 15px rgba(0, 0, 0, 0.8)); }
        .me:hover { transform: scale(1.08); filter: drop-shadow(0 0 20px rgba(255, 255, 255, 0.15)); }
        .social { text-align: center; font-size: 2.5em; color: var(--text-color); display: flex; justify-content: center; gap: 1.5em; z-index: 2; }
        .social a { color: inherit; text-decoration: none; display: inline-block; transition: all 0.4s ease; }
        .social svg { width: 28px; height: 28px; fill: none; stroke: currentColor; stroke-width: 1.5; stroke-linecap: round; stroke-linejoin: round; cursor: pointer; filter: drop-shadow(0 2px 4px rgba(0,0,0,0.5)); animation: fadeIn 1.2s ease-out forwards; opacity: 0; }
        @keyframes fadeIn { from { opacity: 0; transform: translateY(10px); } to { opacity: 1; transform: translateY(0); } }
        .social a:nth-child(1) svg { animation-delay: 1.5s; }
        .social a:nth-child(2) svg { animation-delay: 1.7s; }
        .social a:hover { color: var(--hover-color); transform: translateY(-3px); }
        .brand-name { color: #fff; letter-spacing: 0.5em; text-transform: uppercase; font-size: 0.7rem; margin-top: 25px; opacity: 0.4; z-index: 2; }
    </style>
</head>
<body>
    <div class="background"></div>
    <div class="status-container"><div class="status-msg" id="loginMsg"></div></div>
    <img class="me" src="https://i.postimg.cc/t4Q3L0wt/logo.png" alt="Clyde's Logo" />
    <div class="social">
        <a href="https://clydes.com.br/" target="_blank" title="Site Oficial"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="10"></circle><line x1="2" y1="12" x2="22" y2="12"></line><path d="M12 2a15.3 15.3 0 0 1 4 10 15.3 15.3 0 0 1-4 10 15.3 15.3 0 0 1-4-10 15.3 15.3 0 0 1 4-10z"></path></svg></a>
        <a href="https://www.instagram.com/clydesstudio/" target="_blank" title="Instagram"><svg viewBox="0 0 24 24"><rect x="2" y="2" width="20" height="20" rx="5" ry="5"></rect><path d="M16 11.37A4 4 0 1 1 12.63 8 4 4 0 0 1 16 11.37z"></path><line x1="17.5" y1="6.5" x2="17.51" y2="6.5"></line></svg></a>
    </div>
    <div class="brand-name">Clyde's Studio</div>
    <script>
        const text = "Login efetuado com sucesso";
        const container = document.getElementById('loginMsg');
        text.split('').forEach((char, i) => {
            const span = document.createElement('span');
            span.textContent = char === ' ' ? '\u00A0' : char;
            span.className = 'char';
            span.style.animationDelay = `${i * 0.05}s, ${1 + (i * 0.05)}s`;
            container.appendChild(span);
        });
        setTimeout(function(){ window.close(); }, 4000);
    </script>
</body>
</html>
)HTML");

    juce::String httpResponse = "HTTP/1.1 200 OK\r\n"
                                "Connection: close\r\n"
                                "Content-Type: text/html; charset=utf-8\r\n"
                                "Content-Length: " +
                                juce::String(htmlContent.getNumBytesAsUTF8()) +
                                "\r\n"
                                "\r\n" +
                                htmlContent;

    socket->write(httpResponse.toRawUTF8(), httpResponse.length());
    juce::Thread::sleep(500);
    socket->close();
  }

  void sendErrorHtml(juce::StreamingSocket *socket, juce::String apiUrl) {
    // AVISO: Usamos entidades HTML (&atilde;, &ccedil;, etc) para evitar erros
    // de encoding (losangos pretos) que quebram o javascript e impedem o título
    // de aparecer.
    juce::String htmlContent = juce::String::fromUTF8(R"HTML(
<!DOCTYPE html>
<html lang="pt-br">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
<link rel="icon" type="image/png" href="https://i.postimg.cc/t4Q3L0wt/logo.png">
    <title>Ops! - CLYDES STUDIO</title>
    <style>
        :root {
            --text-color: #ffffff;
            --secondary-text: rgba(255, 255, 255, 0.6);
            --transition-smooth: cubic-bezier(0.165, 0.84, 0.44, 1);
        }

        * { margin: 0; padding: 0; box-sizing: border-box; }

        body {
            background-color: #000;
            display: flex;
            flex-direction: column;
            justify-content: center;
            align-items: center;
            min-height: 100vh;
            overflow: hidden;
            font-family: -apple-system, BlinkMacSystemFont, "Inter", "Segoe UI", Roboto, sans-serif;
            position: relative;
            color: var(--text-color);
        }

        .background {
            position: fixed; top: 0; left: 0; width: 100%; height: 100%;
            background-image: url('https://i.postimg.cc/Y9y9PmKj/design.png');
            background-size: cover; background-position: center;
            filter: blur(15px) brightness(0.4); z-index: -1; transform: scale(1.1);
        }

        .content-wrapper {
            display: flex; flex-direction: column; align-items: center;
            text-align: center; padding: 20px; z-index: 10; width: 100%; max-width: 500px;
        }

        .status-container { margin-bottom: 40px; }

        /* Garante que o container tenha altura mesmo antes do JS rodar */
        .status-msg {
            display: flex; justify-content: center; flex-wrap: wrap; gap: 2px;
            font-size: 1.2rem; font-weight: 300; letter-spacing: 0.3em;
            text-transform: uppercase; margin-bottom: 24px; min-height: 30px;
        }

        .char {
            display: inline-block; opacity: 0;
            animation: waveIn 0.8s var(--transition-smooth) forwards, blinkPulse 3s infinite ease-in-out;
        }

        @keyframes waveIn {
            0% { opacity: 0; transform: translateY(20px) scale(0.9); filter: blur(5px); }
            100% { opacity: 1; transform: translateY(0) scale(1); filter: blur(0px); }
        }

        @keyframes blinkPulse { 0%, 100% { opacity: 0.5; } 50% { opacity: 1; } }

        .instruction {
            color: var(--secondary-text); font-size: 0.9rem; line-height: 1.8;
            font-weight: 300; max-width: 320px; margin: 0 auto;
            animation: fadeIn 1.5s ease-out 0.5s forwards; opacity: 0;
        }

        .logo-img {
            width: 140px; height: auto; margin-bottom: 40px;
            filter: drop-shadow(0 0 20px rgba(0, 0, 0, 0.5));
            transition: transform 0.6s var(--transition-smooth);
            animation: fadeIn 1.2s ease-out forwards;
        }
        .logo-img:hover { transform: scale(1.05); }

        .retry-btn {
            display: inline-block;
            background: rgba(255, 255, 255, 0.1);
            backdrop-filter: blur(5px); -webkit-backdrop-filter: blur(5px);
            border: 1px solid rgba(255, 255, 255, 0.2);
            color: #fff; padding: 14px 40px;
            text-transform: uppercase; letter-spacing: 0.25em;
            font-size: 0.75rem; font-weight: 500; cursor: pointer;
            transition: all 0.4s var(--transition-smooth); text-decoration: none;
            border-radius: 4px; margin-top: 30px;
            animation: fadeIn 1.5s ease-out 0.8s forwards; opacity: 0;
        }
        .retry-btn:hover {
            background: #fff; color: #000; transform: translateY(-3px);
            box-shadow: 0 10px 20px rgba(0,0,0,0.3);
        }

        .social-links {
            display: flex; gap: 2.5rem; margin-top: 40px;
            animation: fadeIn 1.5s ease-out 1.2s forwards; opacity: 0;
        }
        .social-links svg {
            width: 22px; height: 22px; fill: none; stroke: currentColor;
            stroke-width: 1.5; transition: opacity 0.3s ease, transform 0.3s ease;
        }
        .social-links a:hover svg { transform: translateY(-3px); opacity: 0.7; }
        .social-links a { color: inherit; text-decoration: none; }

        .brand-footer {
            position: absolute; bottom: 40px; font-size: 0.65rem;
            letter-spacing: 0.6em; text-transform: uppercase;
            color: rgba(255, 255, 255, 0.3); font-weight: 400;
        }

        @keyframes fadeIn { from { opacity: 0; transform: translateY(10px); } to { opacity: 1; transform: translateY(0); } }
        
        @media (max-height: 700px) {
            .logo-img { width: 100px; margin-bottom: 20px; }
            .brand-footer { bottom: 20px; }
            .content-wrapper { padding-top: 40px; }
        }
    </style>
</head>
<body>

<div class="background"></div>

<div class="content-wrapper">
    <img class="logo-img" src="https://i.postimg.cc/t4Q3L0wt/logo.png" alt="Clyde's Logo" />

    <div class="status-container">
        <!-- O JS preenche o texto aqui -->
        <div class="status-msg" id="loginMsg"></div>
        
        <!-- TEXTO CORRIGIDO COM ENTIDADES HTML PARA EVITAR BUGS DE ENCODING -->
        <div class="instruction">
            Parece que a autentica&ccedil;&atilde;o foi cancelada. <br>
            Ocorreu algum problema t&eacute;cnico ou a sess&atilde;o expirou?
        </div>
        
        <a href="#" class="retry-btn" onclick="handleRetry(event)">Tentar novamente</a>
    </div>

    <div class="social-links">
        <a href="https://clydes.com.br/" target="_blank"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="10"></circle><line x1="2" y1="12" x2="22" y2="12"></line><path d="M12 2a15.3 15.3 0 0 1 4 10 15.3 15.3 0 0 1-4 10 15.3 15.3 0 0 1-4-10 15.3 15.3 0 0 1 4-10z"></path></svg></a>
        <a href="https://www.instagram.com/clydesstudio/" target="_blank"><svg viewBox="0 0 24 24"><rect x="2" y="2" width="20" height="20" rx="5" ry="5"></rect><path d="M16 11.37A4 4 0 1 1 12.63 8 4 4 0 0 1 16 11.37z"></path><line x1="17.5" y1="6.5" x2="17.51" y2="6.5"></line></svg></a>
    </div>
</div>

<div class="brand-footer">Clyde's Studio</div>

<script>
    const text = "ACESSO INTERROMPIDO";
    const container = document.getElementById('loginMsg');
    
    if (container) {
        text.split('').forEach((char, i) => {
            const span = document.createElement('span');
            span.textContent = char === ' ' ? '\u00A0' : char;
            span.className = 'char';
            span.style.animationDelay = `${i * 0.05}s, ${1 + (i * 0.05)}s`;
            container.appendChild(span);
        });
    }

    const apiUrl = "{{RETRY_URL}}";

    function handleRetry(e) {
        e.preventDefault();
        const btn = e.target;
        btn.style.opacity = "0.5";
        btn.innerText = "Carregando...";
        
        fetch(apiUrl)
            .then(response => response.json())
            .then(data => {
                if (data.url) window.location.href = data.url;
                else { btn.innerText = "Erro Link"; btn.style.opacity = "1"; }
            })
            .catch(err => { 
                console.error(err); 
                btn.innerText = "Erro Rede"; btn.style.opacity = "1"; 
            });
    }
</script>

</body>
</html>
)HTML");

    htmlContent = htmlContent.replace("{{RETRY_URL}}", apiUrl);

    juce::String httpResponse = "HTTP/1.1 200 OK\r\n"
                                "Connection: close\r\n"
                                "Content-Type: text/html; charset=utf-8\r\n"
                                "Content-Length: " +
                                juce::String(htmlContent.getNumBytesAsUTF8()) +
                                "\r\n"
                                "\r\n" +
                                htmlContent;

    socket->write(httpResponse.toRawUTF8(), httpResponse.length());
    juce::Thread::sleep(500);
    socket->close();
  }

  juce::StreamingSocket serverSocket;
  int boundPort = 0;
  std::function<void(juce::String)> callback;
  std::function<void(juce::String)> errorCallback;
};

// ==================== LOOK AND FEEL PARA LOGIN ====================
class LoginLookAndFeel : public juce::LookAndFeel_V4 {
public:
  LoginLookAndFeel() {
    setColour(juce::TextEditor::textColourId, juce::Colours::white);
    setColour(juce::TextEditor::focusedOutlineColourId,
              juce::Colours::white.withAlpha(0.12f));
    setColour(juce::TextEditor::outlineColourId,
              juce::Colours::transparentBlack);
    // Cursor (Caret) Branco - Usando ID numérico direto para evitar erros de
    // membro
    setColour(juce::CaretComponent::caretColourId, juce::Colours::white.withAlpha(0.7f));
  }

  void drawTextEditorOutline(juce::Graphics &g, int width, int height,
                             juce::TextEditor &ed) override {}

  void fillTextEditorBackground(juce::Graphics &g, int width, int height,
                                juce::TextEditor &ed) override {
    if (ed.hasKeyboardFocus(true)) {
      g.setColour(juce::Colours::black.withAlpha(0.25f));
      g.fillRoundedRectangle(0.0f, 0.0f, (float)width, (float)height, 14.0f);
    }
  }

  void drawButtonBackground(juce::Graphics &g, juce::Button &button,
                            const juce::Colour &backgroundColour,
                            bool isMouseOverButton,
                            bool isButtonDown) override {
    auto bounds = button.getLocalBounds().toFloat();
    auto cornerSize = 14.0f;
    if (isButtonDown || isMouseOverButton) {
      g.setColour(juce::Colours::black.withAlpha(isButtonDown ? 0.4f : 0.2f));
    } else {
      g.setColour(backgroundColour);
    }
    g.fillRoundedRectangle(bounds, cornerSize);
  }

  void drawButtonText(juce::Graphics &g, juce::TextButton &button,
                      bool isMouseOverButton, bool isButtonDown) override {
    g.setFont(getTextButtonFont(button, (float)button.getHeight() *
                                            0.55f)); // Reduzido de 0.65f
    g.setColour(juce::Colours::white.withAlpha(isButtonDown ? 0.7f : 0.9f));
    // Ajuste "suave" para subir o texto (-2px em vez de -5px)
    g.drawText(button.getButtonText(),
               button.getLocalBounds().translated(0, -2),
               juce::Justification::centred);
  }

  void drawTickBox(juce::Graphics &g, juce::Component &component, float x,
                   float y, float w, float h, bool ticked, bool isEnabled,
                   bool isMouseOverButton, bool isButtonDown) override {
    // Alinhamento do checkbox com o fundo
    auto boxRect =
        juce::Rectangle<float>(x + 2.0f, y - 4.0f, w, h).reduced(2.0f);

    if (isButtonDown || isMouseOverButton) {
      g.setColour(juce::Colours::black.withAlpha(isButtonDown ? 0.4f : 0.2f));
      g.fillRoundedRectangle(boxRect, 4.0f);
    }

    if (ticked) {
      g.setColour(juce::Colours::white);
      juce::Path tickPath;
      // Desenha o "tick" manualmente para garantir que apareça
      auto r = boxRect.reduced(3.0f);
      tickPath.startNewSubPath(r.getX(), r.getCentreY());
      tickPath.lineTo(r.getX() + r.getWidth() * 0.4f, r.getBottom());
      tickPath.lineTo(r.getRight(), r.getY());

      g.strokePath(tickPath, juce::PathStrokeType(1.5f));
    }
  }

private:
  void drawEmbossedText(juce::Graphics &g, const juce::String &text,
                        const juce::Rectangle<float> &area,
                        juce::Justification just, bool isPressed,
                        bool isPlaceholder = false) {
    if (text.isEmpty())
      return;
    g.setColour(juce::Colours::white.withAlpha(
        isPlaceholder ? 0.4f : (isPressed ? 0.6f : 0.85f)));
    g.drawText(text, area, just);
  }
};

// ==============================================================================
// CLASSE PRINCIPAL DO EDITOR
// ==============================================================================
class KitSyncAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    public juce::DragAndDropContainer {
public:
  KitSyncAudioProcessorEditor(KitSyncAudioProcessor &);
  ~KitSyncAudioProcessorEditor() override;

  void paint(juce::Graphics &) override;
  void resized() override;

private:
  void showLoginScreen();
  void showMainInterface();
  void handleLogin();
  void handleGoogleLogin();
  void drawStyledBox(juce::Graphics &g, int x, int y, int w, int h);

  KitSyncAudioProcessor &audioProcessor;
  bool isLoggedIn = false;

  // Componentes de Login
  juce::Label loginTitleLabel;
  juce::TextEditor emailEditor;
  juce::TextEditor passwordEditor;
  juce::ToggleButton rememberMeToggle;
  juce::TextButton loginButton;
  juce::TextButton googleButton;
  juce::Label statusLabel;

  std::unique_ptr<LocalAuthServer> authServer;
  std::unique_ptr<MainComponent> mainComponent;
  LoginLookAndFeel loginLookAndFeel;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KitSyncAudioProcessorEditor)
};

//* --- END OF FILE PluginEditor.h --- *//