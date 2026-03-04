#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
 * A light, minimal, modern look-and-feel for the Spectral Repeat plugin.
 *
 * Colour palette (light & pastel):
 *   Background   : #F5F5FA  (lavender-white)
 *   Panel        : #EAEAF2
 *   Accent 1     : #7B8CDE  (soft indigo)
 *   Accent 2     : #A78BFA  (soft violet)
 *   Text         : #3C3C50  (dark navy)
 *   Spectrum fill : gradient from accent1 to accent2
 */
class CustomLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CustomLookAndFeel()
    {
        // ── Global colours ──────────────────────────────────────────────
        setColour (juce::ResizableWindow::backgroundColourId, bgColour);
        setColour (juce::Slider::rotarySliderFillColourId,    accent1);
        setColour (juce::Slider::rotarySliderOutlineColourId, panelColour);
        setColour (juce::Slider::thumbColourId,               accent2);
        setColour (juce::Label::textColourId,                 textColour);

        // ── ComboBox ──────────────────────────────────────────────────
        setColour (juce::ComboBox::backgroundColourId,        panelColour);
        setColour (juce::ComboBox::textColourId,              accent1);
        setColour (juce::ComboBox::outlineColourId,           accent1.withAlpha (0.4f));
        setColour (juce::ComboBox::arrowColourId,             accent1);
        setColour (juce::ComboBox::focusedOutlineColourId,    accent1);

        // ── PopupMenu (for ComboBox) ──────────────────────────────────
        setColour (juce::PopupMenu::backgroundColourId,       bgColour);
        setColour (juce::PopupMenu::textColourId,             accent1);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent1.withAlpha (0.2f));
        setColour (juce::PopupMenu::highlightedTextColourId,  accent1);

        // ── ToggleButton ──────────────────────────────────────────────
        setColour (juce::ToggleButton::textColourId,          textColour);
        setColour (juce::ToggleButton::tickColourId,            accent1);
        setColour (juce::ToggleButton::tickDisabledColourId,    panelColour);
    }

    // ── Rotary slider ───────────────────────────────────────────────────
    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        juce::ignoreUnused (slider);

        const float radius   = (float) juce::jmin (width, height) * 0.40f;
        const float centreX  = (float) x + (float) width  * 0.5f;
        const float centreY  = (float) y + (float) height * 0.5f;
        const float toAngle  = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const float lineW    = 3.0f;
        const float arcRadius = radius - lineW * 0.5f;

        // ── Background track ─────────────────────────────────────────────
        juce::Path bgArc;
        bgArc.addCentredArc (centreX, centreY, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (panelColour);
        g.strokePath (bgArc, juce::PathStrokeType (lineW + 2.0f, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));

        // ── Value arc (gradient) ─────────────────────────────────────────
        if (sliderPosProportional > 0.0f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc (centreX, centreY, arcRadius, arcRadius, 0.0f,
                                    rotaryStartAngle, toAngle, true);

            juce::ColourGradient grad (accent1, centreX - radius, centreY,
                                       accent2, centreX + radius, centreY, false);
            g.setGradientFill (grad);
            g.strokePath (valueArc, juce::PathStrokeType (lineW + 1.0f, juce::PathStrokeType::curved,
                                                           juce::PathStrokeType::rounded));
        }

        // ── Thumb dot ────────────────────────────────────────────────────
        const float thumbRadius = 5.0f;
        juce::Point<float> thumbPoint (centreX + arcRadius * std::cos (toAngle - juce::MathConstants<float>::halfPi),
                                       centreY + arcRadius * std::sin (toAngle - juce::MathConstants<float>::halfPi));
        g.setColour (juce::Colours::white);
        g.fillEllipse (thumbPoint.x - thumbRadius, thumbPoint.y - thumbRadius,
                       thumbRadius * 2.0f, thumbRadius * 2.0f);
        g.setColour (accent1);
        g.drawEllipse (thumbPoint.x - thumbRadius, thumbPoint.y - thumbRadius,
                       thumbRadius * 2.0f, thumbRadius * 2.0f, 1.5f);
    }

    // ── Label (below knobs) ─────────────────────────────────────────────
    juce::Font getLabelFont (juce::Label& /*label*/) override
    {
        return juce::Font (13.0f);
    }

    // ── Toggle Button (two modes: square-only and text+tick-right) ─────
    void drawToggleButton (juce::Graphics& g,
                           juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override
    {
        juce::ignoreUnused (shouldDrawButtonAsDown);

        if (button.getButtonText().isEmpty())
        {
            // ── Square-only mode (HARDMODE button) ───────────────────────
            auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
            float cornerSize = 4.0f;

            // Background
            g.setColour (panelColour);
            g.fillRoundedRectangle (bounds, cornerSize);

            // Outline — brighter when highlighted or toggled
            auto outlineColour = button.getToggleState() ? accent1 : accent1.withAlpha (0.4f);
            if (shouldDrawButtonAsHighlighted)
                outlineColour = accent1.withAlpha (0.8f);
            g.setColour (outlineColour);
            g.drawRoundedRectangle (bounds, cornerSize, 1.5f);

            if (button.getToggleState())
            {
                // Draw a centred filled circle as "on" indicator
                auto inner = bounds.reduced (5.0f);
                g.setColour (accent1);
                g.fillRoundedRectangle (inner, 3.0f);
            }
            return;
        }

        // ── Text + tick-on-right mode (Delay Comp button) ───────────
        const float fontSize = 13.0f;
        const float tickWidth = 14.0f;

        // Tick on the right
        auto tickBounds = juce::Rectangle<float> ((float) button.getWidth() - tickWidth,
                                                  ((float) button.getHeight() - tickWidth) * 0.5f,
                                                  tickWidth, tickWidth);

        g.setColour (button.findColour (juce::ToggleButton::textColourId));
        g.setFont (juce::Font (fontSize, juce::Font::bold));

        if (! button.isEnabled())
            g.setOpacity (0.5f);

        // Text on the left, aligned right against the tick box
        g.drawFittedText (button.getButtonText(),
                          0, 0, button.getWidth() - (int) tickWidth - 6, button.getHeight(),
                          juce::Justification::centredRight, 1);

        // Tick background
        g.setColour (button.findColour (juce::ToggleButton::tickDisabledColourId));
        g.fillRoundedRectangle (tickBounds, 3.0f);

        // Tick outline
        g.setColour (button.findColour (juce::ToggleButton::tickColourId));
        g.drawRoundedRectangle (tickBounds, 3.0f, 1.0f);

        if (button.getToggleState())
        {
            // Draw checkmark
            juce::Path tick;
            tick.startNewSubPath (tickBounds.getX() + 3.0f, tickBounds.getCentreY());
            tick.lineTo (tickBounds.getCentreX() - 1.0f, tickBounds.getBottom() - 3.0f);
            tick.lineTo (tickBounds.getRight() - 2.0f, tickBounds.getY() + 3.0f);
            g.strokePath (tick, juce::PathStrokeType (2.0f));
        }
    }

    // ── Colours ─────────────────────────────────────────────────────────
    static inline const juce::Colour bgColour    { 0xFFF5F5FA };
    static inline const juce::Colour panelColour { 0xFFEAEAF2 };
    static inline const juce::Colour accent1     { 0xFF7B8CDE };
    static inline const juce::Colour accent2     { 0xFFA78BFA };
    static inline const juce::Colour textColour  { 0xFF3C3C50 };

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CustomLookAndFeel)
};
