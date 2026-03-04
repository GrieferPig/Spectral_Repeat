#pragma once

#include "SpectralMode.h"
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <atomic>
#include <memory>

/**
 * STFTProcessor — overlap-add STFT framework.
 *
 * Handles ring-buffer input, windowing, forward/inverse FFT, overlap-add
 * output, and per-frame dispatch to a SpectralMode.
 *
 * Contains ALL the DSP code; SpectralEngine merely owns and configures this.
 */
class STFTProcessor
{
public:
    STFTProcessor();
    ~STFTProcessor() = default;

    /** Prepare for processing (allocates buffers, builds window table, etc.). */
    void prepare(double sampleRate, int fftOrder, bool hardMode);

    /** Reset all internal state (clear buffers, etc.). */
    void reset();

    /** Process a block of mono audio in-place. */
    void processBlock(float *data, int numSamples);

    // ── Mode routing ────────────────────────────────────────────────────────
    void setMode(SpectralMode *mode) { activeMode = mode; }
    void setParameters(const ModeParameters &p) { currentParams = p; }

    // ── Spectrum data for UI ────────────────────────────────────────────────
    void getSpectrumData(std::vector<float> &dest) const;

    /** Latest trigger result fields, stored atomically for the UI. */
    float getLatestDetectedF0Hz() const { return latestDetectedF0Hz.load(); }
    float getLatestUIMetric() const { return latestUIMetric.load(); }
    bool getLatestUILatch() const { return uiTriggerLatch.load() > 0; }

    // ── Configuration queries ───────────────────────────────────────────────
    int getFFTSize() const { return fftSize; }
    int getHopSize() const { return hopSize; }
    int getLatencySamples() const { return fftSize - hopSize; }
    bool isHardMode() const { return hardModeActive; }

private:
    static constexpr int minFftOrder = 9;  // 512
    static constexpr int maxFftOrder = 12; // 4096

    int fftOrder = 11;
    int fftSize = 1 << 11;
    int hopSize = (1 << 11) / 4;
    int numBins = (1 << 11) / 2 + 1;
    double sampleRateHz = 44100.0;
    bool hardModeActive = false;
    int hardFadeLen = 0;

    std::unique_ptr<juce::dsp::FFT> fft;

    // Window tables
    std::vector<float> windowTable;
    std::vector<float> hardFadeIn;
    std::vector<float> hardFadeOut;

    // Ring buffer input
    std::vector<float> inputRing;
    int inputWritePos = 0;
    int hopCounter = 0;

    // Overlap-add output accumulator (2× fftSize)
    std::vector<float> outputAccum;
    int outputReadPos = 0;

    // Working buffers
    std::vector<float> fftWorkBuffer;
    std::vector<float> frameBuffer;
    std::vector<float> rawFrameBuffer;
    std::vector<float> rawFftWorkBuffer;

    // Previous-frame magnitude storage
    std::vector<float> prevMagnitude;
    std::vector<float> prevRawMagnitude;
    std::vector<float> prevInputMagnitude;
    bool hasPreviousFrame = false;

    // Spectrum snapshot for UI
    mutable juce::SpinLock spectrumLock;
    std::vector<float> spectrumForUI;

    // UI metric atomics
    std::atomic<float> latestDetectedF0Hz{0.0f};
    std::atomic<float> latestUIMetric{0.0f};
    std::atomic<int> uiTriggerLatch{0};

    // Active mode & parameters (set by SpectralEngine before each block)
    SpectralMode *activeMode = nullptr;
    ModeParameters currentParams;

    // ── Internal ────────────────────────────────────────────────────────────
    void processFrame();
};
