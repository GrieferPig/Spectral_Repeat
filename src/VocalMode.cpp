#include "VocalMode.h"
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

MFCCAnalyzer::MFCCAnalyzer(int numMelBands, int numMFCCs)
    : numMelBands_(numMelBands), numMFCCs_(numMFCCs)
{
}

float MFCCAnalyzer::hzToMel(float hz)
{
    return 2595.0f * std::log10(1.0f + hz / 700.0f);
}

float MFCCAnalyzer::melToHz(float mel)
{
    return 700.0f * (std::pow(10.0f, mel / 2595.0f) - 1.0f);
}

void MFCCAnalyzer::prepare(double sampleRate, int numBins)
{
    sampleRate_ = sampleRate;
    numBins_ = numBins;
    setupMelFilterbank();
}

void MFCCAnalyzer::reset()
{
    previousMFCCs.assign((size_t)numMFCCs_, 0.0f);
    hasPreviousMFCCFrame = false;
}

void MFCCAnalyzer::setupMelFilterbank()
{
    const float minHz = 20.0f;
    const float maxHz = (float)sampleRate_ * 0.5f;
    const float minMel = hzToMel(minHz);
    const float maxMel = hzToMel(maxHz);

    std::vector<float> melPoints((size_t)numMelBands_ + 2);
    const float melStep = (maxMel - minMel) / (float)(numMelBands_ + 1);

    for (int i = 0; i < numMelBands_ + 2; ++i)
        melPoints[(size_t)i] = melToHz(minMel + (float)i * melStep);

    std::vector<int> binIndices((size_t)numMelBands_ + 2);
    for (int i = 0; i < numMelBands_ + 2; ++i)
    {
        int rawBin = (int)std::floor(((float)numBins_ * melPoints[(size_t)i]) / ((float)sampleRate_ * 0.5f));
        binIndices[(size_t)i] = std::max(0, std::min(numBins_ - 1, rawBin));
    }

    melFilterbank.assign((size_t)numMelBands_, std::vector<float>((size_t)numBins_, 0.0f));

    for (int m = 1; m <= numMelBands_; ++m)
    {
        const int leftBin = binIndices[(size_t)(m - 1)];
        const int centerBin = binIndices[(size_t)m];
        const int rightBin = binIndices[(size_t)(m + 1)];

        if (centerBin <= leftBin || rightBin <= centerBin)
            continue;

        for (int k = leftBin; k < centerBin; ++k)
            melFilterbank[(size_t)(m - 1)][(size_t)k] = (float)(k - leftBin) / (float)(centerBin - leftBin);

        for (int k = centerBin; k < rightBin; ++k)
            melFilterbank[(size_t)(m - 1)][(size_t)k] = (float)(rightBin - k) / (float)(rightBin - centerBin);
    }

    previousMFCCs.assign((size_t)numMFCCs_, 0.0f);
    hasPreviousMFCCFrame = false;
}

float MFCCAnalyzer::computeDistance(const std::vector<float> &magnitude)
{
    if (melFilterbank.empty() || (int)magnitude.size() < numBins_)
        return 0.0f;

    // Mel energies
    std::vector<float> melEnergies((size_t)numMelBands_, 0.0f);

    for (int m = 0; m < numMelBands_; ++m)
    {
        float energy = 0.0f;
        for (int k = 0; k < numBins_; ++k)
        {
            float power = magnitude[(size_t)k] * magnitude[(size_t)k];
            energy += power * melFilterbank[(size_t)m][(size_t)k];
        }
        melEnergies[(size_t)m] = std::log(energy + 1e-9f);
    }

    // DCT -> MFCCs
    std::vector<float> currentMFCCs((size_t)numMFCCs_, 0.0f);
    for (int i = 0; i < numMFCCs_; ++i)
    {
        float coeff = 0.0f;
        for (int j = 0; j < numMelBands_; ++j)
            coeff += melEnergies[(size_t)j] * std::cos((float)M_PI / (float)numMelBands_ * ((float)j + 0.5f) * (float)i);
        currentMFCCs[(size_t)i] = coeff;
    }

    // Euclidean distance (skip c0)
    float mfccDistance = 0.0f;
    if (hasPreviousMFCCFrame)
    {
        for (int i = 1; i < numMFCCs_; ++i)
        {
            float diff = currentMFCCs[(size_t)i] - previousMFCCs[(size_t)i];
            mfccDistance += diff * diff;
        }
        mfccDistance = std::sqrt(mfccDistance);
    }

    previousMFCCs = currentMFCCs;
    hasPreviousMFCCFrame = true;

    return mfccDistance;
}

float VocalMode::detectF0(float *frameBuffer, int frameSize,
                          std::vector<float> &magnitude, int numBins, int fftSize,
                          double sampleRate, juce::dsp::FFT &fft)
{
    // Build power spectrum for autocorrelation via inverse FFT
    std::vector<float> ifftBuffer((size_t)fftSize * 2, 0.0f);

    for (int bin = 0; bin < numBins; ++bin)
    {
        float mag = magnitude[(size_t)bin];
        ifftBuffer[(size_t)(bin * 2)] = mag * mag; // Power = Magnitude^2
    }

    // Inverse FFT for autocorrelation
    fft.performRealOnlyInverseTransform(ifftBuffer.data());

    // Normalise the autocorrelation function
    std::vector<float> acf((size_t)fftSize);

    float acf0 = ifftBuffer[0];
    if (acf0 <= 0.00001f)
        return 0.0f; // silence

    for (int i = 0; i < fftSize; ++i)
        acf[(size_t)i] = ifftBuffer[(size_t)(i * 2)] / acf0;

    // MPM peak picking
    int searchLength = fftSize / 2;

    // Skip the initial slope connected to lag 0
    int startIndex = 0;
    while (startIndex < searchLength && acf[(size_t)startIndex] > 0.0f)
        startIndex++;

    // Find all local maxima
    float globalMaxPeakValue = 0.0f;
    std::vector<std::pair<int, float>> peaks;

    for (int i = startIndex + 1; i < searchLength - 1; ++i)
    {
        if (acf[(size_t)i] > acf[(size_t)(i - 1)] && acf[(size_t)i] > acf[(size_t)(i + 1)])
        {
            peaks.push_back({i, acf[(size_t)i]});
            if (acf[(size_t)i] > globalMaxPeakValue)
                globalMaxPeakValue = acf[(size_t)i];
        }
    }

    // MPM threshold — first peak >= 90% of global max
    float threshold = 0.90f * globalMaxPeakValue;
    int fundamentalLag = -1;

    for (const auto &peak : peaks)
    {
        if (peak.second >= threshold)
        {
            fundamentalLag = peak.first;
            break;
        }
    }

    // Lag to frequency

    float currentPitchHz = 0.0f;
    if (fundamentalLag > 0)
        currentPitchHz = (float)sampleRate / (float)fundamentalLag;

    // Clamp to reasonable vocal range (120 – 1500 Hz)
    if (currentPitchHz < 120.0f || currentPitchHz > 1500.0f)
        currentPitchHz = 0.0f;

    // Zero-crossing rate check — reject breaths / sibilants
    int zeroCrossings = 0;
    for (int i = 1; i < frameSize; ++i)
    {
        if ((frameBuffer[i] > 0.0f && frameBuffer[i - 1] <= 0.0f) ||
            (frameBuffer[i] < 0.0f && frameBuffer[i - 1] >= 0.0f))
        {
            zeroCrossings++;
        }
    }

    float zcr = (float)zeroCrossings / (float)frameSize * (float)sampleRate;

    if (zcr > 3500.0f)
        currentPitchHz = 0.0f;
    else if (globalMaxPeakValue < 0.45f)
        currentPitchHz = 0.0f;

    return currentPitchHz;
}

std::vector<std::string> VocalMode::getParameterIds() const
{
    return {"distanceThreshold", "pitchAcceptCents", "volumeBlend"};
}

void VocalMode::prepare(double sampleRate, int fftSize, int numBins, int hopSize)
{
    sampleRate_ = sampleRate;
    fftSize_ = fftSize;
    numBins_ = numBins;
    hopSize_ = hopSize;

    mfccAnalyzer.prepare(sampleRate, numBins);

    int order = 0;
    int tmp = fftSize;
    while (tmp > 1)
    {
        tmp >>= 1;
        ++order;
    }
    pitchFFT = std::make_unique<juce::dsp::FFT>(order);

    reset();
}

void VocalMode::reset()
{
    mfccAnalyzer.reset();
    awaitingStableWindow = false;
    stableSamples = 0;
}

TriggerResult VocalMode::analyzeFrame(FrameData &data, const ModeParameters &params)
{
    TriggerResult result;

    // F0 detection
    float detectedF0 = detectF0(
        data.frameBuffer, data.fftSize,
        data.magnitude, data.numBins, data.fftSize,
        data.sampleRate, *pitchFFT);
    result.detectedF0 = detectedF0;

    // MFCC distance
    float mfccDist = mfccAnalyzer.computeDistance(data.magnitude);
    result.uiMetric = mfccDist;

    bool mfccThreshExceeded = mfccAnalyzer.hasPrevious() && (mfccDist > params.mfccDistanceThreshold);

    // State machine: wait for stable pitch after MFCC change detected
    if (mfccThreshExceeded && !awaitingStableWindow)
    {
        awaitingStableWindow = true;
        stableSamples = 0;
    }

    bool commitTrigger = false;

    if (awaitingStableWindow)
    {
        bool withinPitchAccept = false;
        if (detectedF0 > 0.0f)
        {
            double midiFloat = 69.0 + 12.0 * std::log2((double)detectedF0 / 440.0);
            double midiNote = std::round(midiFloat);
            float pitchErrorCts = (float)std::abs((midiFloat - midiNote) * 100.0);
            withinPitchAccept = pitchErrorCts <= params.pitchAcceptCents;
        }

        if (withinPitchAccept)
            stableSamples += data.hopSize;
        else
            stableSamples = 0;

        if (stableSamples >= data.fftSize)
        {
            commitTrigger = true;
            awaitingStableWindow = false;
            stableSamples = 0;
        }
    }

    result.commitTrigger = commitTrigger;
    result.replaceGate = data.hasPreviousFrame && !commitTrigger;
    result.uiLatch = commitTrigger;

    return result;
}
