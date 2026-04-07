/* --- START OF FILE ProfileComponent.h --- */

#pragma once
#include "AssetsHelper.h"
#include "CloudflareAPI.h"
#include "FlatButtonLookAndFeel.h"
#include <JuceHeader.h>


// "TradeComponent.h" não é mais necessário aqui para o botão

class ProfileComponent : public juce::Component, public juce::Thread {
public:
  std::function<void()> onLogout;

  ProfileComponent(const CloudflareAPI::UserInfo &userInfoToCopy)
      : Thread("ImageLoader"), userInfo(userInfoToCopy) {
    // 1. Botão Logout
    logoutButton.setButtonText("Sair da Conta");
    logoutButton.setColour(juce::TextButton::buttonColourId,
                           juce::Colours::transparentBlack);
    logoutButton.setColour(juce::TextButton::textColourOffId,
                           juce::Colour(0xffff5c5c));
    logoutButton.setColour(juce::TextButton::textColourOnId,
                           juce::Colours::white);
    logoutButton.setColour(juce::TextButton::buttonOnColourId,
                           juce::Colour(0x22ff5c5c));
    logoutButton.getProperties().set("cornerRadius", 12.0f);
    logoutButton.setLookAndFeel(&lf);
    logoutButton.onClick = [this] {
      if (onLogout)
        onLogout();
    };
    addAndMakeVisible(logoutButton);

    // 2. Botão Plano
    juce::String planName =
        userInfo.planName.isEmpty() ? userInfo.planId : userInfo.planName;
    if (planName.isNotEmpty())
      planName = planName.substring(0, 1).toUpperCase() + planName.substring(1);

    planButton.setButtonText("Plano: " + planName + "\nver mais");
    planButton.setTooltip("Clique para gerenciar seu plano");
    planButton.setColour(juce::TextButton::buttonColourId,
                         juce::Colours::transparentBlack);
    planButton.setColour(juce::TextButton::textColourOffId,
                         juce::Colour(0xffadb5bd));
    planButton.setColour(juce::TextButton::buttonOnColourId,
                         juce::Colour(0x40adb5bd));
    planButton.onClick = [] {
      juce::URL("https://clydes.com.br/plugins?plans=true")
          .launchInDefaultBrowser();
    };
    planButton.getProperties().set("cornerRadius", 12.0f);
    planButton.setLookAndFeel(&lf);
    addAndMakeVisible(planButton);

    // 3. Imagem Fundo
    // Dynamic loading
    juce::File assetsDir = AssetsHelper::findAssetsDirectory();
    bgImage = juce::ImageCache::getFromFile(
        assetsDir.getChildFile("Prancheta 5.png"));

    if (userInfo.photoURL.isNotEmpty())
      startThread();
  }

  ~ProfileComponent() override {
    logoutButton.setLookAndFeel(nullptr);
    planButton.setLookAndFeel(nullptr);
    signalThreadShouldExit();
    stopThread(3000);
  }

  void updateStorageInfo(float usedGB, float limitGB) {
    if (std::abs(userInfo.storageUsedGB - usedGB) > 0.0001f ||
        std::abs(userInfo.storageLimitGB - limitGB) > 0.0001f) {
      userInfo.storageUsedGB = usedGB;
      userInfo.storageLimitGB = limitGB;
      juce::MessageManager::callAsync([this]() { repaint(); });
    }
  }

  void run() override {
    juce::URL url(userInfo.photoURL);
    auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(10000)
            .withNumRedirectsToFollow(5)
            .withHttpRequestCmd("GET");
    std::unique_ptr<juce::InputStream> stream(url.createInputStream(options));
    if (stream) {
      juce::MemoryBlock mb;
      stream->readIntoMemoryBlock(mb);
      if (mb.getSize() > 0) {
        // The original instruction snippet was syntactically incorrect and
        // seemed to be trying to load bgImage instead of userAvatar.
        // Assuming the intent was to load userAvatar from the stream,
        // this block is kept as it was, as there's no BinaryData usage here.
        // If the intent was to load userAvatar from a local file,
        // the instruction would need to be more specific.
        auto image =
            juce::ImageFileFormat::loadFrom(mb.getData(), mb.getSize());
        if (image.isValid()) {
          juce::MessageManager::callAsync([this, image] {
            userAvatar = image;
            repaint();
          });
        }
      }
    }
  }

  void paint(juce::Graphics &g) override {
    auto bounds = getLocalBounds();
    if (bgImage.isValid())
      g.drawImage(bgImage, bounds.toFloat(),
                  juce::RectanglePlacement::stretchToFit);
    else
      g.fillAll(juce::Colour(0xff0d1117));

    auto profileCard = bounds.reduced(40).removeFromTop(400);

    // Background card removed as requested
    // g.setColour(juce::Colour(0xB3161b22));
    // g.fillRoundedRectangle(profileCard.toFloat(), 12.0f);
    // g.setColour(juce::Colour::fromRGBA(255, 255, 255, 20));
    // g.drawRoundedRectangle(profileCard.toFloat().reduced(0.5f), 12.0f, 1.0f);

    auto cardContent = profileCard.reduced(30);
    auto avatarBounds = cardContent.removeFromTop(100)
                            .withTrimmedLeft(cardContent.getWidth() / 2 - 50)
                            .removeFromLeft(100);

    if (userAvatar.isValid()) {
      g.saveState();
      juce::Path clipPath;
      clipPath.addEllipse(avatarBounds.toFloat());
      g.reduceClipRegion(clipPath);
      g.drawImage(userAvatar, avatarBounds.toFloat(),
                  juce::RectanglePlacement::stretchToFit);
      g.restoreState();
      g.setColour(juce::Colour(0xff5c6b7f));
      g.drawEllipse(avatarBounds.toFloat(), 2.0f);
    } else {
      g.setColour(juce::Colour(0xff5c6b7f));
      g.fillEllipse(avatarBounds.toFloat());
      g.setColour(juce::Colours::white);
      g.setFont(juce::Font(48.0f).withStyle(juce::Font::bold));
      g.drawText(userInfo.displayName.substring(0, 1).toUpperCase(),
                 avatarBounds, juce::Justification::centred);
    }

    cardContent.removeFromTop(20);
    g.setFont(juce::Font(24.0f).withStyle(juce::Font::bold));
    g.setColour(juce::Colour(0xfff0f6fc));
    g.drawText(userInfo.displayName, cardContent.removeFromTop(12),
               juce::Justification::centred);

    cardContent.removeFromTop(5);
    g.setFont(juce::Font(14.0f));
    g.setColour(juce::Colour(0xff8b949e));
    g.drawText(userInfo.email, cardContent.removeFromTop(20),
               juce::Justification::centred);

    cardContent.removeFromTop(30);

    auto storageArea = cardContent.removeFromTop(80);
    g.setFont(juce::Font(14.0f).withStyle(juce::Font::bold));
    g.setColour(juce::Colour(0xffc9d1d9));
    g.drawText("Armazenamento", storageArea.removeFromTop(24),
               juce::Justification::centred);

    storageArea.removeFromTop(1); // Move bar down 1px
    auto progressBar = storageArea.removeFromTop(12).reduced(40, 0);
    g.setColour(juce::Colours::black.withAlpha(0.2f));
    g.fillRoundedRectangle(progressBar.toFloat(), 6.0f);

    float usagePercent =
        (userInfo.storageLimitGB > 0)
            ? (userInfo.storageUsedGB / userInfo.storageLimitGB)
            : 0.0f;
    if (usagePercent > 1.0f)
      usagePercent = 1.0f;
    if (progressBar.getWidth() * usagePercent > 0) {
      g.setColour(juce::Colours::white.withAlpha(0.5f));
      g.fillRoundedRectangle(progressBar.getX(), progressBar.getY(),
                             progressBar.getWidth() * usagePercent,
                             progressBar.getHeight(), 6.0f);
    }

    g.setFont(juce::Font(13.0f));
    g.setColour(juce::Colour(0xff8b949e));
    g.drawText(juce::String(userInfo.storageUsedGB, 2) + " GB / " +
                   juce::String(userInfo.storageLimitGB, 0) + " GB",
               storageArea.removeFromTop(30), juce::Justification::centred);
  }

  void resized() override {
    auto bounds = getLocalBounds();
    auto profileCard = bounds.reduced(40).removeFromTop(400);

    // === BOTÃO SAIR ===
    int logoutWidth = 150;
    int logoutHeight = 45;
    int logoutX = profileCard.getCentreX() - (logoutWidth / 2);
    int logoutY = profileCard.getBottom() - 36;

    logoutButton.setBounds(logoutX, logoutY, logoutWidth, logoutHeight);

    // === BOTÃO PLANO ===
    int planY = profileCard.getY() + 295;
    int buttonWidth = 194;
    int buttonHeight = 45;
    int buttonX = profileCard.getCentreX() - (buttonWidth / 2);

    planButton.setBounds(buttonX, planY, buttonWidth, buttonHeight);
  }

private:
  CloudflareAPI::UserInfo userInfo;
  juce::TextButton logoutButton;
  juce::TextButton planButton;
  FlatButtonLookAndFeel lf;
  // Toggle de segurança REMOVIDO daqui
  juce::Image userAvatar;
  juce::Image bgImage;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProfileComponent)
};

/* --- END OF FILE ProfileComponent.h --- */