#pragma once

#include "BinaryData.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>

namespace apex::ui
{

namespace Colors
{
    // Don - Key Audio: Classic Rack Hardware Design System
    inline const juce::Colour bgCanvas        { 0xFF121212 }; // --bg-canvas
    inline const juce::Colour chassisPrimary  { 0xFF3B5D7A }; // --chassis-primary (Azul Pultec Clasico)
    inline const juce::Colour chassisAltBrand { 0xFF0858B0 }; // --chassis-alt-brand (Azul Don-Key opcional)
    inline const juce::Colour chassisDarkEdge { 0xFF1E3244 }; // --chassis-dark-edge
    inline const juce::Colour chassisHighlight{ 0xFF4D7496 }; // --chassis-highlight
    inline const juce::Colour panelInset      { 0xFF16202A }; // --panel-inset

    // Controles y Perillas
    inline const juce::Colour knobBody        { 0xFF1A1A1A }; // --knob-body
    inline const juce::Colour knobCap         { 0xFF262626 }; // --knob-cap
    inline const juce::Colour knobIndMain     { 0xFFE8ECF0 }; // --knob-indicator-main
    inline const juce::Colour knobIndAccent   { 0xFFE07A3F }; // --knob-indicator-accent
    inline const juce::Colour buttonSurface   { 0xFF23272E }; // --button-surface
    inline const juce::Colour readoutBg       { 0xFF11161D }; // --readout-bg

    // Medición y Estados
    inline const juce::Colour vuBgLight       { 0xFFF2C572 }; // --vu-bg-light
    inline const juce::Colour vuBgShadow      { 0xFFC9963E }; // --vu-bg-shadow
    inline const juce::Colour vuNeedle        { 0xFF1C1C1C }; // --vu-needle
    inline const juce::Colour vuDanger        { 0xFFD93829 }; // --vu-danger
    inline const juce::Colour ledPowerOn      { 0xFFFF4D36 }; // --led-power-on

    // Tipografía y Líneas
    inline const juce::Colour textPrimary     { 0xFFE8ECF0 }; // --text-primary
    inline const juce::Colour textSecondary   { 0xFFB0BECA }; // --text-secondary
    inline const juce::Colour borderDivider   { 0x735C7D99 }; // rgba(92, 125, 153, 0.45)

    // Aliases for compatibility
    inline const juce::Colour background      { 0xFF3B5D7A };
    inline const juce::Colour panelBg         { 0xFF16202A };
    inline const juce::Colour meterTrack      { 0xFF11161D };
    inline const juce::Colour panelBorder     { 0x735C7D99 };
    inline const juce::Colour textIceBlue     { 0xFFB0BECA };
    inline const juce::Colour accentOrange    { 0xFFE07A3F };
    inline const juce::Colour accentYellow    { 0xFFF2C572 };
} // namespace Colors

inline void drawHardwareButtonSurface(juce::Graphics& g,
                                      juce::Rectangle<float> bounds,
                                      float cornerRadius,
                                      bool isHighlighted,
                                      bool isDown)
{
    g.setColour(Colors::panelInset);
    g.fillRoundedRectangle(bounds, cornerRadius + 0.5f);

    auto body = bounds.reduced(1.3f);
    const auto topCol = isDown ? Colors::readoutBg : (isHighlighted ? Colors::buttonSurface.brighter(0.14f) : Colors::buttonSurface.brighter(0.06f));
    const auto botCol = isDown ? Colors::bgCanvas : Colors::readoutBg;

    juce::ColourGradient grad(topCol, body.getX(), body.getY(),
                              botCol, body.getX(), body.getBottom(), false);
    grad.addColour(0.55, Colors::buttonSurface);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(body, cornerRadius);

    g.setColour(isHighlighted ? Colors::textSecondary.withAlpha(0.60f) : Colors::borderDivider);
    g.drawRoundedRectangle(body, cornerRadius, 1.0f);

    // Subtle top bevel highlight
    g.setColour(Colors::textPrimary.withAlpha(isDown ? 0.04f : 0.14f));
    g.drawHorizontalLine(juce::roundToInt(body.getY() + 1.1f),
                         body.getX() + 4.0f, body.getRight() - 4.0f);
}

inline void drawRackScrew(juce::Graphics& g, float cx, float cy, float r)
{
    // Recessed dark chassis washer
    g.setColour(Colors::chassisDarkEdge.withAlpha(0.90f));
    g.fillEllipse(cx - (r + 2.2f), cy - (r + 2.2f), (r + 2.2f) * 2.0f, (r + 2.2f) * 2.0f);

    // Metallic dark hardware screw head
    juce::ColourGradient screwGrad(Colors::buttonSurface.brighter(0.18f), cx - r, cy - r,
                                   Colors::readoutBg, cx + r, cy + r, false);
    g.setGradientFill(screwGrad);
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);

    g.setColour(Colors::borderDivider);
    g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 1.0f);

    // Dark angled slot
    g.setColour(Colors::bgCanvas);
    g.drawLine(cx - r * 0.62f, cy - r * 0.34f, cx + r * 0.62f, cy + r * 0.34f, 1.8f);
}

inline void drawDonKeyPultecLogo(juce::Graphics& g,
                                 float cx,
                                 float topY,
                                 const juce::Font& nameFont,
                                 const juce::Font& audioFont)
{
    constexpr float barW = 2.6f;
    constexpr float gap = 1.5f;
    constexpr std::array<float, 5> barH { 17.0f, 16.0f, 13.5f, 10.5f, 7.5f };
    constexpr std::array<float, 5> barOff { 0.0f, 2.0f, 5.0f, 9.0f, 12.0f };

    for (int i = 0; i < 5; ++i)
    {
        const float lx = cx - static_cast<float>(5 - i) * (barW + gap);
        g.setColour(Colors::knobIndAccent);
        g.fillRoundedRectangle(lx, topY + barOff[static_cast<std::size_t>(i)], barW, barH[static_cast<std::size_t>(i)], 1.0f);

        const int ri = 4 - i;
        const float rx = cx + static_cast<float>(i) * (barW + gap) + 1.2f;
        const float rh = barH[static_cast<std::size_t>(ri)];
        const float ry = topY + barOff[static_cast<std::size_t>(ri)];
        g.setColour(Colors::vuBgLight);
        g.fillRoundedRectangle(rx, ry, barW, rh, 1.0f);

        if (i == 0)
        {
            g.setColour(Colors::textPrimary);
            g.fillRoundedRectangle(rx, ry, barW, rh * 0.52f, 1.0f);
        }
    }

    g.setColour(Colors::textPrimary);
    g.setFont(nameFont);
    g.drawText("Don - Key", juce::roundToInt(cx - 38.0f), juce::roundToInt(topY + 20.0f), 76, 13,
               juce::Justification::centred, false);

    g.setColour(Colors::textSecondary);
    g.setFont(audioFont);
    g.drawText("A U D I O", juce::roundToInt(cx - 38.0f), juce::roundToInt(topY + 33.0f), 76, 10,
               juce::Justification::centred, false);
}

inline void drawRecessedGlassPanel(juce::Graphics& g, juce::Rectangle<float> bounds, float corner = 6.0f)
{
    g.setColour(Colors::panelInset);
    g.fillRoundedRectangle(bounds, corner);

    auto inner = bounds.reduced(1.0f);
    juce::ColourGradient bgGrad(Colors::panelInset, inner.getX(), inner.getY(),
                                Colors::readoutBg, inner.getX(), inner.getBottom(), false);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(inner, corner - 1.0f);

    g.setColour(Colors::borderDivider);
    g.drawRoundedRectangle(bounds.reduced(0.5f), corner, 1.0f);

    // Subtle upper-half glass sheen
    auto glass = inner.withHeight(inner.getHeight() * 0.48f);
    juce::ColourGradient glassGrad(Colors::textPrimary.withAlpha(0.045f), glass.getX(), glass.getY(),
                                   Colors::textPrimary.withAlpha(0.0f), glass.getX(), glass.getBottom(), false);
    g.setGradientFill(glassGrad);
    g.fillRoundedRectangle(glass, corner - 1.0f);
}

class ApexLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    ApexLookAndFeel()
    {
        montserratBold_ = juce::Typeface::createSystemTypefaceFor(BinaryData::MontserratBold_ttf,
                                                                  BinaryData::MontserratBold_ttfSize);
        interRegular_ = juce::Typeface::createSystemTypefaceFor(BinaryData::InterRegular_ttf,
                                                                BinaryData::InterRegular_ttfSize);
        interSemiBold_ = juce::Typeface::createSystemTypefaceFor(BinaryData::InterSemiBold_ttf,
                                                                 BinaryData::InterSemiBold_ttfSize);

        setColour(juce::ResizableWindow::backgroundColourId, Colors::chassisPrimary);
        setColour(juce::ComboBox::backgroundColourId, Colors::buttonSurface);
        setColour(juce::ComboBox::outlineColourId, Colors::borderDivider);
        setColour(juce::ComboBox::textColourId, Colors::textPrimary);
        setColour(juce::ComboBox::arrowColourId, Colors::textPrimary);
        setColour(juce::PopupMenu::backgroundColourId, Colors::readoutBg);
        setColour(juce::PopupMenu::textColourId, Colors::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Colors::knobIndAccent.withAlpha(0.30f));
        setColour(juce::PopupMenu::highlightedTextColourId, Colors::textPrimary);
        setColour(juce::TextButton::buttonColourId, Colors::buttonSurface);
        setColour(juce::TextButton::buttonOnColourId, Colors::buttonSurface);
        setColour(juce::TextButton::textColourOffId, Colors::textPrimary);
        setColour(juce::TextButton::textColourOnId, Colors::textPrimary);
        setColour(juce::ToggleButton::textColourId, Colors::textPrimary);
        setColour(juce::ToggleButton::tickColourId, Colors::ledPowerOn);
    }

    juce::Font makeTitleFont(float size, float tracking = 0.0f) const
    {
        if (montserratBold_ != nullptr)
            return juce::Font(juce::FontOptions(montserratBold_).withHeight(size).withKerningFactor(tracking));
        return juce::Font(juce::FontOptions(size, juce::Font::bold).withKerningFactor(tracking));
    }

    juce::Font makeUiFont(float size, bool semiBold = false, float tracking = 0.0f) const
    {
        const auto& tf = semiBold ? interSemiBold_ : interRegular_;
        if (tf != nullptr)
            return juce::Font(juce::FontOptions(tf).withHeight(size).withKerningFactor(tracking));
        return juce::Font(juce::FontOptions(size, semiBold ? juce::Font::bold : juce::Font::plain).withKerningFactor(tracking));
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        return makeUiFont(juce::jmin(12.2f, static_cast<float>(buttonHeight) * 0.43f), true, 0.04f);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return makeUiFont(11.8f, true);
    }

    juce::Font getLabelFont(juce::Label& label) override
    {
        const float h = label.getFont().getHeight();
        const bool bold = label.getFont().isBold();
        return makeUiFont(h > 1.0f ? h : 11.5f, bold);
    }

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(5.0f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const bool isLarge = radius >= 36.0f;

        // 1. Scale ticks (endpoints: --knob-indicator-accent, center 12h: --vu-bg-light, others: --text-primary)
        constexpr int kNumTicks = 11;
        const float tickInner = radius * 0.85f;
        const float tickOuter = radius * 0.99f;
        for (int i = 0; i < kNumTicks; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(kNumTicks - 1);
            const float a = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle) - juce::MathConstants<float>::halfPi;
            const bool isExtreme = (i == 0 || i == kNumTicks - 1);
            const bool isCenter = (i == kNumTicks / 2);

            g.setColour(isExtreme ? Colors::knobIndAccent
                                  : (isCenter ? Colors::vuBgLight : Colors::textPrimary.withAlpha(0.78f)));
            const float thick = isLarge ? ((isExtreme || isCenter) ? 2.1f : 1.4f) : 1.3f;
            g.drawLine(cx + std::cos(a) * tickInner, cy + std::sin(a) * tickInner,
                       cx + std::cos(a) * tickOuter, cy + std::sin(a) * tickOuter, thick);
        }

        const float knobR = radius * 0.78f;

        // 2. Soft drop shadow onto the classic Pultec chassis
        g.setColour(Colors::chassisDarkEdge.withAlpha(0.62f));
        g.fillEllipse(cx - knobR + 2.2f, cy - knobR + 4.8f, knobR * 2.0f, knobR * 2.0f);

        // 3. Fluted / knurled skirt (--knob-body #1a1a1a)
        const int flutes = isLarge ? 12 : 10;
        const float fluteDepth = isLarge ? 2.2f : 1.5f;
        const int steps = flutes * 8;
        juce::Path skirtPath;
        for (int i = 0; i <= steps; ++i)
        {
            const float theta = angle + (static_cast<float>(i) / static_cast<float>(steps)) * juce::MathConstants<float>::twoPi;
            const float wave = 0.5f + 0.5f * std::cos(static_cast<float>(flutes) * (theta - angle));
            const float r = knobR - fluteDepth * (1.0f - wave);
            const float px = cx + std::cos(theta) * r;
            const float py = cy + std::sin(theta) * r;
            if (i == 0)
                skirtPath.startNewSubPath(px, py);
            else
                skirtPath.lineTo(px, py);
        }
        skirtPath.closeSubPath();

        juce::ColourGradient skirtGrad(Colors::knobCap.brighter(0.08f), cx - knobR * 0.4f, cy - knobR * 0.5f,
                                       Colors::bgCanvas, cx, cy + knobR * 0.6f, true);
        g.setGradientFill(skirtGrad);
        g.fillPath(skirtPath);
        g.setColour(Colors::borderDivider);
        g.strokePath(skirtPath, juce::PathStrokeType(1.0f));

        // 4. Satin dome (--knob-body #1a1a1a)
        const float bodyR = knobR * 0.84f;
        juce::ColourGradient bodyGrad(Colors::knobCap, cx - bodyR * 0.4f, cy - bodyR * 0.4f,
                                      Colors::knobBody, cx, cy + bodyR * 0.7f, true);
        g.setGradientFill(bodyGrad);
        g.fillEllipse(cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        // 5. Center cap (--knob-cap #262626)
        const float capR = bodyR * 0.76f;
        juce::ColourGradient capGrad(Colors::knobCap.brighter(0.10f), cx - capR * 0.35f, cy - capR * 0.35f,
                                     Colors::knobBody, cx, cy + capR * 0.7f, true);
        g.setGradientFill(capGrad);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        if (isLarge)
        {
            const float centerR = capR * 0.42f;
            juce::ColourGradient cenGrad(Colors::buttonSurface.brighter(0.12f), cx - centerR, cy - centerR,
                                         Colors::knobBody, cx + centerR, cy + centerR, false);
            g.setGradientFill(cenGrad);
            g.fillEllipse(cx - centerR, cy - centerR, centerR * 2.0f, centerR * 2.0f);
            g.setColour(Colors::borderDivider);
            g.drawEllipse(cx - centerR, cy - centerR, centerR * 2.0f, centerR * 2.0f, 0.9f);
        }

        // 6. Indicator pointer (uses rotarySliderFillColourId: --knob-indicator-main or --knob-indicator-accent)
        auto pointerCol = slider.findColour(juce::Slider::rotarySliderFillColourId);
        if (pointerCol.isTransparent())
            pointerCol = Colors::knobIndMain;

        const float pAngle = angle - juce::MathConstants<float>::halfPi;
        const float pStart = isLarge ? capR * 0.46f : capR * 0.22f;
        const float pEnd = bodyR * 0.94f;
        const float x1 = cx + std::cos(pAngle) * pStart;
        const float y1 = cy + std::sin(pAngle) * pStart;
        const float x2 = cx + std::cos(pAngle) * pEnd;
        const float y2 = cy + std::sin(pAngle) * pEnd;

        g.setColour(Colors::bgCanvas.withAlpha(0.80f));
        g.drawLine(x1 + 0.8f, y1 + 1.1f, x2 + 0.8f, y2 + 1.1f, isLarge ? 3.4f : 2.5f);
        g.setColour(slider.isEnabled() ? pointerCol : Colors::textSecondary);
        g.drawLine(x1, y1, x2, y2, isLarge ? 2.7f : 2.1f);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float, float,
                          const juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        const float trackH = 6.0f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const juce::Rectangle<float> track(static_cast<float>(x) + 4.0f, cy - trackH * 0.5f,
                                           static_cast<float>(width) - 8.0f, trackH);

        g.setColour(Colors::readoutBg);
        g.fillRoundedRectangle(track, 3.0f);
        g.setColour(Colors::borderDivider);
        g.drawRoundedRectangle(track, 3.0f, 1.0f);

        const float fillW = juce::jmax(0.0f, sliderPos - track.getX());
        auto thumbCol = slider.findColour(juce::Slider::thumbColourId);
        if (thumbCol.isTransparent())
            thumbCol = Colors::knobIndAccent;

        if (fillW > 1.0f)
        {
            g.setColour(thumbCol);
            g.fillRoundedRectangle(track.withWidth(juce::jmin(fillW, track.getWidth())), 3.0f);
        }

        const float thumbR = 6.5f;
        const juce::Rectangle<float> thumbRect(sliderPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f);
        juce::ColourGradient tGrad(Colors::knobCap, thumbRect.getX(), thumbRect.getY(),
                                   Colors::knobBody, thumbRect.getX(), thumbRect.getBottom(), false);
        g.setGradientFill(tGrad);
        g.fillEllipse(thumbRect);
        g.setColour(Colors::borderDivider);
        g.drawEllipse(thumbRect, 1.0f);
        g.setColour(thumbCol);
        g.fillEllipse(sliderPos - 2.0f, cy - 2.0f, 4.0f, 4.0f);
    }

    void drawLabel(juce::Graphics& g, juce::Label& label) override
    {
        const auto bg = label.findColour(juce::Label::backgroundColourId);
        if (!bg.isTransparent())
        {
            const auto r = label.getLocalBounds().toFloat().reduced(0.5f);
            g.setColour(Colors::readoutBg);
            g.fillRoundedRectangle(r, 3.5f);
            g.setColour(Colors::borderDivider);
            g.drawRoundedRectangle(r, 3.5f, 1.0f);
        }

        if (!label.isBeingEdited())
        {
            const auto alpha = label.isEnabled() ? 1.0f : 0.5f;
            g.setColour(label.findColour(juce::Label::textColourId).withMultipliedAlpha(alpha));
            g.setFont(getLabelFont(label));
            const auto textArea = getLabelBorderSize(label).subtractedFrom(label.getLocalBounds());
            g.drawFittedText(label.getText(), textArea, label.getJustificationType(),
                             juce::jmax(1, static_cast<int>(static_cast<float>(textArea.getHeight()) / g.getCurrentFont().getHeight())),
                             label.getMinimumHorizontalScale());
        }
    }

    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override
    {
        const bool isOn = button.getToggleState();
        auto ledCol = button.findColour(juce::ToggleButton::tickColourId);
        if (ledCol.isTransparent())
            ledCol = Colors::ledPowerOn;

        if (button.getName() == "pill")
        {
            const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
            drawHardwareButtonSurface(g, bounds, 5.0f, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);

            const float ledCx = bounds.getX() + 13.0f;
            const float ledCy = bounds.getCentreY();
            constexpr float ledR = 4.2f;

            g.setColour(Colors::readoutBg);
            g.fillEllipse(ledCx - (ledR + 1.5f), ledCy - (ledR + 1.5f), (ledR + 1.5f) * 2.0f, (ledR + 1.5f) * 2.0f);
            if (isOn)
            {
                g.setColour(ledCol.withAlpha(0.35f));
                g.fillEllipse(ledCx - (ledR + 3.2f), ledCy - (ledR + 3.2f), (ledR + 3.2f) * 2.0f, (ledR + 3.2f) * 2.0f);
                g.setColour(ledCol);
            }
            else
            {
                g.setColour(juce::Colour(0xFF2B1A16));
            }
            g.fillEllipse(ledCx - ledR, ledCy - ledR, ledR * 2.0f, ledR * 2.0f);

            g.setColour(isOn ? Colors::textPrimary : Colors::textSecondary);
            g.setFont(makeUiFont(10.5f, true, 0.05f));
            g.drawFittedText(button.getButtonText(),
                             button.getLocalBounds().withTrimmedLeft(22),
                             juce::Justification::centredLeft, 1);
            return;
        }

        const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        drawHardwareButtonSurface(g, bounds, 5.0f, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);

        const float ledCx = bounds.getX() + 14.0f;
        const float ledCy = bounds.getCentreY();
        constexpr float ledR = 4.5f;

        g.setColour(Colors::readoutBg);
        g.fillEllipse(ledCx - (ledR + 1.5f), ledCy - (ledR + 1.5f), (ledR + 1.5f) * 2.0f, (ledR + 1.5f) * 2.0f);
        if (isOn)
        {
            g.setColour(ledCol.withAlpha(0.35f));
            g.fillEllipse(ledCx - (ledR + 3.5f), ledCy - (ledR + 3.5f), (ledR + 3.5f) * 2.0f, (ledR + 3.5f) * 2.0f);
            g.setColour(ledCol);
        }
        else
        {
            g.setColour(juce::Colour(0xFF2B1A16));
        }
        g.fillEllipse(ledCx - ledR, ledCy - ledR, ledR * 2.0f, ledR * 2.0f);

        g.setColour(isOn ? Colors::vuBgLight : Colors::textPrimary);
        g.setFont(makeUiFont(10.8f, true));
        g.drawFittedText(button.getButtonText(),
                         juce::Rectangle<int>(26, 0, button.getWidth() - 30, button.getHeight()),
                         juce::Justification::centredLeft, 1);
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour&,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        drawHardwareButtonSurface(g, bounds, 5.0f, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);

        const bool isPrimary = (button.getName() == "primary");
        const bool isActiveToggle = button.getClickingTogglesState() && button.getToggleState();
        if (isPrimary || isActiveToggle)
        {
            auto ledCol = button.findColour(juce::TextButton::buttonOnColourId);
            if (ledCol.isTransparent() || ledCol == Colors::buttonSurface)
                ledCol = Colors::ledPowerOn;

            const auto body = bounds.reduced(1.3f);
            g.setColour(ledCol.withAlpha(0.35f));
            g.fillRoundedRectangle(body.getX() + 6.0f, body.getY() + 2.0f, body.getWidth() - 12.0f, 5.0f, 2.5f);
            g.setColour(ledCol);
            g.fillRoundedRectangle(body.getX() + 8.0f, body.getY() + 3.0f, body.getWidth() - 16.0f, 2.8f, 1.4f);
        }
        else if (button.getName() == "credits")
        {
            const auto body = bounds.reduced(1.3f);
            g.setColour(Colors::vuBgLight.withAlpha(0.30f));
            g.fillRoundedRectangle(body.getX() + 10.0f, body.getY() + 2.2f, body.getWidth() - 20.0f, 4.0f, 2.0f);
            g.setColour(Colors::vuBgLight);
            g.fillRoundedRectangle(body.getX() + 12.0f, body.getY() + 3.0f, body.getWidth() - 24.0f, 2.2f, 1.1f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        g.setFont(getTextButtonFont(button, button.getHeight()));
        const bool isActiveToggle = button.getClickingTogglesState() && button.getToggleState();
        const bool isPrimary = (button.getName() == "primary");
        auto textCol = Colors::textPrimary;
        if (!button.isEnabled())
            textCol = Colors::textSecondary.withAlpha(0.5f);
        else if (isActiveToggle)
            textCol = Colors::vuBgLight;

        g.setColour(textCol);
        auto textArea = button.getLocalBounds().reduced(6, 2);
        if (isPrimary || isActiveToggle || button.getName() == "credits")
            textArea.translate(0, 1);
        g.drawFittedText(button.getButtonText(), textArea, juce::Justification::centred, 1);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int, int, int, int, juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
        drawHardwareButtonSurface(g, bounds, 4.5f, box.isMouseOver(), isButtonDown);

        const float arrowX = static_cast<float>(width) - 18.0f;
        const float arrowY = static_cast<float>(height) * 0.5f - 2.0f;
        juce::Path arrow;
        arrow.startNewSubPath(arrowX, arrowY);
        arrow.lineTo(arrowX + 4.5f, arrowY + 4.5f);
        arrow.lineTo(arrowX + 9.0f, arrowY);
        g.setColour(Colors::textPrimary);
        g.strokePath(arrow, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    juce::Typeface::Ptr montserratBold_;
    juce::Typeface::Ptr interRegular_;
    juce::Typeface::Ptr interSemiBold_;
};

} // namespace apex::ui
