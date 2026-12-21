#include "ResonaLookAndFeel.h"

namespace resona::gui
{
ResonaLookAndFeel::ResonaLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, palette::anthracite);
    setColour (juce::Label::textColourId, palette::text);
    setColour (juce::Slider::textBoxTextColourId, palette::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, palette::anthraciteDeep);
    setColour (juce::ComboBox::backgroundColourId, palette::anthraciteDeep);
    setColour (juce::ComboBox::textColourId, palette::text);
    setColour (juce::ComboBox::outlineColourId, palette::hairline);
    setColour (juce::ComboBox::arrowColourId, palette::textDim);
    setColour (juce::PopupMenu::backgroundColourId, palette::anthraciteDeep);
    setColour (juce::PopupMenu::textColourId, palette::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, palette::hairline);
    setColour (juce::PopupMenu::highlightedTextColourId, palette::cream);
    setColour (juce::BubbleComponent::backgroundColourId, palette::anthraciteDeep);
    setColour (juce::BubbleComponent::outlineColourId, palette::hairline);
    setColour (juce::TooltipWindow::textColourId, palette::text);
}

void ResonaLookAndFeel::setKnobStyle (juce::Slider& s, KnobStyle style)
{
    s.getProperties().set (knobStyleProperty, static_cast<int> (style));
}

void ResonaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float startAngle, float endAngle, juce::Slider& slider)
{
    const auto style = static_cast<KnobStyle> (static_cast<int> (slider.getProperties().getWithDefault (knobStyleProperty, 0)));
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = diameter * 0.5f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Value arc: a thin, warm track that shows position at a glance.
    const float arcRadius = radius - 1.5f;
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (palette::hairline);
    g.strokePath (track, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (palette::warmGlow.withAlpha (slider.isEnabled() ? 0.85f : 0.3f));
    g.strokePath (value, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Knob body.
    const float bodyRadius = radius * 0.74f;
    const auto body = juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre);

    juce::Colour top, bottom, indicator;
    switch (style)
    {
        case KnobStyle::BrushedMetal: top = palette::metal.brighter (0.2f); bottom = palette::metal.darker (0.45f); indicator = palette::knobBlack; break;
        case KnobStyle::Pearl:        top = palette::cream;                  bottom = palette::cream.darker (0.25f); indicator = palette::knobBlack; break;
        case KnobStyle::MatteBlack:
        default:                      top = juce::Colour (0xff2a2c2e);      bottom = palette::knobBlack;            indicator = palette::cream; break;
    }

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (body.translated (0.0f, 1.5f));
    g.setGradientFill (juce::ColourGradient (top, body.getCentreX(), body.getY(), bottom, body.getCentreX(), body.getBottom(), false));
    g.fillEllipse (body);

    if (style == KnobStyle::BrushedMetal)
    {
        // A few concentric hairlines suggest brushing without heavy texture.
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        for (float r = bodyRadius * 0.3f; r < bodyRadius; r += bodyRadius * 0.12f)
            g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre), 0.6f);
    }

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawEllipse (body.reduced (0.5f), 1.0f);

    // Position indicator.
    juce::Path pointer;
    const float pointerLength = bodyRadius * 0.62f;
    const float pointerWidth = std::max (1.5f, bodyRadius * 0.11f);
    pointer.addRoundedRectangle (-pointerWidth * 0.5f, -bodyRadius + bodyRadius * 0.14f, pointerWidth, pointerLength, pointerWidth * 0.5f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (indicator);
    g.fillPath (pointer);
}

void ResonaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool down)
{
    // Cream key with a warm backlight when on, like a vintage indicator lamp.
    const auto bounds = button.getLocalBounds().toFloat().reduced (1.5f);
    const float corner = std::min (bounds.getHeight() * 0.25f, 5.0f);
    const bool on = button.getToggleState();

    if (on)
    {
        g.setColour (palette::warmGlow.withAlpha (0.25f));
        g.fillRoundedRectangle (bounds.expanded (1.5f), corner + 1.5f);
    }

    const auto face = on ? palette::cream.interpolatedWith (palette::warmGlow, 0.35f)
                         : palette::cream.withMultipliedBrightness (0.62f);
    g.setColour (down ? face.darker (0.1f) : (highlighted ? face.brighter (0.05f) : face));
    g.fillRoundedRectangle (bounds, corner);

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (bounds, corner, 1.0f);

    g.setColour (on ? palette::anthraciteDeep : palette::anthracite.withAlpha (0.8f));
    g.setFont (juce::Font (juce::FontOptions (std::max (9.0f, bounds.getHeight() * 0.42f), juce::Font::bold)));
    g.drawFittedText (button.getButtonText(), bounds.toNearestInt(), juce::Justification::centred, 1);
}

void ResonaLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                      int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    const float arrowSize = height * 0.22f;
    juce::Path arrow;
    const float ax = width - height * 0.5f, ay = height * 0.5f;
    arrow.addTriangle (ax - arrowSize, ay - arrowSize * 0.5f, ax + arrowSize, ay - arrowSize * 0.5f, ax, ay + arrowSize * 0.6f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

juce::Font ResonaLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return juce::Font (juce::FontOptions (std::max (10.0f, box.getHeight() * 0.5f)));
}

juce::Label* ResonaLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return label;
}

void WoodFrame::draw (juce::Graphics& g, juce::Rectangle<int> bounds, float frameThickness)
{
    if (cache.isNull() || bounds != cachedBounds || frameThickness != cachedThickness)
    {
        cachedBounds = bounds;
        cachedThickness = frameThickness;
        cache = juce::Image (juce::Image::ARGB, std::max (1, bounds.getWidth()), std::max (1, bounds.getHeight()), true);

        juce::Graphics ig (cache);
        const auto area = cache.getBounds().toFloat();
        const float corner = frameThickness * 0.9f;

        ig.setGradientFill (juce::ColourGradient (palette::woodLight, 0.0f, 0.0f,
                                                  palette::woodDark, area.getWidth(), area.getHeight(), false));
        ig.fillRoundedRectangle (area, corner);

        // Procedural grain: thin, slightly wavy lines with seeded variation so
        // the frame looks the same every time it is opened.
        juce::Random rng (20261220);
        for (int i = 0; i < 140; ++i)
        {
            const float yBase = rng.nextFloat() * area.getHeight();
            const float amp = 1.0f + rng.nextFloat() * 4.0f;
            const float period = 120.0f + rng.nextFloat() * 380.0f;
            const float phase = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            juce::Path grain;
            grain.startNewSubPath (0.0f, yBase);
            for (float xg = 0.0f; xg <= area.getWidth(); xg += 8.0f)
                grain.lineTo (xg, yBase + amp * std::sin (phase + xg / period * juce::MathConstants<float>::twoPi));
            ig.setColour ((rng.nextBool() ? juce::Colours::black : juce::Colours::white)
                              .withAlpha (0.025f + rng.nextFloat() * 0.05f));
            ig.strokePath (grain, juce::PathStrokeType (0.6f + rng.nextFloat() * 1.2f));
        }

        // Soft bevel highlight on the top edge and shadow on the inner edge.
        ig.setColour (juce::Colours::white.withAlpha (0.10f));
        ig.drawRoundedRectangle (area.reduced (1.0f), corner, 1.2f);
        const auto inner = area.reduced (frameThickness);
        ig.setColour (juce::Colours::black.withAlpha (0.45f));
        ig.drawRoundedRectangle (inner.expanded (1.0f), corner * 0.4f, 2.0f);
    }

    g.drawImageAt (cache, bounds.getX(), bounds.getY());
}
} // namespace resona::gui
