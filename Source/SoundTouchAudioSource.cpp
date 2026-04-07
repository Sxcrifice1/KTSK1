/* --- SoundTouchAudioSource.cpp --- */
#include "SoundTouchAudioSource.h"
#include <vector>

SoundTouchAudioSource::SoundTouchAudioSource(
    juce::PositionableAudioSource *source, bool deleteSourceWhenDeleted)
    : inputSource(source, deleteSourceWhenDeleted) {
  soundTouch.setSampleRate(44100);
  soundTouch.setChannels(2);
  soundTouch.setTempo(1.0);
  soundTouch.setPitch(1.0);
  soundTouch.setRate(1.0);

  soundTouch.setSetting(SETTING_USE_QUICKSEEK, 0);
  soundTouch.setSetting(SETTING_USE_AA_FILTER, 1);
  soundTouch.setSetting(SETTING_SEQUENCE_MS, 40);
  soundTouch.setSetting(SETTING_SEEKWINDOW_MS, 15);
  soundTouch.setSetting(SETTING_OVERLAP_MS, 8);
}

// Variables for looping
juce::Atomic<int> isLoopingAtomic{0}; // 0 = false, 1 = true
double loopStartSeconds = 0.0;
double loopEndSeconds = 0.0;

SoundTouchAudioSource::~SoundTouchAudioSource() {}

void SoundTouchAudioSource::setSource(
    juce::PositionableAudioSource *newSource) {
  // Protege a troca de fonte
  juce::ScopedLock sl(lock);
  inputSource.set(newSource, false);
  soundTouch.clear();
}

void SoundTouchAudioSource::prepareToPlay(int samplesPerBlockExpected,
                                          double sampleRate) {
  juce::ScopedLock sl(lock); // Protege a inicialização

  currentSampleRate = sampleRate;
  soundTouch.setSampleRate((unsigned int)sampleRate);

  if (inputSource)
    inputSource->prepareToPlay(samplesPerBlockExpected, sampleRate);

  inputBuffer.setSize(2, samplesPerBlockExpected * 4);
  soundTouch.clear();
}

void SoundTouchAudioSource::releaseResources() {
  juce::ScopedLock sl(lock);
  if (inputSource)
    inputSource->releaseResources();
}

// Protege os setters para não colidir com o áudio tocando
void SoundTouchAudioSource::setTempo(double newTempo) {
  juce::ScopedLock sl(lock);
  if (currentTempo != newTempo) {
    currentTempo = newTempo;
    soundTouch.setTempo(newTempo);
  }
}

void SoundTouchAudioSource::setPitch(double newPitch) {
  juce::ScopedLock sl(lock);
  if (currentPitch != newPitch) {
    currentPitch = newPitch;
    soundTouch.setPitch(newPitch);
  }
}

void SoundTouchAudioSource::setRate(double newRate) {
  juce::ScopedLock sl(lock);
  if (currentRate != newRate) {
    currentRate = newRate;
    soundTouch.setRate(newRate);
  }
}

void SoundTouchAudioSource::setLooping(bool shouldLoop) {
  isLoopingAtomic.set(shouldLoop ? 1 : 0);
}

void SoundTouchAudioSource::setLoopPoints(double start, double end) {
  juce::ScopedLock sl(lock);
  loopStartSeconds = start;
  loopEndSeconds = end;
}

void SoundTouchAudioSource::getNextAudioBlock(
    const juce::AudioSourceChannelInfo &bufferToFill) {
  // AQUI É O PULO DO GATO:
  // Enquanto o áudio está sendo processado, ninguém pode mudar a velocidade.
  juce::ScopedLock sl(lock);

  if (inputSource == nullptr) {
    bufferToFill.clearActiveBufferRegion();
    return;
  }

  int numSamplesWanted = bufferToFill.numSamples;
  int samplesWritten = 0;
  int numChannels = bufferToFill.buffer->getNumChannels();

  // Atualiza canais se mudou
  soundTouch.setChannels(numChannels);

  while (samplesWritten < numSamplesWanted) {
    // 1. PEGAR DO SOUNDTOUCH (OUTPUT)
    int samplesNeeded = numSamplesWanted - samplesWritten;
    std::vector<float> outputInterleaved(samplesNeeded * numChannels);

    int samplesReceived =
        soundTouch.receiveSamples(outputInterleaved.data(), samplesNeeded);

    if (samplesReceived > 0) {
      for (int ch = 0; ch < numChannels; ++ch) {
        auto *dest = bufferToFill.buffer->getWritePointer(
            ch, bufferToFill.startSample + samplesWritten);
        for (int i = 0; i < samplesReceived; ++i) {
          dest[i] = outputInterleaved[i * numChannels + ch];
        }
      }
      samplesWritten += samplesReceived;
    }

    if (samplesWritten >= numSamplesWanted)
      break;

    // 2. ALIMENTAR O SOUNDTOUCH (INPUT)
    int samplesToRead =
        512; // Blocos menores para evitar travar a thread por muito tempo

    // --- LOOPING LOGIC ---
    bool looping = (isLoopingAtomic.get() == 1);
    if (looping && inputSource) {
      juce::int64 currentPos = inputSource->getNextReadPosition();
      juce::int64 loopStartSample =
          (juce::int64)(loopStartSeconds * currentSampleRate);
      juce::int64 loopEndSample =
          (juce::int64)(loopEndSeconds * currentSampleRate);

      if (loopEndSample > loopStartSample) {
        // If we passed the end, jump back
        if (currentPos >= loopEndSample) {
          inputSource->setNextReadPosition(loopStartSample);
          currentPos = loopStartSample;
        }

        // Cap read amount to not cross the loop end
        juce::int64 available = loopEndSample - currentPos;
        if (available < samplesToRead) {
          samplesToRead = (int)available;
        }

        if (samplesToRead <= 0) {
          inputSource->setNextReadPosition(loopStartSample);
          continue; // Loop again to read from start
        }
      }
    }
    // ---------------------

    inputBuffer.setSize(std::max(1, numChannels), samplesToRead, false, false,
                        true);
    inputBuffer.clear();

    juce::AudioSourceChannelInfo tempInfo(&inputBuffer, 0, samplesToRead);
    inputSource->getNextAudioBlock(tempInfo);

    std::vector<float> inputInterleaved(samplesToRead * numChannels);

    for (int ch = 0; ch < numChannels; ++ch) {
      auto *src = inputBuffer.getReadPointer(ch);
      for (int i = 0; i < samplesToRead; ++i) {
        inputInterleaved[i * numChannels + ch] = src[i];
      }
    }

    soundTouch.putSamples(inputInterleaved.data(), samplesToRead);
  }
}