#pragma once

#include "LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace apex::ui
{

class CreditsOverlay final : public juce::Component
{
public:
    explicit CreditsOverlay(const ApexLookAndFeel& lf)
        : lookAndFeel_(lf)
    {
        closeButton_.setButtonText("CERRAR");
        closeButton_.setName("primary");
        closeButton_.setColour(juce::TextButton::buttonOnColourId, Colors::ledPowerOn);
        closeButton_.onClick = [this] { setVisible(false); };
        addAndMakeVisible(closeButton_);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!cardBounds_.contains(e.getPosition()))
            setVisible(false);
    }

    void resized() override
    {
        cardBounds_ = getLocalBounds().withSizeKeepingCentre(440, 316);
        closeButton_.setBounds(cardBounds_.getCentreX() - 62, cardBounds_.getBottom() - 48, 124, 32);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(Colors::bgCanvas.withAlpha(0.76f));

        const auto card = cardBounds_.toFloat();

        // Classic Pultec rack metal modal card
        juce::ColourGradient bg(Colors::chassisHighlight, card.getX(), card.getY(),
                                Colors::chassisDarkEdge, card.getX(), card.getBottom(), false);
        bg.addColour(0.35, Colors::chassisPrimary);
        g.setGradientFill(bg);
        g.fillRoundedRectangle(card, 7.0f);

        g.setColour(Colors::textPrimary.withAlpha(0.42f));
        g.drawRoundedRectangle(card.reduced(1.0f), 6.0f, 1.4f);
        g.setColour(Colors::borderDivider);
        g.drawRoundedRectangle(card.reduced(4.0f), 4.5f, 1.0f);

        auto area = cardBounds_.reduced(24, 20);

        drawDonKeyPultecLogo(g, static_cast<float>(cardBounds_.getCentreX()),
                             static_cast<float>(area.getY() + 2),
                             lookAndFeel_.makeTitleFont(10.0f),
                             lookAndFeel_.makeUiFont(7.0f, true, 0.14f));
        area.removeFromTop(52);

        auto plaque = area.removeFromTop(54).reduced(24, 0).toFloat();
        g.setColour(Colors::panelInset);
        g.fillRoundedRectangle(plaque.translated(0.0f, 1.5f), 5.0f);
        g.setColour(Colors::readoutBg);
        g.fillRoundedRectangle(plaque, 5.0f);
        g.setColour(Colors::borderDivider);
        g.drawRoundedRectangle(plaque, 5.0f, 1.1f);

        juce::ColourGradient stripe(Colors::knobIndAccent, plaque.getX() + 14.0f, 0.0f,
                                    Colors::vuBgLight, plaque.getRight() - 14.0f, 0.0f, false);
        g.setGradientFill(stripe);
        g.fillRoundedRectangle(plaque.getX() + 14.0f, plaque.getBottom() - 3.0f, plaque.getWidth() - 28.0f, 1.6f, 0.8f);

        g.setColour(Colors::textPrimary);
        g.setFont(lookAndFeel_.makeTitleFont(17.5f, 0.03f));
        g.drawFittedText("DON - KEY  LIMITER", plaque.toNearestInt().removeFromTop(28).translated(0, 3),
                         juce::Justification::centred, 1);

        g.setColour(Colors::textSecondary);
        g.setFont(lookAndFeel_.makeUiFont(10.2f, true, 0.08f));
        g.drawFittedText(juce::String::fromUTF8("BY MANUEL CAMARGO  ·  TRUE PEAK ENGINE v1.0.0"),
                         plaque.toNearestInt().withTrimmedTop(26).withTrimmedBottom(4),
                         juce::Justification::centred, 1);

        area.removeFromTop(14);

        auto infoBox = area.removeFromTop(90).toFloat();
        drawRecessedGlassPanel(g, infoBox, 5.0f);

        g.setColour(Colors::textPrimary);
        g.setFont(lookAndFeel_.makeUiFont(11.5f, false));
        g.drawFittedText(
            juce::String::fromUTF8(
                "Medición ITU-R BS.1770-4 / EBU R128 (LUFS & LRA)\n"
                "Limitación Lookahead Brickwall con sobremuestreo 4x True Peak\n"
                "Construido en C++17 con JUCE 8 · Classic Rack Hardware"),
            infoBox.toNearestInt().reduced(12, 8), juce::Justification::centred, 4);
    }

private:
    const ApexLookAndFeel& lookAndFeel_;
    juce::Rectangle<int> cardBounds_;
    juce::TextButton closeButton_;
};

} // namespace apex::ui
