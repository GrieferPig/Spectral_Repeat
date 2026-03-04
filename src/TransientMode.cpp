#include "TransientMode.h"

std::vector<std::string> TransientMode::getParameterIds() const
{
    return {"fluxThreshold", "waitWindowMs", "volumeBlend"};
}

void TransientMode::prepare(double sampleRate, int /*fftSize*/, int numBins, int hopSize)
{
    sampleRate_ = sampleRate;
    numBins_ = numBins;
    hopSize_ = hopSize;
    reset();
}

void TransientMode::reset()
{
    waitWindowSamplesRemaining = 0;
}

TriggerResult TransientMode::analyzeFrame(FrameData &data, const ModeParameters &params)
{
    TriggerResult result;

    // Half-Wave Rectified Spectral Flux
    float flux = 0.0f;
    if (data.hasPreviousFrame)
    {
        for (int k = 0; k < data.numBins; ++k)
        {
            float diff = data.magnitude[(size_t)k] - data.prevInputMagnitude[(size_t)k];
            if (diff > 0.0f)
                flux += diff;
        }
        flux /= (float)data.numBins;
    }
    result.uiMetric = flux;

    // Trigger a new wait window?
    bool windowTrigger = data.hasPreviousFrame && (flux > params.fluxThreshold) && (waitWindowSamplesRemaining <= 0);

    if (windowTrigger)
        waitWindowSamplesRemaining = (int)(params.waitWindowMs * (float)data.sampleRate / 1000.0f);

    bool commitTrigger = false;
    if (waitWindowSamplesRemaining > 0)
    {
        waitWindowSamplesRemaining -= data.hopSize;
        if (waitWindowSamplesRemaining <= 0)
        {
            waitWindowSamplesRemaining = 0;
            commitTrigger = true;
        }
    }

    result.commitTrigger = commitTrigger;
    result.replaceGate = data.hasPreviousFrame && !commitTrigger;
    result.uiLatch = commitTrigger;

    return result;
}
