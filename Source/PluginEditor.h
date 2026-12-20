#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
// Look and feel: knobs, fader, lit push buttons and menus for the rack-module UI
class C73LookAndFeel : public juce::LookAndFeel_V4
{
public:
    C73LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 22; }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};

// Slider that only responds inside its circle (so concentric knobs and nearby legends work)
class RoundSlider : public juce::Slider
{
public:
    bool hitTest (int x, int y) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float r = 0.5f * (float) juce::jmin (getWidth(), getHeight());
        return c.getDistanceFrom ({ (float) x, (float) y }) <= r;
    }
};

// Two-position bat-handle toggle switch, labelled on each side
class ToggleSwitch : public juce::Button
{
public:
    ToggleSwitch (const juce::String& title, const juce::String& offText, const juce::String& onText);
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::String title, offText, onText;
};

// Moving-coil style VU meter fed from the processor's output mean square
class VuMeter : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit VuMeter (Channel73Processor&);
    ~VuMeter() override { stopTimer(); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    Channel73Processor& proc;
    double needle = 0.0, velocity = 0.0;   // needle position, 0..1 of the scale
    double drawn = -1.0;
};

//==============================================================================
// Fixed-size logical panel (kW x kH); the editor scales it.
class C73Panel : public juce::Component, private juce::Timer
{
public:
    explicit C73Panel (Channel73Processor&);
    ~C73Panel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int kW = 420, kH = 940;
    static constexpr int kModuleW = 252;   // the tall module; the strip to its right holds the extras

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Hotspot { juce::Rectangle<float> area; const char* paramId; float value; };

    void timerCallback() override;
    void setupKnob (juce::Slider&, const char* style, const char* tip);
    void setupLit (juce::TextButton&, const juce::String& text, const char* tip, bool toggles);
    void setParam (const char* id, float value);
    float getParam (const char* id) const;

    // legends
    void drawScale (juce::Graphics&, juce::Rectangle<int> knob, float labelRadius, const juce::StringArray& labels,
                    const char* paramId, bool dark, float fontSize, bool clickable);
    void drawDots (juce::Graphics&, juce::Rectangle<int> knob, float radius, int count, juce::Colour,
                   float startAngle, float endAngle);
    void drawDots (juce::Graphics&, juce::Rectangle<int> knob, float radius, int count, juce::Colour);
    void drawInputScale (juce::Graphics&);

    // The sensitivity switch covers both inputs, as on the hardware: one stepped knob,
    // clockwise OFF, MIC -20 .. -80, LINE -20 .. +10, OFF. It drives the inputMic, micGain
    // and lineGain parameters (kept separate for automation and saved sessions).
    static constexpr int kInputPositions = 22;
    int inputPosFromParams() const;
    void applyInputPos (int pos, bool asGesture);
    static juce::String inputPosText (int pos);
    void drawFaderScale (juce::Graphics&);
    void drawScrew (juce::Graphics&, juce::Point<float>, float angle);
    void drawCaption (juce::Graphics&, juce::Rectangle<int> knob, int dy, const juce::String& text, int icon, juce::Colour);

    Channel73Processor& proc;
    C73LookAndFeel lnf;
    juce::Image hammertone;

    RoundSlider inputKnob, highGain, midFreq, midGain, lowFreq, lowGain, lowCut, output;
    juce::Slider level;
    juce::TextButton eqlBtn, phaseBtn;
    bool inputDragging = false, inputSyncing = false;
    ToggleSwitch zSwitch { "MIC Z", "LO", "HI" }, padSwitch { "PAD", "0", "-20" }, powerSwitch { "POWER", "OFF", "ON" };
    juce::ComboBox quality, presets;
    VuMeter vu;

    std::unique_ptr<SA> aHigh, aMidF, aMidG, aLowF, aLowG, aCut, aLevel, aOut;
    std::unique_ptr<BA> aZ, aPad, aPhase, aEql, aPower;
    std::unique_ptr<CA> aQuality;

    std::vector<Hotspot> hotspots;
    juce::TooltipWindow tooltips { this, 700 };
    int lastProgram = -1;
    uint64_t lastStateHash = 0;
};

class Channel73Editor : public juce::AudioProcessorEditor
{
public:
    explicit Channel73Editor (Channel73Processor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff121213)); }

private:
    C73Panel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Channel73Editor)
};
