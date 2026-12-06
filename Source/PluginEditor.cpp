#include "PluginEditor.h"

AeroSphere32OutAzimuthFXEditor::AeroSphere32OutAzimuthFXEditor(AeroSphere32OutAzimuthFXProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    auto setupSlider = [this](juce::Slider& s, juce::Label& l, const juce::String& title, const juce::String& suffix)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
        s.setTextValueSuffix(suffix);
        addAndMakeVisible(s);

        l.setText(title, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setColour(juce::Label::textColourId, juce::Colours::white);
        addAndMakeVisible(l);
    };

    setupSlider(azimuthSlider, azimuthLabel, "AZIMUTH CONTROL", " deg");
    setupSlider(elevationSlider, elevationLabel, "ELEVATION", " deg");
    setupSlider(activeChSlider, activeChLabel, "REAL OUTS", " CH");
    setupSlider(spanSlider, spanLabel, "32CH SPREAD", " %");

    keepRotToggle.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
    addAndMakeVisible(keepRotToggle);

    statusLabel.setText("32 Line-by-Line IN & OUT | FL Azimuth Automation Ready", juce::dontSendNotification);
    statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xff7ee8fa));
    addAndMakeVisible(statusLabel);

    azimuthAttach = std::make_unique<SliderAttachment>(audioProcessor.apvts, "azimuth_deg", azimuthSlider);
    elevationAttach = std::make_unique<SliderAttachment>(audioProcessor.apvts, "elevation_deg", elevationSlider);
    activeChAttach = std::make_unique<SliderAttachment>(audioProcessor.apvts, "active_channels", activeChSlider);
    spanAttach = std::make_unique<SliderAttachment>(audioProcessor.apvts, "azimuth_span", spanSlider);
    keepRotAttach = std::make_unique<ButtonAttachment>(audioProcessor.apvts, "rotation_passthrough", keepRotToggle);

    setSize(620, 310);
    startTimerHz(15);
}

void AeroSphere32OutAzimuthFXEditor::timerCallback()
{
    const float az = audioProcessor.getCurrentAzimuthDeg();
    const int ch = audioProcessor.getActiveChannelsCount();
    statusLabel.setText(
        "Azimuth Control: " + juce::String(az, 1) + " deg  |  32 IN / " + juce::String(ch) + " OUT Active",
        juce::dontSendNotification);
}

void AeroSphere32OutAzimuthFXEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff0d131a));
    g.setColour(juce::Colour(0xff182430));
    g.fillRect(0, 0, getWidth(), 42);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(15.5f, juce::Font::bold));
    g.drawText("AEROSPHERE 32-IN / 32-OUT AZIMUTH FX  |  FL AUTOMATION READY", 14, 0, getWidth() - 28, 42,
               juce::Justification::centredLeft);
}

void AeroSphere32OutAzimuthFXEditor::resized()
{
    auto area = getLocalBounds().reduced(12);
    area.removeFromTop(38);

    auto topInfo = area.removeFromTop(34);
    keepRotToggle.setBounds(topInfo.removeFromRight(175));
    statusLabel.setBounds(topInfo);

    area.removeFromTop(6);
    const int colW = area.getWidth() / 4;
    juce::Slider* sliders[] = { &azimuthSlider, &elevationSlider, &activeChSlider, &spanSlider };
    juce::Label* labels[] = { &azimuthLabel, &elevationLabel, &activeChLabel, &spanLabel };

    for (int i = 0; i < 4; ++i)
    {
        auto col = area.removeFromLeft(colW).reduced(4);
        labels[i]->setBounds(col.removeFromTop(20));
        sliders[i]->setBounds(col);
    }
}
