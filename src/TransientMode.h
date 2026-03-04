#pragma once

#include "SpectralMode.h"

/**
 * TransientMode — triggers spectral replacement based on Half-Wave
 * Rectified Spectral Flux (HWRSF).  When flux exceeds a threshold a
 * wait window opens; at the end of the window the new spectrum is committed.
 * Between commits the previous spectrum is repeated.
 */
class TransientMode : public SpectralMode
{
public:
    TransientMode() = default;

    std::vector<std::string> getParameterIds() const override;
    void prepare(double sampleRate, int fftSize, int numBins, int hopSize) override;
    void reset() override;
    TriggerResult analyzeFrame(FrameData &data, const ModeParameters &params) override;
    // Uses default processFrame from SpectralMode

private:
    int hopSize_ = 0;
    int numBins_ = 0;
    double sampleRate_ = 44100.0;

    int waitWindowSamplesRemaining = 0;
};
