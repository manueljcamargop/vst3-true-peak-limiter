#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
juce::String formatNum(float value, int decimals = 1)
{
    return juce::String(value, decimals);
}

void drawWrappedText(juce::Graphics& g,
                     const juce::String& text,
                     juce::Rectangle<int> bounds,
                     juce::Colour colour,
                     const juce::Font& font,
                     juce::Justification just = juce::Justification::topLeft)
{
    g.setColour(colour);
    g.setFont(font);
    g.drawFittedText(text, bounds, just, 8, 0.94f);
}
} // namespace

class ApexLimiterAudioProcessorEditor::ContentView final : public juce::Component
{
public:
    ContentView(ApexLimiterAudioProcessor& p, const apex::ui::ApexLookAndFeel& lf)
        : audioProcessor_(p),
          lookAndFeel_(lf),
          metersPanel_(lf)
    {
        // Header controls
        platformHeaderLabel_.setText("PLATAFORMA", juce::dontSendNotification);
        platformHeaderLabel_.setJustificationType(juce::Justification::centredRight);
        platformHeaderLabel_.setColour(juce::Label::textColourId, apex::ui::Colors::textPrimary);
        platformHeaderLabel_.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.10f));
        addAndMakeVisible(platformHeaderLabel_);

        for (std::size_t i = 0; i < apex::dsp::kMasteringPresets.size(); ++i)
            platformBox_.addItem(juce::String::fromUTF8(apex::dsp::kMasteringPresets[i].name), static_cast<int>(i) + 1);
        addAndMakeVisible(platformBox_);

        advancedButton_.setButtonText("AJUSTES");
        advancedButton_.setClickingTogglesState(true);
        advancedButton_.setColour(juce::TextButton::buttonOnColourId, apex::ui::Colors::knobIndAccent);
        advancedButton_.onClick = [this]
        {
            showAdvanced_ = advancedButton_.getToggleState();
            updateAdvancedVisibility();
            repaint();
        };
        addAndMakeVisible(advancedButton_);

        creditsButton_.setButtonText(juce::String::fromUTF8("CRÉDITOS"));
        creditsButton_.setName("credits");
        creditsButton_.onClick = [this]
        {
            if (creditsOverlay_)
            {
                creditsOverlay_->setVisible(true);
                creditsOverlay_->toFront(true);
            }
        };
        addAndMakeVisible(creditsButton_);

        // Custom platform sliders (visible only when "Personalizado" is selected)
        customTargetLabel_.setText("OBJETIVO (LUFS)", juce::dontSendNotification);
        customTargetLabel_.setColour(juce::Label::textColourId, apex::ui::Colors::textPrimary);
        customTargetLabel_.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.08f));
        addChildComponent(customTargetLabel_);

        customTargetSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
        customTargetSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 18);
        customTargetSlider_.setColour(juce::Slider::thumbColourId, apex::ui::Colors::vuBgLight);
        customTargetSlider_.setColour(juce::Slider::textBoxTextColourId, apex::ui::Colors::textPrimary);
        customTargetSlider_.setColour(juce::Slider::textBoxBackgroundColourId, apex::ui::Colors::readoutBg);
        customTargetSlider_.setColour(juce::Slider::textBoxOutlineColourId, apex::ui::Colors::borderDivider);
        addChildComponent(customTargetSlider_);

        customCeilingLabel_.setText("TECHO (dBTP)", juce::dontSendNotification);
        customCeilingLabel_.setColour(juce::Label::textColourId, apex::ui::Colors::textPrimary);
        customCeilingLabel_.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.08f));
        addChildComponent(customCeilingLabel_);

        customCeilingSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
        customCeilingSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 18);
        customCeilingSlider_.setColour(juce::Slider::thumbColourId, apex::ui::Colors::knobIndAccent);
        customCeilingSlider_.setColour(juce::Slider::textBoxTextColourId, apex::ui::Colors::textPrimary);
        customCeilingSlider_.setColour(juce::Slider::textBoxBackgroundColourId, apex::ui::Colors::readoutBg);
        customCeilingSlider_.setColour(juce::Slider::textBoxOutlineColourId, apex::ui::Colors::borderDivider);
        addChildComponent(customCeilingSlider_);

        // Learn controls
        learnTimeBox_.addItemList({ "10 s", "20 s", "30 s", "60 s" }, 1);
        addAndMakeVisible(learnTimeBox_);

        learnButton_.setName("primary");
        learnButton_.setColour(juce::TextButton::buttonOnColourId, apex::ui::Colors::ledPowerOn);
        learnButton_.onClick = [this]
        {
            if (lastAutoSnap_.state == 1)
            {
                audioProcessor_.cancelAutoAnalysis();
            }
            else
            {
                audioProcessor_.startAutoAnalysis(
                    getSelectedPlatformIndex(),
                    getActiveTargetLufs(),
                    getActiveCeilingDb(),
                    getSelectedLearnSeconds());
            }
        };
        addAndMakeVisible(learnButton_);

        // Center column meters + reset
        addAndMakeVisible(metersPanel_);

        resetMetersButton_.setButtonText("REINICIAR MEDIDORES");
        resetMetersButton_.onClick = [this]
        {
            audioProcessor_.resetMeters();
            metersPanel_.resetVisuals();
        };
        addAndMakeVisible(resetMetersButton_);

        // Right column primary knobs (--knob-indicator-main #e8ecf0 & --knob-indicator-accent #e07a3f)
        configureKnob(gainSlider_, gainLabel_, "GANANCIA", apex::ui::Colors::knobIndMain);
        gainSlider_.setTextValueSuffix(" dB");
        configureKnob(releaseSlider_, releaseLabel_, juce::String::fromUTF8("LIBERACIÓN"), apex::ui::Colors::knobIndAccent);
        releaseSlider_.setTextValueSuffix(" ms");

        compareButton_.setButtonText("Comparar original (mismo vol.)");
        compareButton_.setColour(juce::ToggleButton::tickColourId, apex::ui::Colors::vuBgLight);
        compareButton_.onClick = [this]
        {
            if (compareButton_.getToggleState() && deltaButton_.getToggleState())
                deltaButton_.setToggleState(false, juce::sendNotificationSync);
        };
        addAndMakeVisible(compareButton_);

        deltaButton_.setButtonText("Escuchar solo lo que se quita");
        deltaButton_.setColour(juce::ToggleButton::tickColourId, apex::ui::Colors::ledPowerOn);
        deltaButton_.onClick = [this]
        {
            if (deltaButton_.getToggleState() && compareButton_.getToggleState())
                compareButton_.setToggleState(false, juce::sendNotificationSync);
        };
        addAndMakeVisible(deltaButton_);

        // Advanced DSP controls inside right bottom recessed display
        auto initMiniSlider = [this](juce::Label& lbl, juce::Slider& s, const juce::String& name, juce::Colour col)
        {
            lbl.setText(name, juce::dontSendNotification);
            lbl.setColour(juce::Label::textColourId, apex::ui::Colors::textSecondary);
            lbl.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.08f));
            addChildComponent(lbl);

            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 20);
            s.setColour(juce::Slider::thumbColourId, col);
            s.setColour(juce::Slider::textBoxTextColourId, apex::ui::Colors::textPrimary);
            s.setColour(juce::Slider::textBoxBackgroundColourId, apex::ui::Colors::readoutBg);
            s.setColour(juce::Slider::textBoxOutlineColourId, apex::ui::Colors::borderDivider);
            addChildComponent(s);
        };

        initMiniSlider(ceilingAdvLabel_, ceilingAdvSlider_, "TECHO (dBTP)", apex::ui::Colors::knobIndAccent);
        initMiniSlider(lookaheadLabel_, lookaheadSlider_, "LOOKAHEAD (ms)", apex::ui::Colors::vuBgLight);
        initMiniSlider(stereoLinkLabel_, stereoLinkSlider_, "STEREO LINK (%)", apex::ui::Colors::vuBgLight);

        oversamplingLabel_.setText("OVERSAMPLING", juce::dontSendNotification);
        oversamplingLabel_.setColour(juce::Label::textColourId, apex::ui::Colors::textSecondary);
        oversamplingLabel_.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.08f));
        addChildComponent(oversamplingLabel_);

        oversamplingBox_.addItemList({ "1x (Off)", "2x", "4x (True Peak)" }, 1);
        addChildComponent(oversamplingBox_);

        autoReleaseButton_.setName("pill");
        autoReleaseButton_.setColour(juce::ToggleButton::tickColourId, apex::ui::Colors::vuBgLight);
        addChildComponent(autoReleaseButton_);

        bypassButton_.setName("pill");
        bypassButton_.setColour(juce::ToggleButton::tickColourId, apex::ui::Colors::ledPowerOn);
        addChildComponent(bypassButton_);

        // Attachments
        auto& apvts = audioProcessor_.getAPVTS();
        gainAttachment_ = std::make_unique<SliderAttachment>(apvts, "gain", gainSlider_);
        releaseAttachment_ = std::make_unique<SliderAttachment>(apvts, "release", releaseSlider_);
        customTargetAttachment_ = std::make_unique<SliderAttachment>(apvts, "customTarget", customTargetSlider_);
        customCeilingAttachment_ = std::make_unique<SliderAttachment>(apvts, "ceiling", customCeilingSlider_);
        ceilingAdvAttachment_ = std::make_unique<SliderAttachment>(apvts, "ceiling", ceilingAdvSlider_);
        lookaheadAttachment_ = std::make_unique<SliderAttachment>(apvts, "lookahead", lookaheadSlider_);
        stereoLinkAttachment_ = std::make_unique<SliderAttachment>(apvts, "stereoLink", stereoLinkSlider_);
        platformAttachment_ = std::make_unique<ComboAttachment>(apvts, "platform", platformBox_);
        learnTimeAttachment_ = std::make_unique<ComboAttachment>(apvts, "learnTime", learnTimeBox_);
        oversamplingAttachment_ = std::make_unique<ComboAttachment>(apvts, "oversampling", oversamplingBox_);
        compareAttachment_ = std::make_unique<ButtonAttachment>(apvts, "compare", compareButton_);
        deltaAttachment_ = std::make_unique<ButtonAttachment>(apvts, "delta", deltaButton_);
        autoReleaseAttachment_ = std::make_unique<ButtonAttachment>(apvts, "autoRelease", autoReleaseButton_);
        bypassAttachment_ = std::make_unique<ButtonAttachment>(apvts, "bypass", bypassButton_);

        creditsOverlay_ = std::make_unique<apex::ui::CreditsOverlay>(lookAndFeel_);
        addChildComponent(*creditsOverlay_);

        lastPlatformIdx_ = getSelectedPlatformIndex();
        platformBox_.onChange = [this]
        {
            const int idx = getSelectedPlatformIndex();
            if (idx != lastPlatformIdx_)
            {
                lastPlatformIdx_ = idx;
                audioProcessor_.applyPlatformDefaults(idx, false);
                updatePlatformVisibility();
                repaint();
            }
        };
        updatePlatformVisibility();
        updateAdvancedVisibility();
    }

    void updateFromProcessor()
    {
        const int currentPlat = getSelectedPlatformIndex();
        if (currentPlat != lastPlatformIdx_)
        {
            lastPlatformIdx_ = currentPlat;
            updatePlatformVisibility();
        }

        lastMeterSnap_ = audioProcessor_.getMeteringSnapshot();
        metersPanel_.updateValues(
            lastMeterSnap_.inputShortTermLufs,
            lastMeterSnap_.momentaryLufs,
            lastMeterSnap_.shortTermLufs,
            lastMeterSnap_.integratedLufs,
            lastMeterSnap_.truePeakDb,
            lastMeterSnap_.gainReductionDb,
            getActiveTargetLufs(),
            getActiveCeilingDb());

        lastAutoSnap_ = audioProcessor_.getAutoAnalysisSnapshot();
        if (lastAutoSnap_.state == 1)
        {
            learnButton_.setButtonText("DETENER");
            learnButton_.setColour(juce::TextButton::buttonOnColourId, apex::ui::Colors::ledPowerOn);
        }
        else if (lastAutoSnap_.state == 2)
        {
            learnButton_.setButtonText("RE-APRENDER");
            learnButton_.setColour(juce::TextButton::buttonOnColourId, apex::ui::Colors::vuBgLight);
        }
        else
        {
            learnButton_.setButtonText("APRENDER");
            learnButton_.setColour(juce::TextButton::buttonOnColourId, apex::ui::Colors::knobIndAccent);
        }

        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const float W = static_cast<float>(getWidth());
        const float H = static_cast<float>(getHeight());

        // 1. Classic Pultec brushed rack chassis (#4d7496 highlight -> #3b5d7a primary -> #1e3244 dark edge)
        juce::ColourGradient plateGrad(apex::ui::Colors::chassisHighlight, 0.0f, 0.0f,
                                       apex::ui::Colors::chassisDarkEdge, 0.0f, H, false);
        plateGrad.addColour(0.18, apex::ui::Colors::chassisPrimary);
        plateGrad.addColour(0.78, apex::ui::Colors::chassisPrimary.darker(0.22f));
        g.setGradientFill(plateGrad);
        g.fillRect(getLocalBounds());

        // Subtle horizontal brushed metallic grain (3%)
        g.setColour(juce::Colours::white.withAlpha(0.03f));
        for (int y = 0; y < getHeight(); y += 3)
            g.fillRect(0, y, getWidth(), 1);

        // Top illuminated bevel (#4d7496 / #e8ecf0) & bottom dark edge (#1e3244)
        g.setColour(apex::ui::Colors::chassisHighlight.brighter(0.20f));
        g.fillRect(0, 0, getWidth(), 2);
        g.setColour(apex::ui::Colors::chassisDarkEdge);
        g.fillRect(0, getHeight() - 3, getWidth(), 3);

        // 2. Classic silkscreen double perimeter frame
        g.setColour(apex::ui::Colors::textPrimary.withAlpha(0.38f));
        g.drawRoundedRectangle(10.0f, 10.0f, W - 20.0f, H - 20.0f, 4.0f, 1.3f);

        g.setColour(apex::ui::Colors::borderDivider);
        g.drawRoundedRectangle(13.0f, 13.0f, W - 26.0f, H - 26.0f, 3.0f, 1.0f);

        // 3. 4 corner rack screws
        apex::ui::drawRackScrew(g, 24.0f, 24.0f, 7.0f);
        apex::ui::drawRackScrew(g, W - 24.0f, 24.0f, 7.0f);
        apex::ui::drawRackScrew(g, 24.0f, H - 24.0f, 7.0f);
        apex::ui::drawRackScrew(g, W - 24.0f, H - 24.0f, 7.0f);

        // 4. Small Don - Key AUDIO wing-bar logo in upper-left corner
        apex::ui::drawDonKeyPultecLogo(
            g, 76.0f, 18.0f,
            lookAndFeel_.makeTitleFont(9.2f),
            lookAndFeel_.makeUiFont(6.5f, true, 0.14f));

        // 5. Recessed hardware title plaque (--panel-inset #16202a / --readout-bg #11161d + --border-divider)
        const juce::Rectangle<float> plaque(126.0f, 19.0f, 286.0f, 42.0f);
        g.setColour(apex::ui::Colors::chassisDarkEdge.withAlpha(0.85f));
        g.fillRoundedRectangle(plaque.translated(0.0f, 1.5f), 5.0f);
        g.setColour(apex::ui::Colors::readoutBg);
        g.fillRoundedRectangle(plaque, 5.0f);
        g.setColour(apex::ui::Colors::borderDivider);
        g.drawRoundedRectangle(plaque, 5.0f, 1.1f);

        juce::ColourGradient stripeGrad(apex::ui::Colors::knobIndAccent, plaque.getX() + 14.0f, 0.0f,
                                        apex::ui::Colors::vuBgLight, plaque.getRight() - 14.0f, 0.0f, false);
        g.setGradientFill(stripeGrad);
        g.fillRoundedRectangle(plaque.getX() + 14.0f, plaque.getBottom() - 3.2f, plaque.getWidth() - 28.0f, 1.8f, 0.9f);

        g.setColour(apex::ui::Colors::textPrimary);
        g.setFont(lookAndFeel_.makeTitleFont(16.5f, 0.03f));
        g.drawText("DON - KEY  LIMITER", plaque.toNearestInt().removeFromTop(24).translated(0, 2),
                   juce::Justification::centred);

        g.setColour(apex::ui::Colors::textSecondary);
        g.setFont(lookAndFeel_.makeUiFont(9.5f, true, 0.10f));
        g.drawText(juce::String::fromUTF8("BY MANUEL CAMARGO  ·  TRUE PEAK LUFS"),
                   plaque.toNearestInt().withTrimmedTop(22).withTrimmedBottom(4),
                   juce::Justification::centred);

        // =====================================================================
        // LEFT COLUMN (x=38, w=274)
        // =====================================================================
        const auto& preset = apex::dsp::kMasteringPresets[static_cast<std::size_t>(getSelectedPlatformIndex())];
        const float targetLufs = getActiveTargetLufs();
        const float ceilingDb = getActiveCeilingDb();

        // PLATAFORMA DESTINO recessed display
        const juce::Rectangle<float> platCard(38.0f, 82.0f, 274.0f, 166.0f);
        apex::ui::drawRecessedGlassPanel(g, platCard, 6.0f);

        auto platInner = platCard.toNearestInt().reduced(14, 10);
        g.setColour(apex::ui::Colors::vuBgLight);
        g.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.10f));
        g.drawText("PLATAFORMA DESTINO", platInner.removeFromTop(16), juce::Justification::centredLeft);

        g.setColour(apex::ui::Colors::textPrimary);
        g.setFont(lookAndFeel_.makeTitleFont(15.5f));
        g.drawText(juce::String::fromUTF8(preset.name), platInner.removeFromTop(22), juce::Justification::centredLeft);

        platInner.removeFromTop(2);
        auto metricsRow = platInner.removeFromTop(32);
        auto leftTarget = metricsRow.removeFromLeft(132);

        g.setColour(apex::ui::Colors::vuBgLight);
        g.setFont(lookAndFeel_.makeTitleFont(21.0f));
        g.drawText(formatNum(targetLufs, 1), leftTarget.removeFromLeft(64), juce::Justification::centredLeft);
        g.setColour(apex::ui::Colors::textSecondary);
        g.setFont(lookAndFeel_.makeUiFont(10.0f, false));
        g.drawFittedText("LUFS\nobjetivo", leftTarget, juce::Justification::centredLeft, 2);

        auto rightTarget = metricsRow;
        g.setColour(apex::ui::Colors::knobIndAccent);
        g.setFont(lookAndFeel_.makeTitleFont(21.0f));
        g.drawText(formatNum(ceilingDb, 1), rightTarget.removeFromLeft(54), juce::Justification::centredLeft);
        g.setColour(apex::ui::Colors::textSecondary);
        g.setFont(lookAndFeel_.makeUiFont(10.0f, false));
        g.drawFittedText("dBTP\ntecho", rightTarget, juce::Justification::centredLeft, 2);

        platInner.removeFromTop(4);
        drawWrappedText(g, juce::String::fromUTF8(preset.description), platInner,
                        apex::ui::Colors::textPrimary.withAlpha(0.90f), lookAndFeel_.makeUiFont(10.8f, false));

        // Progress slot (--readout-bg #11161d + --border-divider)
        const juce::Rectangle<float> progTrack(38.0f, 344.0f, 274.0f, 6.0f);
        g.setColour(apex::ui::Colors::readoutBg);
        g.fillRoundedRectangle(progTrack, 3.0f);
        g.setColour(apex::ui::Colors::borderDivider);
        g.drawRoundedRectangle(progTrack, 3.0f, 0.8f);
        if (lastAutoSnap_.progress > 0.001f)
        {
            auto fill = progTrack.withWidth(progTrack.getWidth() * std::clamp(lastAutoSnap_.progress, 0.0f, 1.0f));
            g.setColour(lastAutoSnap_.state == 2 ? apex::ui::Colors::vuBgLight : apex::ui::Colors::ledPowerOn);
            g.fillRoundedRectangle(fill, 3.0f);
        }

        juce::String learnStatus = "Listo para escuchar";
        juce::Colour statusCol = apex::ui::Colors::textPrimary;
        if (lastAutoSnap_.state == 1)
        {
            learnStatus = "Escuchando... " + formatNum(lastAutoSnap_.elapsedSeconds, 1)
                        + " s / " + juce::String(lastAutoSnap_.durationSeconds) + " s";
            statusCol = apex::ui::Colors::vuBgLight;
        }
        else if (lastAutoSnap_.state == 2)
        {
            learnStatus = "Ajustado. Puedes volver a aprender cuando quieras.";
            statusCol = apex::ui::Colors::vuBgLight;
        }
        else if (lastAutoSnap_.state == 3)
        {
            learnStatus = juce::String::fromUTF8("No se pudo medir: ¿sonaba algo?");
            statusCol = apex::ui::Colors::ledPowerOn;
        }

        g.setColour(statusCol);
        g.setFont(lookAndFeel_.makeUiFont(10.8f, true));
        g.drawText(learnStatus, 38, 354, 274, 18, juce::Justification::centredLeft);

        // RESULTADO DEL APRENDIZAJE recessed display
        const juce::Rectangle<float> resCard(38.0f, 378.0f, 274.0f, 184.0f);
        apex::ui::drawRecessedGlassPanel(g, resCard, 6.0f);

        auto resInner = resCard.toNearestInt().reduced(14, 10);
        g.setColour(apex::ui::Colors::vuBgLight);
        g.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.10f));
        g.drawText("RESULTADO DEL APRENDIZAJE", resInner.removeFromTop(18), juce::Justification::centredLeft);

        resInner.removeFromTop(4);
        if (lastAutoSnap_.state == 2)
        {
            auto drawKV = [&](const juce::String& k, const juce::String& v, juce::Colour valCol)
            {
                auto r = resInner.removeFromTop(20);
                g.setColour(apex::ui::Colors::textSecondary);
                g.setFont(lookAndFeel_.makeUiFont(10.8f, false));
                g.drawText(k, r.removeFromLeft(138), juce::Justification::centredLeft);
                g.setColour(valCol);
                g.setFont(lookAndFeel_.makeUiFont(11.2f, true));
                g.drawText(v, r, juce::Justification::centredRight);
            };

            drawKV("Tiempo escuchado", juce::String(lastAutoSnap_.durationSeconds) + " s", apex::ui::Colors::textPrimary);
            drawKV("Entrada", formatNum(lastAutoSnap_.measuredInputLufs, 1) + " LUFS / "
                              + formatNum(lastAutoSnap_.measuredInputPeakDb, 1) + " dBTP",
                   apex::ui::Colors::textPrimary);
            drawKV("Ganancia aplicada",
                   (lastAutoSnap_.appliedGainDb >= 0.0f ? "+" : "") + formatNum(lastAutoSnap_.appliedGainDb, 2) + " dB",
                   apex::ui::Colors::knobIndAccent);
            drawKV("Salida estimada", formatNum(lastAutoSnap_.estimatedOutputLufs, 1) + " LUFS", apex::ui::Colors::vuBgLight);
            drawKV("PLR (pico - sonoridad)", formatNum(lastAutoSnap_.estimatedPlrLu, 1) + " LU", apex::ui::Colors::textPrimary);

            if (lastAutoSnap_.targetUnreachable)
            {
                g.setColour(apex::ui::Colors::vuDanger);
                g.setFont(lookAndFeel_.makeUiFont(10.2f, true));
                g.drawFittedText(juce::String::fromUTF8("⚠ No alcanza el objetivo ni con +24 dB."), resInner, juce::Justification::centredLeft, 2);
            }
        }
        else
        {
            g.setColour(apex::ui::Colors::textPrimary);
            g.setFont(lookAndFeel_.makeUiFont(11.2f, true));
            g.drawText(juce::String::fromUTF8(lastAutoSnap_.state == 1
                           ? "Escuchando la mezcla..."
                           : "Aún no ha escuchado tu mezcla."),
                       resInner.removeFromTop(22), juce::Justification::centredLeft);

            resInner.removeFromTop(4);
            drawWrappedText(g,
                            juce::String::fromUTF8(
                                "1. Elige la plataforma.\n"
                                "2. Pulsa APRENDER.\n"
                                "3. Reproduce la parte más fuerte (el coro).\n"
                                "El plugin se ajusta solo."),
                            resInner, apex::ui::Colors::textSecondary, lookAndFeel_.makeUiFont(11.0f, false));
        }

        // =====================================================================
        // RIGHT COLUMN BOTTOM DISPLAY (622, 286, 240, 276)
        // =====================================================================
        const juce::Rectangle<float> rightCard(622.0f, 286.0f, 240.0f, 276.0f);
        apex::ui::drawRecessedGlassPanel(g, rightCard, 6.0f);

        auto rightInner = rightCard.toNearestInt().reduced(14, 12);
        g.setColour(showAdvanced_ ? apex::ui::Colors::knobIndAccent : apex::ui::Colors::vuBgLight);
        g.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.10f));
        g.drawText(juce::String::fromUTF8(showAdvanced_ ? "AJUSTES AVANZADOS DSP" : "¿QUÉ ESTÁ PASANDO?"),
                   rightInner.removeFromTop(18), juce::Justification::centredLeft);

        if (!showAdvanced_)
        {
            rightInner.removeFromTop(6);
            juce::String p1, p2;
            juce::Colour tipCol = apex::ui::Colors::vuBgLight;
            if (deltaButton_.getToggleState())
            {
                p1 = juce::String::fromUTF8("Ahora oyes SOLO lo que se quita. Si se reconoce claramente la música o la voz, estás limitando demasiado.");
                p2 = juce::String::fromUTF8("Tip: desactiva esta casilla para volver a la mezcla completa.");
                tipCol = apex::ui::Colors::ledPowerOn;
            }
            else if (compareButton_.getToggleState())
            {
                p1 = juce::String::fromUTF8("Ahora oyes el ORIGINAL al mismo volumen percibido: así comparas el carácter y los transientes, no el nivel.");
                p2 = juce::String::fromUTF8("Desactiva 'Comparar' para oír de nuevo la salida limitada.");
            }
            else if (lastAutoSnap_.state == 1)
            {
                p1 = juce::String::fromUTF8("Escuchando tu mezcla... Mientras tanto mira el medidor 'Entrada S' (últimos 3 s).");
                p2 = juce::String::fromUTF8("Al terminar el conteo, Ganancia y Techo se ajustarán solos al objetivo.");
                tipCol = apex::ui::Colors::ledPowerOn;
            }
            else if (lastMeterSnap_.gainReductionDb < -4.5f)
            {
                p1 = juce::String::fromUTF8("Atención: mucha limitación (") + formatNum(lastMeterSnap_.gainReductionDb, 1)
                     + juce::String::fromUTF8(" dB). Puede sonar aplastado; prueba bajar Ganancia o subir Liberación.");
                p2 = juce::String::fromUTF8("Activa 'Comparar' para oír si perdió pegada.");
                tipCol = apex::ui::Colors::vuDanger;
            }
            else if (lastAutoSnap_.state == 2)
            {
                p1 = juce::String::fromUTF8("Tu mezcla medía ") + formatNum(lastAutoSnap_.measuredInputLufs, 1)
                     + juce::String::fromUTF8(" LUFS. Se aplicó ") + (lastAutoSnap_.appliedGainDb >= 0.0f ? "+" : "")
                     + formatNum(lastAutoSnap_.appliedGainDb, 1) + juce::String::fromUTF8(" dB con techo en ")
                     + formatNum(lastAutoSnap_.appliedCeilingDb, 1) + " dBTP.";
                p2 = juce::String::fromUTF8("Tip: activa 'Comparar' para oír el original al mismo volumen.");
            }
            else
            {
                p1 = juce::String::fromUTF8("Pulsa APRENDER y reproduce la parte más fuerte de tu canción. El plugin escuchará ")
                     + juce::String(getSelectedLearnSeconds())
                     + juce::String::fromUTF8(" s (los silencios no cuentan), medirá su sonoridad y buscará solo la ganancia necesaria.");
                p2 = juce::String::fromUTF8("Ponlo al FINAL de la cadena del máster.");
                tipCol = apex::ui::Colors::textSecondary;
            }

            drawWrappedText(g, p1, rightInner.removeFromTop(102),
                            apex::ui::Colors::textPrimary.withAlpha(0.92f), lookAndFeel_.makeUiFont(11.1f, false));
            rightInner.removeFromTop(6);
            drawWrappedText(g, p2, rightInner, tipCol, lookAndFeel_.makeUiFont(11.0f, true));
        }

        // Silkscreened Footer inside bottom frame
        g.setColour(apex::ui::Colors::textPrimary.withAlpha(0.85f));
        g.setFont(lookAndFeel_.makeUiFont(10.0f, false));
        g.drawText(juce::String::fromUTF8("Valores de referencia revisados en dic. 2026 · Verifica siempre el máster con un medidor independiente."),
                   38, 566, getWidth() - 76, 16, juce::Justification::centred);
    }

    void resized() override
    {
        creditsButton_.setBounds(776, 26, 84, 28);
        advancedButton_.setBounds(692, 26, 76, 28);
        platformBox_.setBounds(522, 26, 162, 28);
        platformHeaderLabel_.setBounds(420, 26, 96, 28);

        customTargetLabel_.setBounds(38, 252, 110, 18);
        customTargetSlider_.setBounds(150, 252, 162, 18);
        customCeilingLabel_.setBounds(38, 274, 110, 18);
        customCeilingSlider_.setBounds(150, 274, 162, 18);

        learnTimeBox_.setBounds(38, 302, 76, 36);
        learnButton_.setBounds(122, 302, 190, 36);

        metersPanel_.setBounds(326, 82, 282, 436);
        resetMetersButton_.setBounds(326, 526, 282, 36);

        gainLabel_.setBounds(622, 82, 116, 18);
        gainSlider_.setBounds(622, 100, 116, 116);

        releaseLabel_.setBounds(746, 82, 116, 18);
        releaseSlider_.setBounds(746, 100, 116, 116);

        compareButton_.setBounds(622, 222, 240, 26);
        deltaButton_.setBounds(622, 252, 240, 26);

        auto adv = juce::Rectangle<int>(622, 286, 240, 276).reduced(14, 12);
        adv.removeFromTop(24);

        ceilingAdvLabel_.setBounds(adv.removeFromTop(16));
        ceilingAdvSlider_.setBounds(adv.removeFromTop(22));
        adv.removeFromTop(6);

        lookaheadLabel_.setBounds(adv.removeFromTop(16));
        lookaheadSlider_.setBounds(adv.removeFromTop(22));
        adv.removeFromTop(6);

        stereoLinkLabel_.setBounds(adv.removeFromTop(16));
        stereoLinkSlider_.setBounds(adv.removeFromTop(22));
        adv.removeFromTop(8);

        oversamplingLabel_.setBounds(adv.removeFromTop(16));
        oversamplingBox_.setBounds(adv.removeFromTop(24));
        adv.removeFromTop(10);

        auto toggleRow = adv.removeFromTop(28);
        autoReleaseButton_.setBounds(toggleRow.removeFromLeft(102));
        toggleRow.removeFromLeft(8);
        bypassButton_.setBounds(toggleRow);

        if (creditsOverlay_)
            creditsOverlay_->setBounds(getLocalBounds());
    }

private:
    void configureKnob(juce::Slider& slider, juce::Label& label,
                       const juce::String& title, juce::Colour indicatorCol)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 19);
        slider.setColour(juce::Slider::rotarySliderFillColourId, indicatorCol);
        slider.setColour(juce::Slider::textBoxTextColourId, apex::ui::Colors::textPrimary);
        slider.setColour(juce::Slider::textBoxOutlineColourId, apex::ui::Colors::borderDivider);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, apex::ui::Colors::readoutBg);
        addAndMakeVisible(slider);

        label.setText(title, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId, apex::ui::Colors::textPrimary);
        label.setFont(lookAndFeel_.makeUiFont(11.0f, true, 0.12f));
        addAndMakeVisible(label);
    }

    int getSelectedPlatformIndex() const noexcept
    {
        const int idx = platformBox_.getSelectedItemIndex();
        return std::clamp(idx, 0, static_cast<int>(apex::dsp::kMasteringPresets.size()) - 1);
    }

    int getSelectedLearnSeconds() const noexcept
    {
        switch (learnTimeBox_.getSelectedItemIndex())
        {
            case 0: return 10;
            case 1: return 20;
            case 3: return 60;
            default: return 30;
        }
    }

    float getActiveTargetLufs() const noexcept
    {
        const auto& preset = apex::dsp::kMasteringPresets[static_cast<std::size_t>(getSelectedPlatformIndex())];
        return preset.isCustom ? static_cast<float>(customTargetSlider_.getValue()) : preset.targetLufs;
    }

    float getActiveCeilingDb() const noexcept
    {
        const auto& preset = apex::dsp::kMasteringPresets[static_cast<std::size_t>(getSelectedPlatformIndex())];
        return preset.isCustom ? static_cast<float>(customCeilingSlider_.getValue()) : preset.ceilingDbTp;
    }

    void updatePlatformVisibility()
    {
        const bool isCustom = apex::dsp::kMasteringPresets[static_cast<std::size_t>(getSelectedPlatformIndex())].isCustom;
        customTargetLabel_.setVisible(isCustom);
        customTargetSlider_.setVisible(isCustom);
        customCeilingLabel_.setVisible(isCustom);
        customCeilingSlider_.setVisible(isCustom);
    }

    void updateAdvancedVisibility()
    {
        ceilingAdvLabel_.setVisible(showAdvanced_);
        ceilingAdvSlider_.setVisible(showAdvanced_);
        lookaheadLabel_.setVisible(showAdvanced_);
        lookaheadSlider_.setVisible(showAdvanced_);
        stereoLinkLabel_.setVisible(showAdvanced_);
        stereoLinkSlider_.setVisible(showAdvanced_);
        oversamplingLabel_.setVisible(showAdvanced_);
        oversamplingBox_.setVisible(showAdvanced_);
        autoReleaseButton_.setVisible(showAdvanced_);
        bypassButton_.setVisible(showAdvanced_);
    }

    ApexLimiterAudioProcessor& audioProcessor_;
    const apex::ui::ApexLookAndFeel& lookAndFeel_;

    juce::Label platformHeaderLabel_;
    juce::ComboBox platformBox_;
    juce::TextButton advancedButton_;
    juce::TextButton creditsButton_;

    juce::Label customTargetLabel_, customCeilingLabel_;
    juce::Slider customTargetSlider_, customCeilingSlider_;
    juce::ComboBox learnTimeBox_;
    juce::TextButton learnButton_ { "APRENDER" };

    apex::ui::MetersPanel metersPanel_;
    juce::TextButton resetMetersButton_;

    juce::Slider gainSlider_, releaseSlider_;
    juce::Label gainLabel_, releaseLabel_;
    juce::ToggleButton compareButton_;
    juce::ToggleButton deltaButton_;

    bool showAdvanced_ = false;
    juce::Label ceilingAdvLabel_, lookaheadLabel_, stereoLinkLabel_, oversamplingLabel_;
    juce::Slider ceilingAdvSlider_, lookaheadSlider_, stereoLinkSlider_;
    juce::ComboBox oversamplingBox_;
    juce::ToggleButton autoReleaseButton_ { "AUTO REL" };
    juce::ToggleButton bypassButton_ { "BYPASS" };

    std::unique_ptr<apex::ui::CreditsOverlay> creditsOverlay_;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> gainAttachment_;
    std::unique_ptr<SliderAttachment> releaseAttachment_;
    std::unique_ptr<SliderAttachment> customTargetAttachment_;
    std::unique_ptr<SliderAttachment> customCeilingAttachment_;
    std::unique_ptr<SliderAttachment> ceilingAdvAttachment_;
    std::unique_ptr<SliderAttachment> lookaheadAttachment_;
    std::unique_ptr<SliderAttachment> stereoLinkAttachment_;
    std::unique_ptr<ComboAttachment> platformAttachment_;
    std::unique_ptr<ComboAttachment> learnTimeAttachment_;
    std::unique_ptr<ComboAttachment> oversamplingAttachment_;
    std::unique_ptr<ButtonAttachment> compareAttachment_;
    std::unique_ptr<ButtonAttachment> deltaAttachment_;
    std::unique_ptr<ButtonAttachment> autoReleaseAttachment_;
    std::unique_ptr<ButtonAttachment> bypassAttachment_;

    ApexLimiterAudioProcessor::MeteringSnapshot lastMeterSnap_;
    ApexLimiterAudioProcessor::AutoAnalysisSnapshot lastAutoSnap_;
    int lastPlatformIdx_ = -1;
};

ApexLimiterAudioProcessorEditor::ApexLimiterAudioProcessorEditor(ApexLimiterAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor_(p),
      contentView_(std::make_unique<ContentView>(p, lookAndFeel_))
{
    setLookAndFeel(&lookAndFeel_);

    contentView_->setBounds(0, 0, kBaseWidth, kBaseHeight);
    addAndMakeVisible(*contentView_);

    const int targetW = audioProcessor_.getEditorWidth();
    const int targetH = audioProcessor_.getEditorHeight();

    setSize(targetW, targetH);
    setResizable(true, true);
    setResizeLimits(780, 520, 2100, 1400);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(static_cast<double>(kBaseWidth) / static_cast<double>(kBaseHeight));

    setSize(targetW, targetH);
    isInitialized_ = true;
    startTimerHz(30);
}

ApexLimiterAudioProcessorEditor::~ApexLimiterAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void ApexLimiterAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(apex::ui::Colors::chassisDarkEdge);
}

void ApexLimiterAudioProcessorEditor::resized()
{
    AudioProcessorEditor::resized();

    if (contentView_ != nullptr && getWidth() > 0 && getHeight() > 0)
    {
        const float scale = std::min(static_cast<float>(getWidth()) / static_cast<float>(kBaseWidth),
                                     static_cast<float>(getHeight()) / static_cast<float>(kBaseHeight));
        const float scaledW = static_cast<float>(kBaseWidth) * scale;
        const float scaledH = static_cast<float>(kBaseHeight) * scale;
        const float offsetX = (static_cast<float>(getWidth()) - scaledW) * 0.5f;
        const float offsetY = (static_cast<float>(getHeight()) - scaledH) * 0.5f;

        contentView_->setBounds(0, 0, kBaseWidth, kBaseHeight);
        contentView_->setTransform(juce::AffineTransform::scale(scale).translated(offsetX, offsetY));
        if (isInitialized_)
            audioProcessor_.setEditorSize(getWidth(), getHeight());
    }
}

void ApexLimiterAudioProcessorEditor::timerCallback()
{
    if (contentView_ != nullptr)
        contentView_->updateFromProcessor();
}
