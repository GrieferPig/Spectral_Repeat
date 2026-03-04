#pragma once

#include <vector>
#include <string>

// ═════════════════════════════════════════════════════════════════════════════
//  Shared types for the mode interface
// ═════════════════════════════════════════════════════════════════════════════

/** Runtime parameters that modes may read. */
struct ModeParameters
{
    float mfccDistanceThreshold = 15.0f;
    float fluxThreshold = 0.2f;
    float similarityThreshold = 0.9f;
    float volumeBlend = 0.5f;
    float waitWindowMs = 30.0f;
    float pitchAcceptCents = 15.0f;
};

/** Per-frame spectral data handed to the mode by the STFT processor. */
struct FrameData
{
    std::vector<float> &magnitude;                // windowed magnitude (modifiable for replacement)
    const std::vector<float> &phase;              // windowed phase
    std::vector<float> &rawMagnitude;             // unwindowed magnitude (hard mode, modifiable)
    const std::vector<float> &rawPhase;           // unwindowed phase (hard mode)
    const std::vector<float> &prevMagnitude;      // previous frame windowed magnitude (after replacement)
    const std::vector<float> &prevRawMagnitude;   // previous frame unwindowed magnitude (after replacement)
    const std::vector<float> &prevInputMagnitude; // previous frame magnitude BEFORE replacement
    float *frameBuffer;                           // windowed time-domain frame samples
    int numBins;
    int fftSize;
    int hopSize;
    double sampleRate;
    bool hardModeActive;
    bool hasPreviousFrame;
};

/** Result of a mode's per-frame analysis. */
struct TriggerResult
{
    bool replaceGate = false;   // replace current spectrum with previous?
    bool commitTrigger = false; // a new "commit" – let the new spectrum through
    float uiMetric = 0.0f;      // mode-specific metric for the UI
    float detectedF0 = 0.0f;    // fundamental frequency (Hz), 0 = none
    bool uiLatch = false;       // set the UI trigger-latch indicator
};

// ═════════════════════════════════════════════════════════════════════════════
//  SpectralMode — uniform interface for all trigger / processing modes
// ═════════════════════════════════════════════════════════════════════════════
class SpectralMode
{
public:
    virtual ~SpectralMode() = default;

    /** Return parameter IDs relevant to this mode (informational). */
    virtual std::vector<std::string> getParameterIds() const = 0;

    /** Prepare internal state – called once per configuration change. */
    virtual void prepare(double sampleRate, int fftSize, int numBins, int hopSize) = 0;

    /** Reset all internal state (silence, etc.). */
    virtual void reset() = 0;

    /** Analyse the frame and decide whether replacement should occur. */
    virtual TriggerResult analyzeFrame(FrameData &data, const ModeParameters &params) = 0;

    /**
     * Perform spectral replacement on the frame.
     * The default implementation applies RMS-scaled magnitude replacement
     * when `trigger.replaceGate` is true.
     */
    virtual void processFrame(FrameData &data, const ModeParameters &params, const TriggerResult &trigger);
};
