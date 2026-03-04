#include "PluginProcessor.h"
#include "PluginEditor.h"

// ─── Parameter IDs ──────────────────────────────────────────────────────────
static const juce::String kThresholdID = "distanceThreshold";
static const juce::String kFluxThresholdID = "fluxThreshold";
static const juce::String kBasicThresholdID = "basicThreshold";
static const juce::String kVolumeBlendID = "volumeBlend";
static const juce::String kWaitWindowID = "waitWindowMs";
static const juce::String kPitchAcceptID = "pitchAcceptCents";
static const juce::String kFFTSizeID = "fftSize";
static const juce::String kDelayCompID = "delayComp";
static const juce::String kHardModeID = "hardMode";
static const juce::String kTriggerModeID = "triggerMode";

// ─── Parameter layout ───────────────────────────────────────────────────────
juce::AudioProcessorValueTreeState::ParameterLayout SpectralRepeatProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{kThresholdID, 1},
        "Dist Thresh",
        juce::NormalisableRange<float>(0.0f, 50.0f, 0.1f),
        15.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float v, int)
        { return juce::String(v, 1); },
        [](const juce::String &s)
        { return s.getFloatValue(); }));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{kFluxThresholdID, 1},
        "Flux Thresh",
        juce::NormalisableRange<float>(0.0f, 0.8f, 0.001f),
        0.2f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float v, int)
        { return juce::String(v, 3); },
        [](const juce::String &s)
        { return s.getFloatValue(); }));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{kBasicThresholdID, 1},
        "Basic Thresh",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        0.1f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float v, int)
        { return juce::String(1.0f - v, 3); },
        [](const juce::String &s)
        { return 1.0f - s.getFloatValue(); }));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{kVolumeBlendID, 1},
        "Vol Blend",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        0.50f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float v, int)
        { return juce::String(v, 2); },
        [](const juce::String &s)
        { return s.getFloatValue(); }));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{kWaitWindowID, 1},
        "Wait Window",
        juce::NormalisableRange<float>(1.0f, 50.0f, 1.0f),
        30.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float v, int)
        { return juce::String(v, 0); },
        [](const juce::String &s)
        { return s.getFloatValue(); }));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{kPitchAcceptID, 1},
        "Pitch Accept",
        juce::NormalisableRange<float>(5.0f, 80.0f, 1.0f),
        20.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float v, int)
        { return juce::String(v, 0); },
        [](const juce::String &s)
        { return s.getFloatValue(); }));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{kFFTSizeID, 1},
        "FFT Size",
        juce::StringArray{"512", "1024", "2048", "4096"},
        2));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{kDelayCompID, 1},
        "Delay Compensation",
        true));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{kHardModeID, 1},
        "Hard Mode",
        false));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{kTriggerModeID, 1},
        "Trigger Mode",
        juce::StringArray{"Vocal", "Transient", "Basic"},
        2));

    return {params.begin(), params.end()};
}

// ─── Constructor / Destructor ───────────────────────────────────────────────
SpectralRepeatProcessor::SpectralRepeatProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

SpectralRepeatProcessor::~SpectralRepeatProcessor() = default;

int SpectralRepeatProcessor::getSelectedFFTOrder() const
{
    const auto *choice = dynamic_cast<const juce::AudioParameterChoice *>(apvts.getParameter(kFFTSizeID));
    const int index = (choice != nullptr) ? choice->getIndex() : 2;
    return 9 + juce::jlimit(0, 3, index);
}

bool SpectralRepeatProcessor::isDelayCompensationEnabled() const
{
    const auto *toggle = dynamic_cast<const juce::AudioParameterBool *>(apvts.getParameter(kDelayCompID));
    return toggle != nullptr ? toggle->get() : true;
}

bool SpectralRepeatProcessor::isHardModeEnabled() const
{
    const auto *toggle = dynamic_cast<const juce::AudioParameterBool *>(apvts.getParameter(kHardModeID));
    return toggle != nullptr ? toggle->get() : false;
}

void SpectralRepeatProcessor::rebuildEngines()
{
    const int numChannels = getTotalNumInputChannels();
    engines.clear();

    for (int i = 0; i < numChannels; ++i)
    {
        auto engine = std::make_unique<SpectralEngine>();
        engine->prepare(currentSampleRate, currentBlockSize, activeFFTOrder, activeHardMode);
        engines.push_back(std::move(engine));
    }
}

void SpectralRepeatProcessor::applyRuntimeSettings()
{
    const int requestedOrder = getSelectedFFTOrder();
    const bool delayComp = isDelayCompensationEnabled();
    const bool hardMode = isHardModeEnabled();

    bool needRebuild = false;

    if (requestedOrder != activeFFTOrder && isPrepared)
    {
        activeFFTOrder = requestedOrder;
        needRebuild = true;
    }

    if (hardMode != activeHardMode && isPrepared)
    {
        activeHardMode = hardMode;
        needRebuild = true;
    }

    if (needRebuild)
        rebuildEngines();

    if (delayComp != activeDelayCompensation)
        activeDelayCompensation = delayComp;

    const int fftSize = 1 << activeFFTOrder;
    const int hardFadeLen = activeHardMode ? (fftSize / 16) : 0;
    const int hopSize = activeHardMode ? (fftSize - hardFadeLen) : (fftSize / 4);
    const int reportedLatencySamples = activeDelayCompensation ? (fftSize - hopSize) : 0;
    setLatencySamples(reportedLatencySamples);
}

// ─── Prepare / Release ──────────────────────────────────────────────────────
void SpectralRepeatProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlock;
    isPrepared = true;

    activeFFTOrder = getSelectedFFTOrder();
    activeDelayCompensation = isDelayCompensationEnabled();
    activeHardMode = isHardModeEnabled();

    rebuildEngines();
    applyRuntimeSettings();
    wasInputSilent = false;
}

void SpectralRepeatProcessor::releaseResources()
{
    isPrepared = false;
    wasInputSilent = false;

    for (auto &eng : engines)
        eng->reset();
}

bool SpectralRepeatProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    // Support mono or stereo, input == output
    const auto &mainInput = layouts.getMainInputChannelSet();
    const auto &mainOutput = layouts.getMainOutputChannelSet();

    if (mainOutput != mainInput)
        return false;

    if (mainInput != juce::AudioChannelSet::mono() && mainInput != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

// ─── Process ────────────────────────────────────────────────────────────────
void SpectralRepeatProcessor::processBlock(juce::AudioBuffer<float> &buffer,
                                           juce::MidiBuffer & /*midi*/)
{
    juce::ScopedNoDenormals noDenormals;
    applyRuntimeSettings();

    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    constexpr float kSilenceThreshold = 1.0e-5f;
    bool inputIsSilent = true;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        if (buffer.getMagnitude(ch, 0, numSamples) > kSilenceThreshold)
        {
            inputIsSilent = false;
            break;
        }
    }

    if (inputIsSilent)
    {
        if (!wasInputSilent)
        {
            for (auto &eng : engines)
                eng->reset();
            wasInputSilent = true;
        }

        buffer.clear();
        return;
    }

    wasInputSilent = false;

    // Push parameter values to engines
    const float thresh = apvts.getRawParameterValue(kThresholdID)->load();
    const float fluxThresh = apvts.getRawParameterValue(kFluxThresholdID)->load();
    const float basicThresh = 1.0f - apvts.getRawParameterValue(kBasicThresholdID)->load();
    const float blend = apvts.getRawParameterValue(kVolumeBlendID)->load();
    const float windowMs = apvts.getRawParameterValue(kWaitWindowID)->load();
    const float acceptCts = apvts.getRawParameterValue(kPitchAcceptID)->load();
    const int trigMode = [&]() -> int
    {
        const auto *c = dynamic_cast<const juce::AudioParameterChoice *>(apvts.getParameter(kTriggerModeID));
        return c ? c->getIndex() : 0;
    }();

    for (auto &eng : engines)
    {
        eng->setMfccDistanceThreshold(thresh);
        eng->setFluxThreshold(fluxThresh);
        eng->setSimilarityThreshold(basicThresh);
        eng->setVolumeBlend(blend);
        eng->setWaitWindowMs(windowMs);
        eng->setPitchAcceptCents(acceptCts);
        eng->setTriggerMode(trigMode);
    }

    for (int ch = 0; ch < numChannels && ch < (int)engines.size(); ++ch)
        engines[(size_t)ch]->processBlock(buffer.getWritePointer(ch), numSamples);
}

// ─── Editor ─────────────────────────────────────────────────────────────────
bool SpectralRepeatProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor *SpectralRepeatProcessor::createEditor()
{
    return new SpectralRepeatEditor(*this);
}

// ─── Metadata ───────────────────────────────────────────────────────────────
const juce::String SpectralRepeatProcessor::getName() const { return "Spectral Repeat"; }
bool SpectralRepeatProcessor::acceptsMidi() const { return false; }
bool SpectralRepeatProcessor::producesMidi() const { return false; }
bool SpectralRepeatProcessor::isMidiEffect() const { return false; }
double SpectralRepeatProcessor::getTailLengthSeconds() const { return 0.0; }

int SpectralRepeatProcessor::getNumPrograms() { return 1; }
int SpectralRepeatProcessor::getCurrentProgram() { return 0; }
void SpectralRepeatProcessor::setCurrentProgram(int) {}
const juce::String SpectralRepeatProcessor::getProgramName(int) { return {}; }
void SpectralRepeatProcessor::changeProgramName(int, const juce::String &) {}

// ─── State persistence ──────────────────────────────────────────────────────
void SpectralRepeatProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void SpectralRepeatProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

// ─── Plugin instantiation ───────────────────────────────────────────────────
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new SpectralRepeatProcessor();
}
