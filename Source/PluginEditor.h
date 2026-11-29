#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
// Western desert look: wooden signs, silver & turquoise concho knobs
class WesternLookAndFeel : public juce::LookAndFeel_V4
{
public:
    WesternLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (UnclePecosAudioProcessor&, int paramIndex, const juce::String& title);
    void resized() override;
    void setLabelAtRight (bool r) { labelRight = r; resized(); }
    juce::Slider slider;
private:
    juce::Label label;
    bool labelRight = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// Row of wooden-sign buttons bound to a choice parameter
class ChoiceSigns : public juce::Component
{
public:
    ChoiceSigns (UnclePecosAudioProcessor&, int paramIndex, const juce::StringArray& labels, const juce::String& style, bool vertical);
    void resized() override;
    std::function<void (int)> onChange;
private:
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    bool vertical = false;
};

//==============================================================================
class UnclePecosAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit UnclePecosAudioProcessorEditor (UnclePecosAudioProcessor&);
    ~UnclePecosAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void savePresetAs();
    void deletePreset();
    void stepPreset (int delta);
    void buildSaloonImage();

    UnclePecosAudioProcessor& proc;
    WesternLookAndFeel lnf;
    juce::Image saloon;

    juce::TextButton powerButton { "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;

    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, saveAsButton { "SAVE AS" }, deleteButton { "DELETE" };
    juce::ComboBox presetBox;
    std::unique_ptr<juce::AlertWindow> dialog;

    ChoiceSigns bodySigns, pickupSigns;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::Rectangle<int> presetArea, signArea, shelfArea, barTop, guitarPanel, tonePanel, saloonPanel, outPanel, blurbArea;
    bool lastDirty = false;
    int lastBody = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UnclePecosAudioProcessorEditor)
};
