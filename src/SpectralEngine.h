#pragma once

#include "STFTProcessor.h"
#include "VocalMode.h"
#include "TransientMode.h"
#include "BasicMode.h"
#include <vector>
#include <atomic>
#include <memory>

/**
 * SpectralEngine — parameter manager, mode router and front-end bridge.
 *
 * Contains ZERO DSP code.  All signal processing is delegated to
 * STFTProcessor, and trigger / replacement logic lives in the three
 * SpectralMode implementations (VocalMode, TransientMode, BasicMode).
 */
class SpectralEngine
{
public:
    SpectralEngine();
    ~SpectralEngine() = default;

    /** Call once when sample rate / block size change. */
    void prepare(double sampleRate, int maxBlockSize, int newFftOrder, bool newHardMode = false);

    /** Reset all internal state (buffers etc.) */
    void reset();

    /** Process a block of mono audio in-place. */
    void processBlock(float *data, int numSamples);

    // ── Parameters ──────────────────────────────────────────────────────────
    void setMfccDistanceThreshold(float t) { mfccDistanceThreshold.store(t); }
    void setFluxThreshold(float t) { fluxThreshold.store(t); }
    void setSimilarityThreshold(float t) { similarityThreshold.store(t); }
    void setVolumeBlend(float v) { volumeBlend.store(v); }
    void setWaitWindowMs(float ms) { waitWindowMs.store(ms); }
    void setPitchAcceptCents(float c) { pitchAcceptCents.store(c); }
    void setTriggerMode(int m) { triggerMode.store(m); }

    float getMfccDistanceThreshold() const { return mfccDistanceThreshold.load(); }
    float getFluxThreshold() const { return fluxThreshold.load(); }
    float getSimilarityThreshold() const { return similarityThreshold.load(); }
    float getVolumeBlend() const { return volumeBlend.load(); }
    float getWaitWindowMs() const { return waitWindowMs.load(); }
    float getPitchAcceptCents() const { return pitchAcceptCents.load(); }
    int getTriggerMode() const { return triggerMode.load(); }

    // ── Spectrum data for UI ────────────────────────────────────────────────
    void getSpectrumData(std::vector<float> &dest) const;
    float getLatestDetectedF0Hz() const;
    float getLatestMFCCDistance() const;
    bool getLatestMfccTriggered() const;

    int getFFTSize() const;
    int getHopSize() const;
    int getLatencySamples() const;
    bool isHardMode() const;

private:
    // ── STFT processor (all DSP lives here) ─────────────────────────────────
    STFTProcessor stft;

    // ── Mode instances ──────────────────────────────────────────────────────
    std::unique_ptr<VocalMode> vocalMode;
    std::unique_ptr<TransientMode> transientMode;
    std::unique_ptr<BasicMode> basicMode;

    // ── Thread-safe parameters ──────────────────────────────────────────────
    std::atomic<float> mfccDistanceThreshold{15.0f};
    std::atomic<float> fluxThreshold{0.2f};
    std::atomic<float> similarityThreshold{0.9f};
    std::atomic<float> volumeBlend{0.5f};
    std::atomic<float> waitWindowMs{30.0f};
    std::atomic<float> pitchAcceptCents{15.0f};
    std::atomic<int> triggerMode{0}; // 0 = vocal, 1 = transient, 2 = basic

    // ── Helpers ─────────────────────────────────────────────────────────────
    void updateActiveMode();
    ModeParameters buildModeParameters() const;
};
