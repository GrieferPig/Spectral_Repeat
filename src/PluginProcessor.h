#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SpectralEngine.h"

class SpectralRepeatProcessor final : public juce::AudioProcessor
{
public:
    SpectralRepeatProcessor();
    ~SpectralRepeatProcessor() override;

    // ── AudioProcessor interface ────────────────────────────────────────────
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String &newName) override;

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    // ── Public access for editor ────────────────────────────────────────────
    juce::AudioProcessorValueTreeState &getAPVTS() { return apvts; }
    SpectralEngine &getEngine(int channel) { return *engines[(size_t)channel]; }
    int getNumEngines() const { return (int)engines.size(); }
    float getLatestDetectedF0Hz(int channel) const
    {
        if (channel < 0 || channel >= (int)engines.size())
            return 0.0f;

        return engines[(size_t)channel]->getLatestDetectedF0Hz();
    }
    float getLatestMFCCDistance(int channel) const
    {
        if (channel < 0 || channel >= (int)engines.size())
            return 0.0f;

        return engines[(size_t)channel]->getLatestMFCCDistance();
    }
    bool getLatestMfccTriggered(int channel) const
    {
        if (channel < 0 || channel >= (int)engines.size())
            return false;

        return engines[(size_t)channel]->getLatestMfccTriggered();
    }

private:
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void rebuildEngines();
    void applyRuntimeSettings();

    int getSelectedFFTOrder() const;
    bool isDelayCompensationEnabled() const;
    bool isHardModeEnabled() const;

    std::vector<std::unique_ptr<SpectralEngine>> engines; // one per channel
    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;
    bool isPrepared = false;

    int activeFFTOrder = 11;
    bool activeDelayCompensation = true;
    bool activeHardMode = false;
    bool wasInputSilent = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectralRepeatProcessor)
};
