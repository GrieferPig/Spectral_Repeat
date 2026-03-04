#include "STFTProcessor.h"
#include <algorithm>
#include <cmath>

STFTProcessor::STFTProcessor() = default;

void STFTProcessor::prepare(double sampleRate, int newFftOrder, bool hardMode)
{
    sampleRateHz = sampleRate;
    fftOrder = juce::jlimit(minFftOrder, maxFftOrder, newFftOrder);
    fftSize = 1 << fftOrder;
    hardModeActive = hardMode;
    hardFadeLen = hardModeActive ? (fftSize / 16) : 0;
    hopSize = hardModeActive ? (fftSize - hardFadeLen) : (fftSize / 4);
    numBins = fftSize / 2 + 1;

    fft = std::make_unique<juce::dsp::FFT>(fftOrder);

    // Hann window
    windowTable.resize((size_t)fftSize);
    for (int i = 0; i < fftSize; ++i)
        windowTable[(size_t)i] = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * (float)i / (float)fftSize));

    // Buffers
    inputRing.resize((size_t)fftSize, 0.0f);
    outputAccum.resize((size_t)fftSize * 2, 0.0f);
    fftWorkBuffer.resize((size_t)fftSize * 2, 0.0f);
    frameBuffer.resize((size_t)fftSize, 0.0f);
    rawFrameBuffer.resize((size_t)fftSize, 0.0f);
    rawFftWorkBuffer.resize((size_t)fftSize * 2, 0.0f);
    prevMagnitude.resize((size_t)numBins, 0.0f);
    prevRawMagnitude.resize((size_t)numBins, 0.0f);
    prevInputMagnitude.resize((size_t)numBins, 0.0f);
    spectrumForUI.resize((size_t)numBins, 0.0f);

    // Hard-mode fade tables (raised cosine)
    if (hardFadeLen > 0)
    {
        hardFadeIn.resize((size_t)hardFadeLen);
        hardFadeOut.resize((size_t)hardFadeLen);
        for (int i = 0; i < hardFadeLen; ++i)
        {
            float t = (float)i / (float)hardFadeLen;
            float w = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::pi * t));
            hardFadeIn[(size_t)i] = w;
            hardFadeOut[(size_t)i] = 1.0f - w;
        }
    }

    reset();
}

void STFTProcessor::reset()
{
    std::fill(inputRing.begin(), inputRing.end(), 0.0f);
    std::fill(outputAccum.begin(), outputAccum.end(), 0.0f);
    std::fill(prevMagnitude.begin(), prevMagnitude.end(), 0.0f);
    std::fill(prevRawMagnitude.begin(), prevRawMagnitude.end(), 0.0f);
    std::fill(prevInputMagnitude.begin(), prevInputMagnitude.end(), 0.0f);
    hasPreviousFrame = false;

    latestDetectedF0Hz.store(0.0f);
    latestUIMetric.store(0.0f);
    uiTriggerLatch.store(0);

    inputWritePos = 0;
    outputReadPos = 0;
    hopCounter = 0;
}

void STFTProcessor::processBlock(float *data, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        inputRing[(size_t)inputWritePos] = data[i];
        inputWritePos = (inputWritePos + 1) % fftSize;

        if (++hopCounter >= hopSize)
        {
            hopCounter = 0;
            processFrame();
        }

        data[i] = outputAccum[(size_t)outputReadPos];
        outputAccum[(size_t)outputReadPos] = 0.0f;
        outputReadPos = (outputReadPos + 1) % (fftSize * 2);
    }
}

void STFTProcessor::processFrame()
{
    // Read frame from ring buffer, apply window
    for (int i = 0; i < fftSize; ++i)
    {
        int ringIdx = (inputWritePos - fftSize + i + fftSize) % fftSize;
        float raw = inputRing[(size_t)ringIdx];
        frameBuffer[(size_t)i] = raw * windowTable[(size_t)i];

        if (hardModeActive)
            rawFrameBuffer[(size_t)i] = raw;
    }

    // forward FFT
    std::fill(fftWorkBuffer.begin(), fftWorkBuffer.end(), 0.0f);
    for (int i = 0; i < fftSize; ++i)
        fftWorkBuffer[(size_t)i] = frameBuffer[(size_t)i];
    fft->performRealOnlyForwardTransform(fftWorkBuffer.data(), true);

    // get magnitude and phase
    std::vector<float> magnitude((size_t)numBins);
    std::vector<float> phase((size_t)numBins);

    for (int bin = 0; bin < numBins; ++bin)
    {
        float re = fftWorkBuffer[(size_t)(bin * 2)];
        float im = fftWorkBuffer[(size_t)(bin * 2 + 1)];
        magnitude[(size_t)bin] = std::sqrt(re * re + im * im);
        phase[(size_t)bin] = std::atan2(im, re);
    }

    // hard mode: also compute unwindowed magnitude and phase
    std::vector<float> rawMagnitude;
    std::vector<float> rawPhase;

    if (hardModeActive)
    {
        std::fill(rawFftWorkBuffer.begin(), rawFftWorkBuffer.end(), 0.0f);
        for (int i = 0; i < fftSize; ++i)
            rawFftWorkBuffer[(size_t)i] = rawFrameBuffer[(size_t)i];
        fft->performRealOnlyForwardTransform(rawFftWorkBuffer.data(), true);

        rawMagnitude.resize((size_t)numBins);
        rawPhase.resize((size_t)numBins);

        for (int bin = 0; bin < numBins; ++bin)
        {
            float re = rawFftWorkBuffer[(size_t)(bin * 2)];
            float im = rawFftWorkBuffer[(size_t)(bin * 2 + 1)];
            rawMagnitude[(size_t)bin] = std::sqrt(re * re + im * im);
            rawPhase[(size_t)bin] = std::atan2(im, re);
        }
    }

    // build FrameData and call mode
    TriggerResult trigger;

    if (activeMode != nullptr)
    {
        FrameData frameData{
            magnitude, phase,
            rawMagnitude, rawPhase,
            prevMagnitude, prevRawMagnitude, prevInputMagnitude,
            frameBuffer.data(),
            numBins, fftSize, hopSize, sampleRateHz, hardModeActive, hasPreviousFrame};

        trigger = activeMode->analyzeFrame(frameData, currentParams);

        // Save pre-replacement input magnitude
        std::copy(magnitude.begin(), magnitude.end(), prevInputMagnitude.begin());

        activeMode->processFrame(frameData, currentParams, trigger);
    }

    // Save current magnitude/phase for next frame's "previous" references
    std::copy(magnitude.begin(), magnitude.end(), prevMagnitude.begin());
    hasPreviousFrame = true;

    if (hardModeActive)
        std::copy(rawMagnitude.begin(), rawMagnitude.end(), prevRawMagnitude.begin());

    // UI updates
    {
        const juce::SpinLock::ScopedLockType lock(spectrumLock);
        if (hardModeActive)
            std::copy(rawMagnitude.begin(), rawMagnitude.end(), spectrumForUI.begin());
        else
            std::copy(magnitude.begin(), magnitude.end(), spectrumForUI.begin());
    }

    latestDetectedF0Hz.store(trigger.detectedF0);
    latestUIMetric.store(trigger.uiMetric);

    // UI trigger latch
    if (trigger.uiLatch)
        uiTriggerLatch.store((int)(sampleRateHz * 0.5));
    else
    {
        int latch = uiTriggerLatch.load();
        if (latch > 0)
            uiTriggerLatch.store(std::max(0, latch - hopSize));
    }

    // Inverse
    if (hardModeActive)
    {
        std::fill(rawFftWorkBuffer.begin(), rawFftWorkBuffer.end(), 0.0f);
        for (int bin = 0; bin < numBins; ++bin)
        {
            rawFftWorkBuffer[(size_t)(bin * 2)] = rawMagnitude[(size_t)bin] * std::cos(rawPhase[(size_t)bin]);
            rawFftWorkBuffer[(size_t)(bin * 2 + 1)] = rawMagnitude[(size_t)bin] * std::sin(rawPhase[(size_t)bin]);
        }
        fft->performRealOnlyInverseTransform(rawFftWorkBuffer.data());

        for (int i = 0; i < fftSize; ++i)
        {
            float sample = rawFftWorkBuffer[(size_t)i];

            if (i < hardFadeLen)
                sample *= hardFadeIn[(size_t)i];
            else if (i >= fftSize - hardFadeLen)
                sample *= hardFadeOut[(size_t)(i - (fftSize - hardFadeLen))];

            int idx = (outputReadPos + i) % (fftSize * 2);
            outputAccum[(size_t)idx] += sample;
        }
    }
    else
    {
        std::fill(fftWorkBuffer.begin(), fftWorkBuffer.end(), 0.0f);
        for (int bin = 0; bin < numBins; ++bin)
        {
            fftWorkBuffer[(size_t)(bin * 2)] = magnitude[(size_t)bin] * std::cos(phase[(size_t)bin]);
            fftWorkBuffer[(size_t)(bin * 2 + 1)] = magnitude[(size_t)bin] * std::sin(phase[(size_t)bin]);
        }
        fft->performRealOnlyInverseTransform(fftWorkBuffer.data());

        const float olaGain = 1.0f / 1.5f;
        for (int i = 0; i < fftSize; ++i)
        {
            float sample = fftWorkBuffer[(size_t)i] * windowTable[(size_t)i] * olaGain;
            int idx = (outputReadPos + i) % (fftSize * 2);
            outputAccum[(size_t)idx] += sample;
        }
    }
}

void STFTProcessor::getSpectrumData(std::vector<float> &dest) const
{
    const juce::SpinLock::ScopedLockType lock(spectrumLock);
    dest = spectrumForUI;
}
