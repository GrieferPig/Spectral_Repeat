#pragma once

#include "SpectralMode.h"
#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <vector>

/**
 * MFCCAnalyzer — computes MFCC distance between consecutive frames using
 * a Mel filterbank + DCT.
 */
class MFCCAnalyzer
{
public:
    MFCCAnalyzer(int numMelBands = 40, int numMFCCs = 13);

    /** Prepare / rebuild the Mel filterbank for the given sample rate and bin count. */
    void prepare(double sampleRate, int numBins);

    /** Reset internal state (clears previous MFCCs). */
    void reset();

    /**
     * Compute the Euclidean distance between the current frame's MFCCs
     * and the previous frame's MFCCs.  Returns 0 on the first call after reset.
     */
    float computeDistance(const std::vector<float> &magnitude);

    bool hasPrevious() const { return hasPreviousMFCCFrame; }

private:
    int numMelBands_;
    int numMFCCs_;
    int numBins_ = 0;
    double sampleRate_ = 44100.0;

    std::vector<std::vector<float>> melFilterbank;
    std::vector<float> previousMFCCs;
    bool hasPreviousMFCCFrame = false;

    void setupMelFilterbank();
    static float hzToMel(float hz);
    static float melToHz(float mel);
};

/**
 * VocalMode — detects vowel/phoneme changes via MFCC distance
 * and pitch stability (f0 within N cents of a semitone).
 *
 * Replacement is held until a stable pitch is confirmed for at least
 * one full FFT frame, then committed (new spectrum passes through).
 */
class VocalMode : public SpectralMode
{
public:
    VocalMode() = default;

    std::vector<std::string> getParameterIds() const override;
    void prepare(double sampleRate, int fftSize, int numBins, int hopSize) override;
    void reset() override;
    TriggerResult analyzeFrame(FrameData &data, const ModeParameters &params) override;
    // Uses default processFrame from SpectralMode

private:
    MFCCAnalyzer mfccAnalyzer;
    std::unique_ptr<juce::dsp::FFT> pitchFFT;

    int fftSize_ = 0;
    int hopSize_ = 0;
    int numBins_ = 0;
    double sampleRate_ = 44100.0;

    bool awaitingStableWindow = false;
    int stableSamples = 0;

    // Inline F0 detection function
    float detectF0(float *frameBuffer, int frameSize,
                   std::vector<float> &magnitude, int numBins, int fftSize,
                   double sampleRate, juce::dsp::FFT &fft);
};
