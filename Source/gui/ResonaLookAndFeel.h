#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace resona::gui
{
/** Shared colour palette: anthracite body, natural wood frame, cream controls
    with warm incandescent illumination. */
namespace palette
{
    inline const juce::Colour anthracite     { 0xff26282b };
    inline const juce::Colour anthraciteDeep { 0xff1c1e20 };
    inline const juce::Colour panel          { 0xff2e3034 };
    inline const juce::Colour hairline       { 0xff3d4045 };
    inline const juce::Colour text           { 0xffe8e2d6 };
    inline const juce::Colour textDim        { 0xff9c978e };
    inline const juce::Colour cream          { 0xfff1ead9 };
    inline const juce::Colour warmGlow       { 0xffffc66b };
    inline const juce::Colour woodLight      { 0xff9a6a3f };
    inline const juce::Colour woodDark       { 0xff5f3d21 };
    inline const juce::Colour knobBlack      { 0xff151617 };
    inline const juce::Colour metal          { 0xffb9bcbf };
}

/** Knob styles; the material establishes visual hierarchy. */
enum class KnobStyle { MatteBlack, BrushedMetal, Pearl };

class ResonaLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    ResonaLookAndFeel();

    static constexpr const char* knobStyleProperty = "resonaKnobStyle";
    static void setKnobStyle (juce::Slider& s, KnobStyle style);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

/** Draws the wooden frame around the anthracite body. The grain is generated
    procedurally once per size and cached, so repaints stay cheap. */
class WoodFrame
{
public:
    void draw (juce::Graphics& g, juce::Rectangle<int> bounds, float frameThickness);

private:
    juce::Image cache;
    juce::Rectangle<int> cachedBounds;
    float cachedThickness = 0.0f;
};
} // namespace resona::gui
