#include "PluginEditor.h"

ApexLimiterAudioProcessorEditor::ApexLimiterAudioProcessorEditor(ApexLimiterAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor_(p),
      lufsPanel_([this]
      {
          audioProcessor_.resetMeters();
          inputMeter_.resetHold();
          grMeter_.resetHold();
          outputMeter_.resetHold();
      }),
      autoPanel_(
          [this](int presetIdx) { audioProcessor_.startAutoAnalysis(presetIdx); },
          [this] { audioProcessor_.cancelAutoAnalysis(); },
          [this](int presetIdx) { audioProcessor_.setSelectedAutoPreset(presetIdx); })
{
    setLookAndFeel(&lookAndFeel_);

    // Tab buttons
    limiterTabButton_.onClick = [this] { setActiveTab(0); };
    autoTabButton_.onClick = [this] { setActiveTab(1); };
    addAndMakeVisible(limiterTabButton_);
    addAndMakeVisible(autoTabButton_);

    configureKnob(gainSlider_, gainLabel_, "INPUT GAIN", apex::ui::Colors::accentCyan);
    configureKnob(ceilingSlider_, ceilingLabel_, "OUTPUT CEILING", apex::ui::Colors::accentAmber);
    configureKnob(releaseSlider_, releaseLabel_, "RELEASE", apex::ui::Colors::accentViolet);
    configureKnob(lookaheadSlider_, lookaheadLabel_, "LOOKAHEAD", apex::ui::Colors::accentViolet);
    configureKnob(stereoLinkSlider_, stereoLinkLabel_, "STEREO LINK", apex::ui::Colors::accentViolet);

    oversamplingBox_.addItemList({ "1x (Off)", "2x", "4x (True Peak)" }, 1);
    addAndMakeVisible(oversamplingBox_);

    oversamplingLabel_.setText("OVERSAMPLING", juce::dontSendNotification);
    oversamplingLabel_.setJustificationType(juce::Justification::centredLeft);
    oversamplingLabel_.setColour(juce::Label::textColourId, apex::ui::Colors::textSecondary);
    oversamplingLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    addAndMakeVisible(oversamplingLabel_);

    autoReleaseButton_.setColour(juce::ToggleButton::tickColourId, apex::ui::Colors::accentViolet);
    addAndMakeVisible(autoReleaseButton_);

    bypassButton_.setColour(juce::ToggleButton::tickColourId, apex::ui::Colors::accentRed);
    addAndMakeVisible(bypassButton_);

    addAndMakeVisible(inputMeter_);
    addAndMakeVisible(grMeter_);
    addAndMakeVisible(outputMeter_);
    addAndMakeVisible(lufsPanel_);
    addChildComponent(autoPanel_);

    auto& apvts = audioProcessor_.getAPVTS();
    gainAttachment_ = std::make_unique<SliderAttachment>(apvts, "gain", gainSlider_);
    ceilingAttachment_ = std::make_unique<SliderAttachment>(apvts, "ceiling", ceilingSlider_);
    releaseAttachment_ = std::make_unique<SliderAttachment>(apvts, "release", releaseSlider_);
    lookaheadAttachment_ = std::make_unique<SliderAttachment>(apvts, "lookahead", lookaheadSlider_);
    stereoLinkAttachment_ = std::make_unique<SliderAttachment>(apvts, "stereoLink", stereoLinkSlider_);
    oversamplingAttachment_ = std::make_unique<ComboAttachment>(apvts, "oversampling", oversamplingBox_);
    autoReleaseAttachment_ = std::make_unique<ButtonAttachment>(apvts, "autoRelease", autoReleaseButton_);
    bypassAttachment_ = std::make_unique<ButtonAttachment>(apvts, "bypass", bypassButton_);

    setSize(780, 480);
    setActiveTab(0);
    startTimerHz(30);
}

ApexLimiterAudioProcessorEditor::~ApexLimiterAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void ApexLimiterAudioProcessorEditor::setActiveTab(int tabIndex)
{
    activeTab_ = tabIndex;
    const bool showLimiter = (activeTab_ == 0);
    const bool showAuto = (activeTab_ == 1);

    gainSlider_.setVisible(showLimiter);
    gainLabel_.setVisible(showLimiter);
    ceilingSlider_.setVisible(showLimiter);
    ceilingLabel_.setVisible(showLimiter);
    releaseSlider_.setVisible(showLimiter);
    releaseLabel_.setVisible(showLimiter);
    lookaheadSlider_.setVisible(showLimiter);
    lookaheadLabel_.setVisible(showLimiter);
    stereoLinkSlider_.setVisible(showLimiter);
    stereoLinkLabel_.setVisible(showLimiter);
    autoReleaseButton_.setVisible(showLimiter);
    inputMeter_.setVisible(showLimiter);
    grMeter_.setVisible(showLimiter);
    outputMeter_.setVisible(showLimiter);
    lufsPanel_.setVisible(showLimiter);

    autoPanel_.setVisible(showAuto);

    limiterTabButton_.setColour(juce::TextButton::buttonColourId,
                                showLimiter ? apex::ui::Colors::accentCyan.withAlpha(0.25f) : apex::ui::Colors::meterTrack);
    limiterTabButton_.setColour(juce::TextButton::textColourOffId,
                                showLimiter ? apex::ui::Colors::textPrimary : apex::ui::Colors::textSecondary);

    autoTabButton_.setColour(juce::TextButton::buttonColourId,
                             showAuto ? apex::ui::Colors::accentCyan.withAlpha(0.25f) : apex::ui::Colors::meterTrack);
    autoTabButton_.setColour(juce::TextButton::textColourOffId,
                             showAuto ? apex::ui::Colors::textPrimary : apex::ui::Colors::textSecondary);

    repaint();
}

void ApexLimiterAudioProcessorEditor::configureKnob(juce::Slider& slider, juce::Label& label,
                                                    const juce::String& title, juce::Colour accent)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 20);
    slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour(juce::Slider::textBoxTextColourId, apex::ui::Colors::textPrimary);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, apex::ui::Colors::meterTrack);
    addAndMakeVisible(slider);

    label.setText(title, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, apex::ui::Colors::textSecondary);
    label.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    addAndMakeVisible(label);
}

void ApexLimiterAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(apex::ui::Colors::background);

    // Header bar
    auto header = getLocalBounds().removeFromTop(50);
    g.setColour(apex::ui::Colors::panelBg);
    g.fillRect(header);
    g.setColour(apex::ui::Colors::panelBorder);
    g.drawLine(0.0f, 50.0f, static_cast<float>(getWidth()), 50.0f, 1.0f);

    g.setColour(apex::ui::Colors::textPrimary);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("APEX LIMITER", 18, 8, 170, 22, juce::Justification::centredLeft);

    g.setColour(apex::ui::Colors::accentCyan);
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText("TRUE PEAK  |  BS.1770-4", 18, 29, 170, 14, juce::Justification::centredLeft);

    if (activeTab_ == 0)
    {
        // Main controls card
        auto mainCard = juce::Rectangle<float>(16.0f, 64.0f, 360.0f, 400.0f);
        g.setColour(apex::ui::Colors::panelBg);
        g.fillRoundedRectangle(mainCard, 8.0f);
        g.setColour(apex::ui::Colors::panelBorder);
        g.drawRoundedRectangle(mainCard, 8.0f, 1.0f);

        // Meters card
        auto metersCard = juce::Rectangle<float>(390.0f, 64.0f, 152.0f, 400.0f);
        g.setColour(apex::ui::Colors::panelBg);
        g.fillRoundedRectangle(metersCard, 8.0f);
        g.setColour(apex::ui::Colors::panelBorder);
        g.drawRoundedRectangle(metersCard, 8.0f, 1.0f);
    }
}

void ApexLimiterAudioProcessorEditor::resized()
{
    // Header tab switcher + controls
    limiterTabButton_.setBounds(200, 12, 84, 26);
    autoTabButton_.setBounds(290, 12, 74, 26);

    bypassButton_.setBounds(getWidth() - 96, 12, 80, 26);
    oversamplingLabel_.setBounds(getWidth() - 352, 12, 100, 26);
    oversamplingBox_.setBounds(getWidth() - 252, 12, 142, 26);

    // Left panel: Limiter Controls (360 x 400 at x=16, y=64)
    auto leftPanel = juce::Rectangle<int>(16, 64, 360, 400).reduced(14, 14);

    // Hero knobs: Input Gain + Output Ceiling
    auto heroRow = leftPanel.removeFromTop(165);
    auto gainBox = heroRow.removeFromLeft(heroRow.getWidth() / 2);
    auto ceilingBox = heroRow;

    gainLabel_.setBounds(gainBox.removeFromTop(18));
    gainSlider_.setBounds(gainBox.reduced(6, 2));

    ceilingLabel_.setBounds(ceilingBox.removeFromTop(18));
    ceilingSlider_.setBounds(ceilingBox.reduced(6, 2));

    leftPanel.removeFromTop(12);

    // Secondary knobs: Release, Lookahead, Stereo Link
    auto secRow = leftPanel.removeFromTop(135);
    const int colW = secRow.getWidth() / 3;

    auto relBox = secRow.removeFromLeft(colW);
    releaseLabel_.setBounds(relBox.removeFromTop(18));
    releaseSlider_.setBounds(relBox.reduced(2, 2));

    auto lookBox = secRow.removeFromLeft(colW);
    lookaheadLabel_.setBounds(lookBox.removeFromTop(18));
    lookaheadSlider_.setBounds(lookBox.reduced(2, 2));

    auto linkBox = secRow;
    stereoLinkLabel_.setBounds(linkBox.removeFromTop(18));
    stereoLinkSlider_.setBounds(linkBox.reduced(2, 2));

    leftPanel.removeFromTop(14);
    autoReleaseButton_.setBounds(leftPanel.removeFromTop(30).withSizeKeepingCentre(140, 28));

    // Middle panel: IN / GR / OUT meters (152 x 400 at x=390, y=64)
    auto meterPanel = juce::Rectangle<int>(390, 64, 152, 400).reduced(8, 10);
    const int mW = meterPanel.getWidth() / 3;
    inputMeter_.setBounds(meterPanel.removeFromLeft(mW));
    grMeter_.setBounds(meterPanel.removeFromLeft(mW));
    outputMeter_.setBounds(meterPanel);

    // Right panel: LUFS & True Peak
    lufsPanel_.setBounds(556, 64, getWidth() - 556 - 16, 400);

    // AUTO tab panel (full body)
    autoPanel_.setBounds(16, 64, getWidth() - 32, 400);
}

void ApexLimiterAudioProcessorEditor::timerCallback()
{
    const auto snap = audioProcessor_.getMeteringSnapshot();
    inputMeter_.setStereoLevelsDb(snap.inputPeakDbL, snap.inputPeakDbR);
    grMeter_.setGainReductionDb(snap.gainReductionDb);
    outputMeter_.setStereoLevelsDb(snap.outputPeakDbL, snap.outputPeakDbR);
    lufsPanel_.updateValues(snap.momentaryLufs, snap.shortTermLufs,
                            snap.integratedLufs, snap.lraLu,
                            snap.truePeakDb, snap.truePeakHoldDb);

    const auto autoSnap = audioProcessor_.getAutoAnalysisSnapshot();
    apex::ui::AutoPanel::Status autoStatus;
    autoStatus.state = static_cast<apex::ui::AutoPanel::State>(autoSnap.state);
    autoStatus.presetIndex = autoSnap.presetIndex;
    autoStatus.progress = autoSnap.progress;
    autoStatus.elapsedSeconds = autoSnap.elapsedSeconds;
    autoStatus.measuredInputLufs = autoSnap.measuredInputLufs;
    autoStatus.measuredInputPeakDb = autoSnap.measuredInputPeakDb;
    autoStatus.appliedGainDb = autoSnap.appliedGainDb;
    autoStatus.appliedCeilingDb = autoSnap.appliedCeilingDb;
    autoPanel_.updateStatus(autoStatus);
}
