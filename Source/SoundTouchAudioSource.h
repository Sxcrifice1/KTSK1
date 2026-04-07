/* --- SoundTouchAudioSource.h --- */
#pragma once
#include "SoundTouch/SoundTouch.h"
#include <JuceHeader.h>


class SoundTouchAudioSource : public juce::AudioSource {
public:
  SoundTouchAudioSource(juce::PositionableAudioSource *source,
                        bool deleteSourceWhenDeleted = false);
  ~SoundTouchAudioSource() override;

  void setSource(juce::PositionableAudioSource *newSource);
  void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
  void releaseResources() override;
  void
  getNextAudioBlock(const juce::AudioSourceChannelInfo &bufferToFill) override;

  // --- Controles ---
  void setTempo(double newTempo);
  void setPitch(double newPitch);
  void setRate(double newRate);

  // Looping
  void setLooping(bool shouldLoop);
  void setLoopPoints(double start, double end);

  double getLastTempo() const { return currentTempo; }

private:
  // Trava de segurança para impedir conflito entre Knob e Áudio
  juce::CriticalSection lock;

  juce::OptionalScopedPointer<juce::PositionableAudioSource> inputSource;
  soundtouch::SoundTouch soundTouch;

  juce::AudioBuffer<float> inputBuffer;
  double currentSampleRate = 44100.0;
  int numChannels = 2;

  double currentTempo = 1.0;
  double currentPitch = 1.0;
  double currentRate = 1.0;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundTouchAudioSource)
};