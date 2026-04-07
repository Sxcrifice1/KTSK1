/* --- START OF FILE WaveformDisplay.h --- */

#pragma once
#include <JuceHeader.h>

class WaveformDisplay : public juce::Component,
    private juce::ChangeListener
{
public:
    WaveformDisplay();
    ~WaveformDisplay() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    // Carrega um arquivo de áudio para exibir a waveform
    void loadAudioFile(const juce::File& file);

    // Limpa a waveform
    void clear();

    // Define se está tocando (para feedback visual)
    void setPlaying(bool isPlaying);

    // Define a posição de reprodução (0.0 a 1.0)
    void setPlaybackPosition(double position);

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    // Helper para desenhar o Grid de fundo (Estilo Main Screen)
    void drawGrid(juce::Graphics& g);

    juce::AudioFormatManager formatManager;
    juce::AudioThumbnailCache thumbnailCache;
    juce::AudioThumbnail thumbnail;

    bool isLoaded = false;
    bool isPlaying = false;
    double playbackPosition = 0.0;

    // Cores do Tema (Atualizadas para Cyan/Dark)
    juce::Colour waveformColour;
    juce::Colour playedWaveformColour;
    juce::Colour backgroundColour;
    juce::Colour gridColour;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveformDisplay)
};

/* --- END OF FILE WaveformDisplay.h --- */