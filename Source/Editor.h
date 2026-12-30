#pragma once
#include "Processor.h"

struct Look : juce::LookAndFeel_V4
{
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

class AbissalEditor : public juce::AudioProcessorEditor
{
public:
    explicit AbissalEditor (AbissalProcessor&);
    ~AbissalEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    void knob (const char* id, const char* text, int x, int y);
    void choice (const char* id, const char* text, int x, int y);

    AbissalProcessor& proc;
    Look look;
    juce::Component panel;     // layout fixo, escalado junto com a janela
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Choice> choices;
    juce::ComboBox presets;
    juce::TextButton load { "Carregar IR" }, clear { "Caixa interna" };
    juce::Label irLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AbissalEditor)
};
