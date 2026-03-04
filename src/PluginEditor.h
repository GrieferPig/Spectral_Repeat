#pragma once

#include "PluginProcessor.h"
#include "CustomLookAndFeel.h"
#include <juce_audio_utils/juce_audio_utils.h>

// ═════════════════════════════════════════════════════════════════════════════
//  SpectrumComponent — lightweight spectrum analyser drawn inside the editor
// ═════════════════════════════════════════════════════════════════════════════
class SpectrumComponent : public juce::Component, private juce::Timer
{
public:
    explicit SpectrumComponent(SpectralRepeatProcessor &p) : proc(p) { startTimerHz(30); }
    ~SpectrumComponent() override { stopTimer(); }

    void paint(juce::Graphics &g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        // ── Rounded panel background ─────────────────────────────────────
        g.setColour(CustomLookAndFeel::panelColour);
        g.fillRoundedRectangle(bounds, 10.0f);

        if (spectrumData.empty())
            return;

        const int numBins = (int)spectrumData.size();
        // We'll display up to ~20 kHz — map bins logarithmically
        const float minFreq = 20.0f;
        const float maxFreq = 20000.0f;
        const float minLog = std::log10(minFreq);
        const float maxLog = std::log10(maxFreq);
        const float sampleRate = 44100.0f; // approximate for display
        const float binWidth = sampleRate / (float)((numBins - 1) * 2);

        // Build path
        juce::Path spectrumPath;
        bool started = false;

        const float floorDB = -90.0f;
        const float ceilDB = 0.0f;

        for (int i = 0; i < (int)bounds.getWidth(); ++i)
        {
            float normX = (float)i / bounds.getWidth();
            float freq = std::pow(10.0f, minLog + normX * (maxLog - minLog));
            int bin = juce::roundToInt(freq / binWidth);
            if (bin < 0)
                bin = 0;
            if (bin >= numBins)
                bin = numBins - 1;

            float mag = spectrumData[(size_t)bin];
            mag *= 0.01f; // User request: Scale amplitude by 1/10 before log transform

            float dB = (mag > 1e-10f) ? (20.0f * std::log10(mag)) : floorDB;
            float normY = 1.0f - juce::jlimit(0.0f, 1.0f, (dB - floorDB) / (ceilDB - floorDB));

            float px = bounds.getX() + (float)i;
            float py = bounds.getY() + normY * bounds.getHeight();

            if (!started)
            {
                spectrumPath.startNewSubPath(px, py);
                started = true;
            }
            else
            {
                spectrumPath.lineTo(px, py);
            }
        }

        // Close path for fill
        juce::Path fillPath(spectrumPath);
        fillPath.lineTo(bounds.getRight(), bounds.getBottom());
        fillPath.lineTo(bounds.getX(), bounds.getBottom());
        fillPath.closeSubPath();

        // Gradient fill
        juce::ColourGradient grad(CustomLookAndFeel::accent1.withAlpha(0.35f),
                                  bounds.getX(), bounds.getY(),
                                  CustomLookAndFeel::accent2.withAlpha(0.10f),
                                  bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillPath(fillPath);

        // Stroke line
        juce::ColourGradient lineGrad(CustomLookAndFeel::accent1,
                                      bounds.getX(), bounds.getCentreY(),
                                      CustomLookAndFeel::accent2,
                                      bounds.getRight(), bounds.getCentreY(), false);
        g.setGradientFill(lineGrad);
        g.strokePath(spectrumPath, juce::PathStrokeType(1.5f));

        // ── Grid lines  (faint) ──────────────────────────────────────────
        g.setColour(CustomLookAndFeel::textColour.withAlpha(0.12f));
        for (float freq : {100.0f, 1000.0f, 10000.0f})
        {
            float normX = (std::log10(freq) - minLog) / (maxLog - minLog);
            float px = bounds.getX() + normX * bounds.getWidth();
            g.drawVerticalLine((int)px, bounds.getY(), bounds.getBottom());
        }

        // ── Frequency labels ─────────────────────────────────────────────
        g.setColour(CustomLookAndFeel::textColour.withAlpha(0.45f));
        g.setFont(10.0f);
        for (auto [freq, label] : std::initializer_list<std::pair<float, const char *>>{{100.0f, "100"}, {1000.0f, "1k"}, {10000.0f, "10k"}})
        {
            float normX = (std::log10(freq) - minLog) / (maxLog - minLog);
            float px = bounds.getX() + normX * bounds.getWidth();
            g.drawText(label, (int)px - 14, (int)bounds.getBottom() - 14, 28, 12,
                       juce::Justification::centred);
        }
    }

private:
    void timerCallback() override
    {
        if (proc.getNumEngines() > 0)
        {
            proc.getEngine(0).getSpectrumData(spectrumData);
            repaint();
        }
    }

    SpectralRepeatProcessor &proc;
    std::vector<float> spectrumData;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectrumComponent)
};

// ═════════════════════════════════════════════════════════════════════════════
//  SpectralRepeatEditor — main plugin editor window
// ═════════════════════════════════════════════════════════════════════════════
class SpectralRepeatEditor final : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit SpectralRepeatEditor(SpectralRepeatProcessor &);
    ~SpectralRepeatEditor() override;

    void paint(juce::Graphics &) override;
    void resized() override;

private:
    void timerCallback() override;
    static juce::String frequencyToNameAndCents(float frequencyHz);

    SpectralRepeatProcessor &processorRef;
    CustomLookAndFeel customLF;

    // ── Knobs ────────────────────────────────────────────────────────────
    juce::Slider thresholdKnob;
    juce::Slider blendKnob;
    juce::Slider waitWindowKnob;
    juce::Slider pitchAcceptKnob;

    juce::Label thresholdLabel;
    juce::Label blendLabel;
    juce::Label waitWindowLabel;
    juce::Label pitchAcceptLabel;

    juce::Label thresholdValueLabel;
    juce::Label blendValueLabel;
    juce::Label waitWindowValueLabel;
    juce::Label pitchAcceptValueLabel;

    juce::ComboBox fftSizeCombo;
    juce::Label fftSizeLabel;
    juce::ToggleButton delayCompToggle;
    juce::ToggleButton hardModeToggle;
    juce::Label hardModeLabel;

    juce::ComboBox triggerModeCombo;
    juce::Label triggerModeLabel;
    juce::Label f0Label;
    juce::Label mfccDistanceLabel;
    juce::Label mfccTriggerLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> thresholdAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> blendAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> waitWindowAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchAcceptAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fftAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> delayCompAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> hardModeAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> triggerModeAttach;
    int thresholdAttachMode = 0; // 0=vocal(distanceThreshold), 1=transient(fluxThreshold), 2=basic(basicThreshold)

    // ── Spectrum display ─────────────────────────────────────────────────
    SpectrumComponent spectrumDisplay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectralRepeatEditor)
};
