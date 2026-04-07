/* --- START OF FILE WaveformDisplay.cpp --- */

#include "WaveformDisplay.h"

WaveformDisplay::WaveformDisplay()
    : thumbnailCache(5),
    thumbnail(512, formatManager, thumbnailCache)
{
    // Registra formatos de áudio suportados
    formatManager.registerBasicFormats();

    // Configuração de cores (Tema Cyberpunk/Dark Grid)
    backgroundColour = juce::Colour(0xff0d1117);
    waveformColour = juce::Colour(0xff00d9ff);       // Cyan Neon
    playedWaveformColour = juce::Colours::white;     // Branco para contraste
    gridColour = juce::Colours::white.withAlpha(0.04f);

    // Registra como listener para mudanças no thumbnail
    thumbnail.addChangeListener(this);
}

WaveformDisplay::~WaveformDisplay()
{
    thumbnail.removeChangeListener(this);
}

void WaveformDisplay::drawGrid(juce::Graphics& g)
{
    g.setColour(gridColour);

    // Linhas Verticais
    for (int x = 0; x < getWidth(); x += 25)
    {
        g.drawLine((float)x, 0.0f, (float)x, (float)getHeight(), 1.0f);
    }

    // Linhas Horizontais
    for (int y = 0; y < getHeight(); y += 25)
    {
        g.drawLine(0.0f, (float)y, (float)getWidth(), (float)y, 1.0f);
    }
}

void WaveformDisplay::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    // 1. Background
    g.fillAll(backgroundColour);

    // 2. Grid
    drawGrid(g);

    if (isLoaded && thumbnail.getTotalLength() > 0.0)
    {
        // Define área interna com margem
        auto waveformArea = bounds.reduced(2);

        // Desenha a parte não tocada (Cyan)
        g.setColour(waveformColour);
        auto playedWidth = static_cast<int>(waveformArea.getWidth() * playbackPosition);
        auto unplayedArea = waveformArea.withTrimmedLeft(playedWidth);

        if (unplayedArea.getWidth() > 0)
        {
            thumbnail.drawChannels(g, unplayedArea,
                playbackPosition * thumbnail.getTotalLength(),
                thumbnail.getTotalLength(),
                1.0f);
        }

        // Desenha a parte já tocada (Branco)
        if (playbackPosition > 0.0)
        {
            g.setColour(playedWaveformColour);
            auto playedArea = waveformArea.withWidth(playedWidth);

            thumbnail.drawChannels(g, playedArea,
                0.0,
                playbackPosition * thumbnail.getTotalLength(),
                1.0f);
        }

        // Linha vertical indicando posição atual (Playhead)
        if (isPlaying && playbackPosition > 0.0)
        {
            g.setColour(juce::Colours::white);
            int xPos = waveformArea.getX() + static_cast<int>(waveformArea.getWidth() * playbackPosition);
            g.drawLine(static_cast<float>(xPos), (float)waveformArea.getY(),
                static_cast<float>(xPos), (float)waveformArea.getBottom(),
                2.0f);

            // Efeito de brilho no playhead
            g.setColour(juce::Colour(0xff00d9ff).withAlpha(0.5f));
            g.drawLine(static_cast<float>(xPos), (float)waveformArea.getY(),
                static_cast<float>(xPos), (float)waveformArea.getBottom(),
                4.0f);
        }
    }
    else
    {
        // Mensagem quando não há arquivo carregado
        g.setColour(juce::Colour(0xff8b949e).withAlpha(0.5f));
        g.setFont(juce::Font(14.0f));
        g.drawText("Sem Audio", bounds, juce::Justification::centred);
    }

    // Borda do componente
    g.setColour(juce::Colour(0xff30363d));
    g.drawRoundedRectangle(bounds.toFloat(), 4.0f, 1.0f);
}

void WaveformDisplay::resized()
{
    repaint();
}

void WaveformDisplay::loadAudioFile(const juce::File& file)
{
    if (!file.existsAsFile())
    {
        DBG("[WAVEFORM] Arquivo não existe: " << file.getFullPathName());
        isLoaded = false;
        repaint();
        return;
    }

    thumbnail.clear();
    isLoaded = false;
    playbackPosition = 0.0;

    auto* reader = formatManager.createReaderFor(file);

    if (reader != nullptr)
    {
        thumbnail.setSource(new juce::FileInputSource(file));
        isLoaded = true;
        DBG("[WAVEFORM] Arquivo carregado: " << file.getFileName());
    }
    else
    {
        DBG("[WAVEFORM] Falha ao criar reader para: " << file.getFullPathName());
    }

    repaint();
}

void WaveformDisplay::clear()
{
    thumbnail.clear();
    isLoaded = false;
    playbackPosition = 0.0;
    repaint();
}

void WaveformDisplay::setPlaying(bool playing)
{
    isPlaying = playing;
    repaint();
}

void WaveformDisplay::setPlaybackPosition(double position)
{
    playbackPosition = juce::jlimit(0.0, 1.0, position);
    repaint();
}

void WaveformDisplay::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &thumbnail)
        repaint();
}

/* --- END OF FILE WaveformDisplay.cpp --- */