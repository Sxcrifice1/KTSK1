/*
  ==============================================================================

    AssetsHelper.h
    Helper to find the assets folder relative to the executable/plugin bundle.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

class AssetsHelper {
public:
  static juce::File findAssetsDirectory() {
    auto exe =
        juce::File::getSpecialLocation(juce::File::currentExecutableFile);

    // Lista de lugares para procurar a pasta "assets"
    juce::File searchPaths[] = {
        exe.getParentDirectory(), // 1. Ao lado do .exe ou .dll
                                  // (.vst3/Contents/x86-win/)
        exe.getParentDirectory()
            .getParentDirectory(), // 2. Pasta Contents (.vst3/Contents/)
        exe.getParentDirectory()
            .getParentDirectory()
            .getParentDirectory(), // 3. Raiz do Bundle (.vst3/) ou pasta do App
        juce::File("C:/Users/User/Desktop/KTSK1/Source") // 4. Fallback Dev
    };

    for (auto &dir : searchPaths) {
      auto assets = dir.getChildFile("assets");
      if (assets.isDirectory()) {
        return assets;
      }
    }

    // Se não achou em lugar nenhum, retorna o fallback padrão
    return searchPaths[3].getChildFile("assets");
  }
};
