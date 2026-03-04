#include "PluginEditor.h"
#include <array>

static constexpr int kWindowW = 480;
static constexpr int kWindowH = 480;

juce::String SpectralRepeatEditor::frequencyToNameAndCents(float frequencyHz)
{
    if (frequencyHz <= 0.0f)
        return "--";

    static constexpr std::array<const char *, 12> noteNames{
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

    const double midiFloat = 69.0 + 12.0 * std::log2((double)frequencyHz / 440.0);
    const int midiNote = juce::roundToInt((float)midiFloat);
    const int cents = juce::roundToInt((float)((midiFloat - (double)midiNote) * 100.0));

    const int noteIndex = ((midiNote % 12) + 12) % 12;
    const int octave = (midiNote / 12) - 1;

    juce::String centsText;
    if (cents > 0)
        centsText = " +" + juce::String(cents) + "¢";
    else if (cents < 0)
        centsText = " " + juce::String(cents) + "¢";
    else
        centsText = " ±0¢";

    return juce::String(noteNames[(size_t)noteIndex]) + juce::String(octave) + centsText;
}

// ─── Constructor ────────────────────────────────────────────────────────────
SpectralRepeatEditor::SpectralRepeatEditor(SpectralRepeatProcessor &p)
    : AudioProcessorEditor(p),
      processorRef(p),
      spectrumDisplay(p)
{
    setLookAndFeel(&customLF);
    setSize(kWindowW, kWindowH);

    // ── Helper lambda for knob setup ─────────────────────────────────────
    auto setupKnob = [this](juce::Slider &knob, juce::Label &nameLabel,
                            juce::Label &valLabel, const juce::String &name)
    {
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        knob.setPopupDisplayEnabled(false, false, this);
        addAndMakeVisible(knob);

        nameLabel.setText(name, juce::dontSendNotification);
        nameLabel.setJustificationType(juce::Justification::centred);
        nameLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::textColour);
        nameLabel.setFont(juce::Font(13.0f, juce::Font::bold));
        addAndMakeVisible(nameLabel);

        valLabel.setJustificationType(juce::Justification::centred);
        valLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::accent1);
        valLabel.setFont(juce::Font(12.0f));
        addAndMakeVisible(valLabel);

        knob.onValueChange = [&knob, &valLabel]()
        {
            valLabel.setText(juce::String(knob.getValue(), 2), juce::dontSendNotification);
        };
    };

    setupKnob(thresholdKnob, thresholdLabel, thresholdValueLabel, "DIST THRESH");
    setupKnob(waitWindowKnob, waitWindowLabel, waitWindowValueLabel, "WINDOW MS");
    setupKnob(pitchAcceptKnob, pitchAcceptLabel, pitchAcceptValueLabel, "PITCH ACC");
    setupKnob(blendKnob, blendLabel, blendValueLabel, "VOL BLEND");

    // Attach to APVTS
    thresholdAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "distanceThreshold", thresholdKnob);
    thresholdAttachMode = 0;
    waitWindowAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "waitWindowMs", waitWindowKnob);
    pitchAcceptAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "pitchAcceptCents", pitchAcceptKnob);
    blendAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "volumeBlend", blendKnob);

    fftSizeCombo.addItemList({"512", "1024", "2048", "4096"}, 1);
    addAndMakeVisible(fftSizeCombo);
    fftAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processorRef.getAPVTS(), "fftSize", fftSizeCombo);

    fftSizeLabel.setText("FFT", juce::dontSendNotification);
    fftSizeLabel.setJustificationType(juce::Justification::centredRight);
    fftSizeLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::accent1.withAlpha(0.7f));
    fftSizeLabel.setFont(juce::Font(13.0f, juce::Font::bold));
    addAndMakeVisible(fftSizeLabel);

    delayCompToggle.setButtonText("Delay Comp");
    delayCompToggle.setColour(juce::ToggleButton::textColourId, CustomLookAndFeel::accent1.withAlpha(0.7f));
    addAndMakeVisible(delayCompToggle);
    delayCompAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processorRef.getAPVTS(), "delayComp", delayCompToggle);

    // ── Hard Mode toggle (centred square button between knobs) ───────────
    hardModeToggle.setButtonText("");
    hardModeToggle.setColour(juce::ToggleButton::textColourId, CustomLookAndFeel::accent1);
    hardModeToggle.setColour(juce::ToggleButton::tickColourId, CustomLookAndFeel::accent1);
    addAndMakeVisible(hardModeToggle);
    hardModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processorRef.getAPVTS(), "hardMode", hardModeToggle);

    hardModeLabel.setText("HARDMODE", juce::dontSendNotification);
    hardModeLabel.setJustificationType(juce::Justification::centred);
    hardModeLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::textColour);
    hardModeLabel.setFont(juce::Font(11.0f, juce::Font::bold));
    addAndMakeVisible(hardModeLabel);

    triggerModeCombo.addItemList({"Vocal", "Transient", "Basic"}, 1);
    addAndMakeVisible(triggerModeCombo);
    triggerModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processorRef.getAPVTS(), "triggerMode", triggerModeCombo);

    triggerModeLabel.setText("MODE", juce::dontSendNotification);
    triggerModeLabel.setJustificationType(juce::Justification::centredRight);
    triggerModeLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::accent1.withAlpha(0.7f));
    triggerModeLabel.setFont(juce::Font(13.0f, juce::Font::bold));
    addAndMakeVisible(triggerModeLabel);

    f0Label.setText("F0: --", juce::dontSendNotification);
    f0Label.setJustificationType(juce::Justification::centred);
    f0Label.setColour(juce::Label::textColourId, CustomLookAndFeel::accent1);
    f0Label.setFont(juce::Font(14.0f, juce::Font::bold));
    addAndMakeVisible(f0Label);

    mfccDistanceLabel.setText("MFCC Dist: 0.00", juce::dontSendNotification);
    mfccDistanceLabel.setJustificationType(juce::Justification::centred);
    mfccDistanceLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::textColour.withAlpha(0.85f));
    mfccDistanceLabel.setFont(juce::Font(13.0f));
    addAndMakeVisible(mfccDistanceLabel);

    mfccTriggerLabel.setText("", juce::dontSendNotification);
    mfccTriggerLabel.setJustificationType(juce::Justification::centred);
    mfccTriggerLabel.setColour(juce::Label::textColourId, CustomLookAndFeel::accent1);
    mfccTriggerLabel.setFont(juce::Font(13.0f, juce::Font::bold));
    addAndMakeVisible(mfccTriggerLabel);

    // Trigger initial value display
    thresholdValueLabel.setText(juce::String(thresholdKnob.getValue(), 1), juce::dontSendNotification);
    waitWindowValueLabel.setText(juce::String(waitWindowKnob.getValue(), 0), juce::dontSendNotification);
    pitchAcceptValueLabel.setText(juce::String(pitchAcceptKnob.getValue(), 0), juce::dontSendNotification);
    blendValueLabel.setText(juce::String(blendKnob.getValue(), 2), juce::dontSendNotification);

    addAndMakeVisible(spectrumDisplay);
    startTimerHz(30);
}

SpectralRepeatEditor::~SpectralRepeatEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void SpectralRepeatEditor::timerCallback()
{
    // ── Read mode / bypass state from APVTS ──────────────────────────────────
    const auto *modeParam = dynamic_cast<const juce::AudioParameterChoice *>(
        processorRef.getAPVTS().getParameter("triggerMode"));
    const int mode = modeParam ? modeParam->getIndex() : 0;
    const bool isVocal = (mode == 0);
    const bool isTransient = (mode == 1);
    const bool isBasic = (mode == 2);

    // Rebind threshold knob to mode-specific parameter so range is correct.
    if (mode != thresholdAttachMode)
    {
        thresholdAttach.reset();
        thresholdAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getAPVTS(),
            isTransient ? "fluxThreshold" : (isBasic ? "basicThreshold" : "distanceThreshold"),
            thresholdKnob);
        thresholdAttachMode = mode;
    }

    // ── Dynamic label for threshold knob ──────────────────────────────────────
    thresholdLabel.setText(isTransient ? "FLUX THRESH" : (isBasic ? "SIM THRESH" : "DIST THRESH"), juce::dontSendNotification);

    // Keep knob value labels continuously in sync and mode-formatted.
    const float thresholdDisplayValue = isBasic ? (1.0f - (float)thresholdKnob.getValue())
                                                : (float)thresholdKnob.getValue();
    thresholdValueLabel.setText(juce::String(thresholdDisplayValue, (isTransient || isBasic) ? 3 : 1), juce::dontSendNotification);
    waitWindowValueLabel.setText(juce::String(waitWindowKnob.getValue(), 0), juce::dontSendNotification);
    pitchAcceptValueLabel.setText(juce::String(pitchAcceptKnob.getValue(), 0), juce::dontSendNotification);
    blendValueLabel.setText(juce::String(blendKnob.getValue(), 2), juce::dontSendNotification);

    // ── Grey-out rules ────────────────────────────────────────────────────────
    // Basic mode doesn't use wait window / pitch / bypass controls.
    const bool waitWindowEnabled = isTransient;
    waitWindowKnob.setEnabled(waitWindowEnabled);
    waitWindowLabel.setEnabled(waitWindowEnabled);
    waitWindowValueLabel.setEnabled(waitWindowEnabled);

    // Pitch Acc is used only in vocal mode.
    const bool pitchAccEnabled = isVocal;
    pitchAcceptKnob.setEnabled(pitchAccEnabled);
    pitchAcceptLabel.setEnabled(pitchAccEnabled);
    pitchAcceptValueLabel.setEnabled(pitchAccEnabled);

    // ── Distance / flux display ───────────────────────────────────────────────
    const float metricValue = processorRef.getLatestMFCCDistance(0);
    mfccDistanceLabel.setText(
        (isTransient ? "Flux: " : (isBasic ? "Similarity: " : "MFCC Dist: ")) + juce::String(metricValue, 2),
        juce::dontSendNotification);

    const bool triggered = processorRef.getLatestMfccTriggered(0);
    if (triggered)
    {
        mfccTriggerLabel.setText("CHANGE TRIGGERED  (" + juce::String(metricValue, 2) + ")",
                                 juce::dontSendNotification);
        mfccTriggerLabel.setColour(juce::Label::textColourId, juce::Colours::orange);
    }
    else
    {
        mfccTriggerLabel.setText("", juce::dontSendNotification);
    }

    // ── F0 display ────────────────────────────────────────────────────────────
    if (isTransient)
    {
        f0Label.setText("F0: N/A (transient mode)", juce::dontSendNotification);
        return;
    }
    if (isBasic)
    {
        f0Label.setText("F0: N/A (basic mode)", juce::dontSendNotification);
        return;
    }

    const float f0Hz = processorRef.getLatestDetectedF0Hz(0);
    if (f0Hz <= 0.0f)
    {
        f0Label.setText("F0: --", juce::dontSendNotification);
        return;
    }

    const juce::String frequencyText = juce::String(f0Hz, 1) + " Hz";
    const juce::String pitchText = frequencyToNameAndCents(f0Hz);
    f0Label.setText("F0: " + frequencyText + " (" + pitchText + ")", juce::dontSendNotification);
}

// ─── Paint ──────────────────────────────────────────────────────────────────
void SpectralRepeatEditor::paint(juce::Graphics &g)
{
    // Full background
    g.fillAll(CustomLookAndFeel::bgColour);

    // Title
    g.setColour(CustomLookAndFeel::textColour);
    g.setFont(juce::Font(20.0f, juce::Font::bold));
    g.drawText("SPECTRAL REPEAT", getLocalBounds().removeFromTop(40),
               juce::Justification::centred);
}

// ─── Resized ────────────────────────────────────────────────────────────────
void SpectralRepeatEditor::resized()
{
    auto area = getLocalBounds().withTrimmedLeft(16).withTrimmedRight(16).withTrimmedTop(16).withTrimmedBottom(6);

    // Title area
    area.removeFromTop(16);

    // ── Spectrum display (top section) ───────────────────────────────────
    auto specArea = area.removeFromTop(180);
    spectrumDisplay.setBounds(specArea);

    area.removeFromTop(8);
    f0Label.setBounds(area.removeFromTop(22));
    area.removeFromTop(2);
    mfccDistanceLabel.setBounds(area.removeFromTop(18));
    area.removeFromTop(2);
    mfccTriggerLabel.setBounds(area.removeFromTop(18));
    area.removeFromTop(2);

    // ── Knobs row (middle-bottom section) ────────────────────────────────
    auto bottomArea = area.removeFromBottom(20); // Bottom control strip
    area.removeFromBottom(24);                   // More space between knobs and bottom corners

    auto knobArea = area;
    const int centreColW = 50;
    const int sideW = (knobArea.getWidth() - centreColW) / 2;
    const int knobColW = sideW / 2;
    const int knobSize = 75;

    auto leftCol1 = knobArea.removeFromLeft(knobColW);
    auto leftCol2 = knobArea.removeFromLeft(knobColW);
    auto centreCol = knobArea.removeFromLeft(centreColW);
    auto rightCol1 = knobArea.removeFromLeft(knobColW);
    auto rightCol2 = knobArea;

    auto layoutKnob = [knobSize](juce::Slider &knob, juce::Label &lbl, juce::Label &valLbl, juce::Rectangle<int> col)
    {
        lbl.setBounds(col.removeFromTop(18));
        auto kArea = col.removeFromTop(knobSize);
        knob.setBounds(kArea.withSizeKeepingCentre(knobSize, knobSize));
        valLbl.setBounds(col.removeFromTop(18));
    };

    layoutKnob(thresholdKnob, thresholdLabel, thresholdValueLabel, leftCol1);
    layoutKnob(waitWindowKnob, waitWindowLabel, waitWindowValueLabel, leftCol2);
    layoutKnob(pitchAcceptKnob, pitchAcceptLabel, pitchAcceptValueLabel, rightCol1);
    layoutKnob(blendKnob, blendLabel, blendValueLabel, rightCol2);

    // HARDMODE button (centred between knobs)
    {
        const int btnSize = 22;
        int centreY = thresholdKnob.getBounds().getCentreY();
        hardModeLabel.setBounds(centreCol.getX(), centreY - btnSize / 2 - 16, centreColW, 14);
        int btnX = centreCol.getX() + (centreColW - btnSize) / 2;
        hardModeToggle.setBounds(btnX, centreY - btnSize / 2, btnSize, btnSize);
    }

    // Bottom strip (FFT on left, Delay Comp on right, placed into the corners)
    auto leftBottom = bottomArea.removeFromLeft(bottomArea.getWidth() / 2);
    auto rightBottom = bottomArea;

    // FFT Combo with label, placed in the far left corner
    auto fftArea = leftBottom.removeFromLeft(116);
    fftSizeLabel.setBounds(fftArea.removeFromLeft(32));
    fftSizeCombo.setBounds(fftArea);

    // Mode selector (Vocal / Transient)
    leftBottom.removeFromLeft(8);
    triggerModeLabel.setBounds(leftBottom.removeFromLeft(40));
    triggerModeCombo.setBounds(leftBottom.removeFromLeft(84));

    // Delay Comp toggle in the right corner
    delayCompToggle.setBounds(rightBottom.removeFromRight(116));
}
