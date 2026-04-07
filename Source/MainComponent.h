/* --- START OF FILE MainComponent.h --- */

#pragma once
#include "ModernSidebarComponent.h"
#include <JuceHeader.h>


// Forward Declarations
class CloudAssetBrowser;
class ProfileComponent;
class TradeComponent;

// Forward declaration para evitar dependência circular
class KitSyncAudioProcessor;

class MainComponent : public juce::Component {
public:
  // Construtor recebe referência do processador para acesso à API e Tokens
  MainComponent(KitSyncAudioProcessor &p);
  ~MainComponent() override;

  void paint(juce::Graphics &g) override;
  void resized() override;

  // Callback para avisar o Editor (PluginEditor) que o usuário quer sair
  // Isso permite que o Editor troque a tela de volta para o Login
  std::function<void()> onLogoutRequest;

private:
  // Método interno para trocar o conteúdo visível
  void switchToTab(int tabIndex);

  // Referência ao processador de áudio
  KitSyncAudioProcessor &processor;

  // Componente de navegação lateral
  ModernSidebar modernSidebar;

  // Ponteiros para as páginas de conteúdo
  // Usamos unique_ptr para gerenciamento automático de memória
  std::unique_ptr<CloudAssetBrowser> kitsPage;
  std::unique_ptr<TradeComponent> tradePage;
  std::unique_ptr<ProfileComponent> profilePage;

  // Ponteiro auxiliar para a página atualmente visível (não é dono da memória)
  juce::Component *currentPage = nullptr;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

/* --- END OF FILE MainComponent.h --- */