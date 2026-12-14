#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace apex::ui
{

namespace Colors
{
    inline const juce::Colour background    { 0xFF0F1218 };
    inline const juce::Colour panelBg       { 0xFF171C26 };
    inline const juce::Colour panelBorder   { 0xFF262E3D };
    inline const juce::Colour textPrimary   { 0xFFF1F5F9 };
    inline const juce::Colour textSecondary { 0xFF94A3B8 };
    inline const juce::Colour accentCyan    { 0xFF38BDF8 };
    inline const juce::Colour accentAmber   { 0xFFF59E0B };
    inline const juce::Colour accentViolet  { 0xFFA78BFA };
    inline const juce::Colour accentGreen   { 0xFF10B981 };
    inline const juce::Colour accentRed     { 0xFFEF4444 };
    inline const juce::Colour meterTrack    { 0xFF0B0E13 };
} // namespace Colors

class ApexLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    ApexLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Colors::background);
        setColour(juce::ComboBox::backgroundColourId, Colors::panelBg);
        setColour(juce::ComboBox::outlineColourId, Colors::panelBorder);
        setColour(juce::ComboBox::textColourId, Colors::textPrimary);
        setColour(juce::ComboBox::arrowColourId, Colors::textSecondary);
        setColour(juce::PopupMenu::backgroundColourId, Colors::panelBg);
        setColour(juce::PopupMenu::textColourId, Colors::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Colors::accentCyan.withAlpha(0.25f));
        setColour(juce::TextButton::buttonColourId, Colors::panelBg);
        setColour(juce::TextButton::buttonOnColourId, Colors::accentCyan.withAlpha(0.25f));
        setColour(juce::TextButton::textColourOffId, Colors::textSecondary);
        setColour(juce::TextButton::textColourOnId, Colors::textPrimary);
    }

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(6.0f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float lineW = juce::jmax(3.0f, radius * 0.11f);
        const float arcRadius = radius - lineW * 0.5f;

        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
        if (accent.isTransparent())
            accent = Colors::accentCyan;

        // Track arc
        juce::Path trackArc;
        trackArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius,
                               0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(Colors::meterTrack);
        g.strokePath(trackArc, juce::PathStrokeType(lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active value arc
        if (sliderPosProportional > 0.001f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius,
                                   0.0f, rotaryStartAngle, angle, true);
            g.setColour(accent);
            g.strokePath(valueArc, juce::PathStrokeType(lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Inner knob body
        const float knobRadius = arcRadius - lineW * 1.15f;
        if (knobRadius > 4.0f)
        {
            g.setColour(Colors::panelBg.brighter(0.06f));
            g.fillEllipse(centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

            g.setColour(Colors::panelBorder);
            g.drawEllipse(centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f, 1.2f);

            // Pointer line
            juce::Path pointer;
            const float pointerLen = knobRadius * 0.68f;
            pointer.addRoundedRectangle(-1.5f, -pointerLen, 3.0f, pointerLen * 0.55f, 1.5f);
            pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
            g.setColour(Colors::textPrimary);
            g.fillPath(pointer);
        }
    }

    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool /*shouldDrawButtonAsDown*/) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(2.0f);
        const bool isOn = button.getToggleState();

        auto activeColor = button.findColour(juce::ToggleButton::tickColourId);
        if (activeColor.isTransparent())
            activeColor = Colors::accentCyan;

        g.setColour(isOn ? activeColor.withAlpha(0.22f) : Colors::meterTrack);
        g.fillRoundedRectangle(bounds, 5.0f);

        g.setColour(isOn ? activeColor : (shouldDrawButtonAsHighlighted ? Colors::textSecondary : Colors::panelBorder));
        g.drawRoundedRectangle(bounds, 5.0f, 1.2f);

        g.setColour(isOn ? Colors::textPrimary : Colors::textSecondary);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawFittedText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, 1);
    }
};

} // namespace apex::ui
