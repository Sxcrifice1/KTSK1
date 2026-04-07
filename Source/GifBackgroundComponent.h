/* --- START OF FILE GifBackgroundComponent.h --- */

#pragma once
#include <JuceHeader.h>

class GifBackgroundComponent : public juce::Component
{
public:
    GifBackgroundComponent()
    {
        // Tenta carregar do caminho local especificado
        juce::File localFile("C:\\Users\\User\\Desktop\\KTSK1\\Source\\assets\\giphy.gif");

        if (localFile.existsAsFile())
        {
            // Carrega a imagem
            juce::Image rawImage = juce::ImageFileFormat::loadFrom(localFile);

            if (rawImage.isValid())
            {
                processImage(rawImage);
            }
        }
    }

    void paint(juce::Graphics& g) override
    {
        // Fundo base escuro para garantir que não fique transparente demais
        g.fillAll(juce::Colour(0xff0d1117));

        if (bgImage.isValid())
        {
            // Desenha a imagem esticada para cobrir todo o fundo
            g.drawImage(bgImage, getLocalBounds().toFloat(),
                juce::RectanglePlacement::stretchToFit);
        }
    }

private:
    juce::Image bgImage;

    void processImage(const juce::Image& source)
    {
        // 1. Cria uma cópia para processar (Blur é destrutivo)
        bgImage = source.createCopy();

        // 2. Aplica Gaussian Blur (Desfoque)
        // Kernel 40 e Radius 15 cria um efeito de vidro bem difuso
        juce::ImageConvolutionKernel kernel(40);
        kernel.createGaussianBlur(15.0f);
        kernel.applyToImage(bgImage, source, source.getBounds());

        // 3. Aplica Opacidade (Escurecer/Alpha)
        // Convertemos para ARGB para manipular os pixels diretamente
        bgImage = bgImage.convertedToFormat(juce::Image::ARGB);

        juce::Image::BitmapData data(bgImage, juce::Image::BitmapData::readWrite);
        // Loop corrigido com namespace juce::
        for (int y = 0; y < data.height; ++y)
        {
            juce::uint8* p = data.getLinePointer(y);

            for (int x = 0; x < data.width; ++x)
            {
                int alphaIdx = juce::PixelARGB::indexA;

                // Cast explícito com juce::uint8
                p[alphaIdx] = (juce::uint8)((float)p[alphaIdx] * 0.2f);

                p += data.pixelStride;
            }
        }
    }
};
/* --- END OF FILE GifBackgroundComponent.h --- */