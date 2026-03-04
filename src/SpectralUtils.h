#pragma once

#include <vector>
#include <cmath>

namespace SpectralUtils
{
    /** Cosine similarity between two vectors of length n. Returns 0..1. */
    float cosineSimilarity(const float *a, const float *b, int n);

    /**
     * RMS-scaled spectral replacement.
     * Replaces `magnitude` with `prevMagnitude` scaled so the resulting RMS
     * is a blend between current and previous frame energy.
     *
     * @param magnitude      Current frame magnitude (MODIFIED in-place).
     * @param prevMagnitude  Previous frame magnitude to substitute.
     * @param numBins        Number of frequency bins.
     * @param volumeBlend    0 = keep current energy, 1 = match previous energy.
     */
    void performSpectralReplacement(std::vector<float> &magnitude,
                                    const std::vector<float> &prevMagnitude,
                                    int numBins,
                                    float volumeBlend);
}
