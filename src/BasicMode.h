#pragma once

#include "SpectralMode.h"

/**
 * BasicMode — replaces the spectrum whenever consecutive frames are
 * sufficiently similar (cosine similarity >= threshold).
 */
class BasicMode : public SpectralMode
{
public:
    BasicMode() = default;

    std::vector<std::string> getParameterIds() const override;
    void prepare(double sampleRate, int fftSize, int numBins, int hopSize) override;
    void reset() override;
    TriggerResult analyzeFrame(FrameData &data, const ModeParameters &params) override;
    // Uses default processFrame from SpectralMode

private:
    int numBins_ = 0;
};
