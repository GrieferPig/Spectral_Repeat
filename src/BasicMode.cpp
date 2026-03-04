#include "BasicMode.h"
#include "SpectralUtils.h"

std::vector<std::string> BasicMode::getParameterIds() const
{
    return {"basicThreshold", "volumeBlend"};
}

void BasicMode::prepare(double /*sampleRate*/, int /*fftSize*/, int numBins, int /*hopSize*/)
{
    numBins_ = numBins;
}

void BasicMode::reset()
{
    // No internal state to clear
}

TriggerResult BasicMode::analyzeFrame(FrameData &data, const ModeParameters &params)
{
    TriggerResult result;

    float similarity = 0.0f;
    if (data.hasPreviousFrame)
        similarity = SpectralUtils::cosineSimilarity(
            data.magnitude.data(), data.prevMagnitude.data(), data.numBins);

    result.uiMetric = similarity;
    result.replaceGate = data.hasPreviousFrame && (similarity >= params.similarityThreshold);
    result.uiLatch = result.replaceGate;

    return result;
}
