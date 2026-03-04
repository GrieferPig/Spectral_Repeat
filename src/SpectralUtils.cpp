#include "SpectralUtils.h"

float SpectralUtils::cosineSimilarity(const float *a, const float *b, int n)
{
    float dot = 0.0f, normA = 0.0f, normB = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        dot += a[i] * b[i];
        normA += a[i] * a[i];
        normB += b[i] * b[i];
    }

    float denom = std::sqrt(normA) * std::sqrt(normB);
    return (denom > 1e-12f) ? (dot / denom) : 0.0f;
}

void SpectralUtils::performSpectralReplacement(std::vector<float> &magnitude,
                                               const std::vector<float> &prevMagnitude,
                                               int numBins,
                                               float volumeBlend)
{
    float curEnergy = 0.0f;
    float prevEnergy = 0.0f;

    for (int b = 0; b < numBins; ++b)
    {
        curEnergy += magnitude[(size_t)b] * magnitude[(size_t)b];
        prevEnergy += prevMagnitude[(size_t)b] * prevMagnitude[(size_t)b];
    }

    float curRMS = std::sqrt(curEnergy / (float)numBins);
    float prevRMS = std::sqrt(prevEnergy / (float)numBins);

    float targetRMS = curRMS * (1.0f - volumeBlend) + prevRMS * volumeBlend;
    float scale = (prevRMS > 1e-12f) ? (targetRMS / prevRMS) : 0.0f;

    for (int bin = 0; bin < numBins; ++bin)
        magnitude[(size_t)bin] = prevMagnitude[(size_t)bin] * scale;
}
