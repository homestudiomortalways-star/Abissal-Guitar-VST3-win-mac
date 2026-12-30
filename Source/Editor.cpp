#include "Editor.h"

namespace
{
const juce::Colour bg { 0xff0c0d0f }, card { 0xff16181c }, line { 0xff2a2e35 },
                   bone { 0xffd9d4c5 }, acid { 0xff8cff4a }, dim { 0xff7d8188 };
constexpr int W = 960, H = 620;
}

Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, dim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, bone);
    for (auto id : { (int) juce::ComboBox::backgroundColourId, (int) juce::TextButton::buttonColourId,
                     (int) juce::PopupMenu::backgroundColourId })
        setColour (id, card);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::textColourId, bone);
    setColour (juce::ComboBox::arrowColourId, acid);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, acid.withAlpha (.25f));
    setColour (juce::TextButton::textColourOffId, bone);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                             float a0, float a1, juce::Slider&)
{
    auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * .5f;
    const auto c = r.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    juce::Path back, value;
    back.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
    value.addCentredArc (c.x, c.y, rad, rad, 0, a0, ang, true);
    g.setColour (line);  g.strokePath (back, juce::PathStrokeType (3));
    g.setColour (acid);  g.strokePath (value, juce::PathStrokeType (3));
    g.setColour (juce::Colour (0xff22252a));
    g.fillEllipse (juce::Rectangle<float> (rad * 1.5f, rad * 1.5f).withCentre (c));
    g.setColour (bone);
    g.drawLine ({ c.getPointOnCircumference (rad * .25f, ang), c.getPointOnCircumference (rad * .7f, ang) }, 2.5f);
}

void AbissalEditor::knob (const char* id, const char* text, int x, int y)
{
    auto* k = knobs.add (new Knob());
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    k->slider.textFromValueFunction = [s = &k->slider] (double v)
    {
        return juce::String (v, s->getMaximum() - s->getMinimum() > 20 ? 0 : s->getMaximum() > 1 ? 1 : 2);
    };
    k->slider.updateText();
    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    k->label.setBounds (x, y, 90, 18);
    k->slider.setBounds (x, y + 18, 90, 88);
    panel.addAndMakeVisible (k->label);
    panel.addAndMakeVisible (k->slider);
}

void AbissalEditor::choice (const char* id, const char* text, int x, int y)
{
    auto* c = choices.add (new Choice());
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->box.addItemList (prm->choices, 1);
    c->att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c->box);
    c->label.setText (text, juce::dontSendNotification);
    c->label.setJustificationType (juce::Justification::centred);
    c->label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    c->label.setBounds (x, y, 110, 18);
    c->box.setBounds (x, y + 36, 110, 28);
    panel.addAndMakeVisible (c->label);
    panel.addAndMakeVisible (c->box);
}

AbissalEditor::AbissalEditor (AbissalProcessor& pr) : AudioProcessorEditor (pr), proc (pr)
{
    setLookAndFeel (&look);
    addAndMakeVisible (panel);
    panel.setInterceptsMouseClicks (false, true);

    // linha 1: entrada e pedal
    knob ("input", "ENTRADA", 30, 110);   knob ("gate", "GATE", 125, 110);
    choice ("pedal", "PEDAL", 270, 110);  knob ("drive", "DRIVE", 395, 110);  knob ("tight", "TIGHT", 490, 110);
    knob ("output", "SAIDA", 840, 110);
    // linha 2: amp
    choice ("channel", "CANAL", 30, 268);
    const char* ids[]   = { "gain", "bass", "mid", "treble", "presence", "depth", "master" };
    const char* names[] = { "GANHO", "GRAVES", "MEDIOS", "AGUDOS", "PRESENCA", "DEPTH", "MASTER" };
    for (int i = 0; i < 7; ++i) knob (ids[i], names[i], 170 + i * 108, 268);
    // linha 3: caixa e EQ
    knob ("mic", "MICROFONE", 30, 426);
    knob ("eqlow", "100 Hz", 270, 426); knob ("eqmid", "750 Hz", 365, 426); knob ("eqhigh", "5 kHz", 460, 426);
    // linha 3: efeitos
    choice ("doubler", "DOBRA", 570, 426);
    knob ("delaymix", "DELAY", 685, 426); knob ("delayms", "TEMPO ms", 770, 426);
    knob ("feedback", "REPETE", 855, 426);
    knob ("reverb", "REVERB", 742, 110);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presets.addItem (proc.getProgramName (i), i + 1);
    presets.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presets.onChange = [this] { proc.setCurrentProgram (presets.getSelectedId() - 1); };
    presets.setBounds (700, 28, 230, 32);
    panel.addAndMakeVisible (presets);

    load.setBounds (30, 564, 110, 28);
    clear.setBounds (148, 564, 110, 28);
    irLabel.setBounds (268, 564, 400, 28);
    irLabel.setText (proc.irName(), juce::dontSendNotification);
    load.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Escolha um IR de caixa", juce::File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            irLabel.setText (proc.loadIR (f) ? proc.irName() : juce::String ("Arquivo invalido"), juce::dontSendNotification);
        });
    };
    clear.onClick = [this] { proc.clearIR(); irLabel.setText (proc.irName(), juce::dontSendNotification); };
    panel.addAndMakeVisible (load);
    panel.addAndMakeVisible (clear);
    panel.addAndMakeVisible (irLabel);

    setResizable (true, true);
    setResizeLimits (W * 3 / 4, H * 3 / 4, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H);
}

AbissalEditor::~AbissalEditor() { setLookAndFeel (nullptr); }

void AbissalEditor::resized()
{
    panel.setBounds (0, 0, W, H);
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / W));
}

void AbissalEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / W));
    g.setColour (bone);
    g.setFont (juce::FontOptions (44.0f, juce::Font::bold));
    g.drawText ("ABISSAL", 30, 16, 300, 48, juce::Justification::centredLeft);
    g.setColour (acid);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("AMPLIFICADOR PARA METAL EXTREMO", 32, 60, 400, 18, juce::Justification::centredLeft);

    auto box = [&g] (int x, int y, int w, const char* title)
    {
        g.setColour (card); g.fillRoundedRectangle ((float) x, (float) y, (float) w, 148.0f, 8.0f);
        g.setColour (line); g.drawRoundedRectangle ((float) x, (float) y, (float) w, 148.0f, 8.0f, 1.0f);
        g.setColour (dim);  g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (title, x + 10, y + 5, 200, 14, juce::Justification::centredLeft);
    };
    box (20, 90, 220, "ENTRADA");  box (256, 90, 340, "PEDAL");   box (730, 90, 210, "AMBIENTE / SAIDA");
    box (20, 248, 920, "CABECOTE");
    box (20, 406, 225, "CAIXA");   box (256, 406, 300, "EQUALIZADOR"); box (565, 406, 375, "EFEITOS");
}

juce::AudioProcessorEditor* AbissalProcessor::createEditor() { return new AbissalEditor (*this); }
