#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <BinaryData.h>

// Visual compartilhado pelos plugins da Green View Records
namespace theme
{
    inline const juce::Colour bg      { 0xff0b0e13 };
    inline const juce::Colour panel   { 0xff141922 };
    inline const juce::Colour panelHi { 0xff1e2531 };
    inline const juce::Colour text    { 0xffe9eef5 };
    inline const juce::Colour dim     { 0xff8593a6 };

    inline juce::Image getLogo()
    {
        return juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    }

    inline juce::String noteName (int midi)
    {
        static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (n[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1);
    }

    inline juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    // fundo + marca d'agua do logo + cabecalho
    inline void paintBackground (juce::Graphics& g, juce::Rectangle<int> full, int headerHeight,
                                 const juce::String& title, const juce::String& subtitle,
                                 juce::Colour accent, const juce::Image& logo)
    {
        g.fillAll (bg);

        if (logo.isValid())
        {
            g.setOpacity (0.045f);
            const int s = juce::jmin (full.getWidth(), full.getHeight()) * 9 / 10;
            g.drawImageWithin (logo, full.getCentreX() - s / 2, full.getCentreY() - s / 2 + headerHeight / 2,
                               s, s, juce::RectanglePlacement::centred);
        }

        auto header = full.removeFromTop (headerHeight);
        g.setGradientFill (juce::ColourGradient (panelHi, 0.0f, 0.0f, panel, 0.0f, (float) headerHeight, false));
        g.fillRect (header);
        g.setColour (accent);
        g.fillRect (header.getX(), header.getBottom() - 2, header.getWidth(), 2);

        auto inner = header.reduced (16, 10);
        if (logo.isValid())
        {
            const int lh = inner.getHeight();
            const int lw = (int) ((float) lh * (float) logo.getWidth() / (float) logo.getHeight());
            g.setOpacity (1.0f);
            g.drawImageWithin (logo, inner.getX(), inner.getY(), lw, lh, juce::RectanglePlacement::centred);
            inner.removeFromLeft (lw + 16);
        }

        g.setColour (text);
        g.setFont (font (28.0f, true));
        g.drawText (title, inner.removeFromTop (inner.getHeight() * 6 / 10), juce::Justification::bottomLeft);
        g.setColour (accent);
        g.setFont (font (13.0f));
        g.drawText (subtitle, inner, juce::Justification::topLeft);

        g.setColour (dim);
        g.setFont (font (12.0f));
        g.drawText ("Green View Records", header.reduced (16, 0), juce::Justification::centredRight);
    }

    inline void paintPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title = {})
    {
        g.setColour (panel.withAlpha (0.92f));
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
        if (title.isNotEmpty())
        {
            g.setColour (dim);
            g.setFont (font (11.5f, true));
            g.drawText (title.toUpperCase(), r.getX() + 14, r.getY() + 6, r.getWidth() - 28, 16, juce::Justification::centredLeft);
        }
    }
}

class ModernLNF : public juce::LookAndFeel_V4
{
public:
    explicit ModernLNF (juce::Colour accentColour) : accent (accentColour)
    {
        setColour (juce::ComboBox::backgroundColourId, theme::panelHi);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::textColourId, theme::text);
        setColour (juce::ComboBox::arrowColourId, accent);
        setColour (juce::PopupMenu::backgroundColourId, theme::panel);
        setColour (juce::PopupMenu::textColourId, theme::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId, theme::text);
        setColour (juce::Label::textColourId, theme::text);
        setColour (juce::Slider::textBoxTextColourId, theme::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::thumbColourId, accent);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const float arcR = radius - 3.0f;

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (theme::panelHi);
        g.strokePath (track, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float body = radius * 0.64f;
        g.setGradientFill (juce::ColourGradient (theme::panelHi.brighter (0.15f), centre.x, centre.y - body,
                                                 theme::panel, centre.x, centre.y + body, false));
        g.fillEllipse (centre.x - body, centre.y - body, body * 2.0f, body * 2.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.8f, -body + 3.0f, 3.6f, body * 0.45f, 1.8f);
        g.setColour (theme::text);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (2.0f);
        const float h = juce::jmin (r.getHeight(), 24.0f);
        auto pill = juce::Rectangle<float> (r.getX(), r.getCentreY() - h * 0.5f, h * 1.8f, h);
        const bool on = b.getToggleState();
        g.setColour (on ? accent : theme::panelHi);
        g.fillRoundedRectangle (pill, h * 0.5f);
        const float d = h - 6.0f;
        g.setColour (on ? juce::Colours::white : theme::dim);
        g.fillEllipse (on ? pill.getRight() - d - 3.0f : pill.getX() + 3.0f, pill.getY() + 3.0f, d, d);
        g.setColour (on ? theme::text : theme::dim);
        g.setFont (theme::font (13.0f));
        g.drawText (b.getButtonText(), (int) (pill.getRight() + 8.0f), b.getLocalBounds().getY(),
                    b.getWidth() - (int) (pill.getWidth() + 10.0f), b.getHeight(), juce::Justification::centredLeft);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
        g.setColour (theme::panelHi);
        g.fillRoundedRectangle (r, 7.0f);
        juce::Path arrow;
        const float cx = (float) width - 16.0f, cy = (float) height * 0.5f;
        arrow.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.0f);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return theme::font (14.0f); }

    juce::Colour accent;
};

// ---- helpers de controles ----
struct Knob
{
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;

    void init (juce::Component& parent, juce::AudioProcessorValueTreeState& apvts,
               const juce::String& id, const juce::String& name)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 18);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, theme::dim);
        label.setFont (theme::font (12.5f));
        parent.addAndMakeVisible (slider);
        parent.addAndMakeVisible (label);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
    }

    void setBounds (juce::Rectangle<int> r)
    {
        label.setBounds (r.removeFromTop (18));
        slider.setBounds (r);
    }
};

struct ChoiceBox
{
    juce::ComboBox box;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;

    void init (juce::Component& parent, juce::AudioProcessorValueTreeState& apvts,
               const juce::String& id, const juce::String& name)
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
            box.addItemList (p->choices, 1);
        label.setText (name, juce::dontSendNotification);
        label.setColour (juce::Label::textColourId, theme::dim);
        label.setFont (theme::font (12.5f));
        parent.addAndMakeVisible (box);
        parent.addAndMakeVisible (label);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, box);
    }

    void setBounds (juce::Rectangle<int> r)
    {
        label.setBounds (r.removeFromTop (18));
        box.setBounds (r.removeFromTop (30));
    }
};

struct Switch
{
    juce::ToggleButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;

    void init (juce::Component& parent, juce::AudioProcessorValueTreeState& apvts,
               const juce::String& id, const juce::String& text)
    {
        button.setButtonText (text);
        parent.addAndMakeVisible (button);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id, button);
    }
};
