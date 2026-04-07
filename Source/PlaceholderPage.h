#pragma once
#include <JuceHeader.h>

class PlaceholderPage : public juce::Component
{
public:
    PlaceholderPage(const juce::String& pageName, const juce::Colour& pageColor = juce::Colour(0xff6b4d8a))
        : message(pageName), color(pageColor)
    {
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds();
        
        // Fundo base
        g.fillAll(juce::Colour(0xff161b22));
        
        // Painel central com estilo de "pasta"
        auto panel = bounds.reduced(40);
        
        // Sombra suave
        juce::DropShadow shadow(juce::Colours::black.withAlpha(0.5f), 20, juce::Point<int>(0, 5));
        shadow.drawForRectangle(g, panel);
        
        // Cor da pasta/painel
        g.setColour(color);
        g.fillRoundedRectangle(panel.toFloat(), 12.0f);
        
        // Borda escura
        g.setColour(juce::Colours::black.withAlpha(0.3f));
        g.drawRoundedRectangle(panel.toFloat(), 12.0f, 2.0f);
        
        // "Aba" superior da pasta
        auto tabArea = panel.removeFromTop(40);
        g.setColour(color.brighter(0.2f));
        juce::Path tabPath;
        tabPath.addRoundedRectangle(tabArea.toFloat(), 12.0f, 12.0f);
        // Replace the problematic line with the following corrected code:
        tabPath.addRoundedRectangle(tabArea.toFloat(), 12.0f, 12.0f);
        g.fillPath(tabPath);
        
        // Linha divisória
        g.setColour(juce::Colours::black.withAlpha(0.2f));
        g.drawHorizontalLine(tabArea.getBottom(), 
                            tabArea.getX() + 12.0f, 
                            tabArea.getRight() - 12.0f);
        
        // Texto principal
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(28.0f, juce::Font::bold));
        
        auto textLines = juce::StringArray::fromLines(message);
        auto textArea = panel.withTrimmedTop(60);
        
        int y = textArea.getY();
        for (const auto& line : textLines)
        {
            g.drawText(line, textArea.getX(), y, textArea.getWidth(), 40,
                      juce::Justification::centred);
            y += 50;
        }
        
        // Detalhe decorativo (linhas horizontais sutis)
        g.setColour(juce::Colours::white.withAlpha(0.1f));
        for (int i = 0; i < 3; ++i)
        {
            int lineY = bounds.getBottom() - 60 + (i * 15);
            g.drawHorizontalLine(lineY, bounds.getX() + 100, bounds.getRight() - 100);
        }
    }

private:
    juce::String message;
    juce::Colour color;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaceholderPage)
};