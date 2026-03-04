#include "SpectralEngine.h"

// ═════════════════════════════════════════════════════════════════════════════
//  SpectralEngine — parameter manager, mode router, front-end bridge.
//  Contains ZERO DSP code; everything is delegated to STFTProcessor + modes.
// ═════════════════════════════════════════════════════════════════════════════

SpectralEngine::SpectralEngine()
{
    vocalMode = std::make_unique<VocalMode>();
    transientMode = std::make_unique<TransientMode>();
    basicMode = std::make_unique<BasicMode>();
}

// ─── Prepare ────────────────────────────────────────────────────────────────
void SpectralEngine::prepare(double sampleRate, int /*maxBlockSize*/, int newFftOrder, bool newHardMode)
{
    stft.prepare(sampleRate, newFftOrder, newHardMode);

    const int fftSize = stft.getFFTSize();
    const int numBins = fftSize / 2 + 1;
    const int hopSize = stft.getHopSize();

    vocalMode->prepare(sampleRate, fftSize, numBins, hopSize);
    transientMode->prepare(sampleRate, fftSize, numBins, hopSize);
    basicMode->prepare(sampleRate, fftSize, numBins, hopSize);

    updateActiveMode();
}

// ─── Reset ──────────────────────────────────────────────────────────────────
void SpectralEngine::reset()
{
    stft.reset();
    vocalMode->reset();
    transientMode->reset();
    basicMode->reset();
}

// ─── Process ────────────────────────────────────────────────────────────────
void SpectralEngine::processBlock(float *data, int numSamples)
{
    updateActiveMode();
    stft.setParameters(buildModeParameters());
    stft.processBlock(data, numSamples);
}

// ─── Mode routing ───────────────────────────────────────────────────────────
void SpectralEngine::updateActiveMode()
{
    const int mode = triggerMode.load();
    switch (mode)
    {
    case 0:
        stft.setMode(vocalMode.get());
        break;
    case 1:
        stft.setMode(transientMode.get());
        break;
    default:
        stft.setMode(basicMode.get());
        break;
    }
}

ModeParameters SpectralEngine::buildModeParameters() const
{
    ModeParameters p;
    p.mfccDistanceThreshold = mfccDistanceThreshold.load();
    p.fluxThreshold = fluxThreshold.load();
    p.similarityThreshold = similarityThreshold.load();
    p.volumeBlend = volumeBlend.load();
    p.waitWindowMs = waitWindowMs.load();
    p.pitchAcceptCents = pitchAcceptCents.load();
    return p;
}

// ─── UI bridge (delegate to STFTProcessor) ──────────────────────────────────
void SpectralEngine::getSpectrumData(std::vector<float> &dest) const { stft.getSpectrumData(dest); }
float SpectralEngine::getLatestDetectedF0Hz() const { return stft.getLatestDetectedF0Hz(); }
float SpectralEngine::getLatestMFCCDistance() const { return stft.getLatestUIMetric(); }
bool SpectralEngine::getLatestMfccTriggered() const { return stft.getLatestUILatch(); }

int SpectralEngine::getFFTSize() const { return stft.getFFTSize(); }
int SpectralEngine::getHopSize() const { return stft.getHopSize(); }
int SpectralEngine::getLatencySamples() const { return stft.getLatencySamples(); }
bool SpectralEngine::isHardMode() const { return stft.isHardMode(); }
