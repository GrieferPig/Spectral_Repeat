#include "SpectralMode.h"
#include "SpectralUtils.h"

void SpectralMode::processFrame(FrameData &data, const ModeParameters &params, const TriggerResult &trigger)
{
    if (!trigger.replaceGate)
        return;

    SpectralUtils::performSpectralReplacement(
        data.magnitude, data.prevMagnitude, data.numBins, params.volumeBlend);

    if (data.hardModeActive)
        SpectralUtils::performSpectralReplacement(
            data.rawMagnitude, data.prevRawMagnitude, data.numBins, params.volumeBlend);
}
