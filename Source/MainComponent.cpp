/* --- START OF FILE MainComponent.cpp --- */

#include "MainComponent.h"
#include "CloudAssetBrowser.h"
#include "PluginProcessor.h"
#include "ProfileComponent.h"
#include "TradeComponent.h"


// ==============================================================================
// CONSTRUTOR
// ==============================================================================
MainComponent::MainComponent(KitSyncAudioProcessor &p) : processor(p) {
  DBG("========== MAINCOMPONENT CONSTRUCTOR ==========");

  // Obtém o token de autenticação do processador
  juce::String token = processor.getAuthToken();

  // 1. Inicializa a aba de Kits (CloudAssetBrowser)
  // Esta aba gerencia a biblioteca pessoal e gera arquivos temporários para
  // drag&drop
  kitsPage = std::make_unique<CloudAssetBrowser>(
      processor.getAPI(), token, processor.getAudioDeviceManager());

  // 2. Inicializa a aba de Trocas (TradeComponent)
  // Esta aba contém a lógica de segurança (SecurityMonitor) e upload com cota
  tradePage = std::make_unique<TradeComponent>(
      processor.getAPI(), processor.getAudioDeviceManager(), token);

  // 3. Inicializa a aba de Perfil (ProfileComponent)
  // Exibe dados do usuário, plano e uso de armazenamento
  auto userInfo = processor.getUserInfo();
  profilePage = std::make_unique<ProfileComponent>(userInfo);

  // ==============================================================================
  // INTEGRAÇÃO ENTRE ABAS (CALLBACKS)
  // ==============================================================================

  // A. Integração Trade -> Kits
  // Quando uma troca é finalizada com sucesso, atualiza a lista de arquivos da
  // biblioteca (Kits)
  if (tradePage != nullptr) {
    tradePage->onTradeCompleted = [this]() {
      if (kitsPage != nullptr) {
        kitsPage->refreshLibrary();
      }
    };
    tradePage->onLibraryUpdated = [this]() {
        // Se upou arquivos na Troca, atualiza a lista da Biblioteca imediatamente
        if (kitsPage != nullptr) {
            kitsPage->refreshLibrary();
        }
        };
    // --------------------------------
  }

  // B. Integração Kits -> Perfil (Atualização de Cota em Tempo Real)
  // Quando arquivos são adicionados ou removidos na aba Kits, atualiza a barra
  // no Perfil
  if (kitsPage != nullptr && profilePage != nullptr) {
    kitsPage->onStorageUsageChanged = [this](float usedGB, float limitGB) {
      // Atualiza visualmente a barra de progresso no perfil
      profilePage->updateStorageInfo(usedGB, limitGB);

      // Também atualizamos o objeto userInfo no processador para manter
      // consistência
      auto currentInfo = processor.getUserInfo();
      currentInfo.storageUsedGB = usedGB;
      currentInfo.storageLimitGB = limitGB;
      processor.setUserInfo(currentInfo);
    };
  }

  // C. Logout
  // Quando o botão de sair é clicado no Perfil, notifica o Editor para trocar a
  // tela
  if (profilePage != nullptr) {
    profilePage->onLogout = [this]() {
      if (onLogoutRequest)
        onLogoutRequest();
    };
  }

  // ==============================================================================
  // NAVEGAÇÃO (SIDEBAR)
  // ==============================================================================

  // Configura o callback da Sidebar para trocar as abas
  modernSidebar.onNavigationChanged = [this](int tabIndex) {
    switchToTab(tabIndex);
  };

  // Configurações iniciais de layout
  setInterceptsMouseClicks(false, true); // Permite cliques nos filhos

  // Inicia na aba 0 (Kits/Biblioteca)
  switchToTab(0);

  // Adiciona a Sidebar como componente visível fixo
  addAndMakeVisible(&modernSidebar);

  DBG("[MAINCOMPONENT] MainComponent inicializado com sucesso");
}

// ==============================================================================
// DESTRUTOR
// ==============================================================================
MainComponent::~MainComponent() {
  DBG("[MAINCOMPONENT] Destrutor chamado. Desligando componentes...");

  // Remove todos os componentes da tela para evitar chamadas de pintura em
  // objetos destruídos
  removeAllChildren();

  // Reseta os ponteiros inteligentes na ordem inversa de dependência
  // (segurança)
  kitsPage.reset();
  tradePage.reset();
  profilePage.reset();

  // Limpa LookAndFeel se estiver aplicado globalmente
  setLookAndFeel(nullptr);

  DBG("[MAINCOMPONENT] Desligamento completo.");
}

// ==============================================================================
// MÉTODOS GRÁFICOS E DE LAYOUT
// ==============================================================================

void MainComponent::paint(juce::Graphics &g) {
  // Fundo geral da aplicação (TRANSPARENTE PARA PRANCHETA 2)
  // g.fillAll(juce::Colour(0xff0d1117));
  g.fillAll(juce::Colours::transparentBlack);
}

void MainComponent::resized() {
  auto bounds = getLocalBounds();

  // Se houver uma página ativa, ela ocupa todo o espaço
  // A Sidebar desenha sobre ela (overlay) ou empurra o conteúdo, dependendo do
  // design da ModernSidebar. Aqui assumimos que a página ocupa tudo e a sidebar
  // flutua ou ocupa a esquerda.
  if (currentPage != nullptr) {
    currentPage->setBounds(bounds);
  }

  // A sidebar geralmente gerencia seu próprio tamanho ou ocupa 100% da altura
  modernSidebar.setBounds(bounds);

  // Garante que a sidebar fique no topo da pilha Z para receber cliques
  modernSidebar.toFront(false);
}

// ==============================================================================
// LÓGICA DE TROCA DE ABAS
// ==============================================================================

void MainComponent::switchToTab(int tabIndex) {
  // 1. Remove a página atual da visualização
  if (currentPage != nullptr) {
    removeChildComponent(currentPage);
    currentPage->setVisible(false);
  }

  // 2. Determina qual página mostrar
  switch (tabIndex) {
  case 0: // Aba Kits
    currentPage = kitsPage.get();
    // Força um refresh visual se necessário
    if (kitsPage)
      kitsPage->resized();
    break;

  case 1: // Aba Trade
    currentPage = tradePage.get();
    break;

  case 2: // Aba Perfil
    currentPage = profilePage.get();
    break;

  default:
    currentPage = nullptr;
    break;
  }

  // 3. Adiciona e exibe a nova página
  if (currentPage != nullptr) {
    addAndMakeVisible(currentPage);
    currentPage->setVisible(true);

    // Envia para o fundo para que a Sidebar (que está no topo) não seja coberta
    currentPage->toBack();
  }

  // Garante a integridade da Sidebar
  modernSidebar.toFront(false);

  // Recalcula o layout
  resized();
  repaint();
}

/* --- END OF FILE MainComponent.cpp --- */