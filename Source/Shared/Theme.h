#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <BinaryData.h>

// Visual compartilhado pelos plugins da Green View Records
namespace theme
{
    inline const juce::Colour bg      { 0xff070a14 };
    inline const juce::Colour mint    { 0xff3fe8b0 };
    inline const juce::Colour sky     { 0xff4fa0ff };
    inline const juce::Colour violet  { 0xff8a5cff };
    inline const juce::Colour text    { 0xffeef4fb };
    inline const juce::Colour dim     { 0xff8d9bb3 };
    inline const juce::Colour panel   { 0xff10162a };     // usado como fundo de caixas
    inline const juce::Colour panelHi { 0xff1b2340 };

    inline juce::Image getLogo()
    {
        return juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    }

    inline juce::String noteName (int midi)
    {
        static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (n[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1);
    }

    // fontes embutidas no plugin (Sora e Syncopate, licenca OFL)
    enum class Face { body, bodyBold, title };

    inline juce::Typeface::Ptr typeface (Face f)
    {
        static juce::Typeface::Ptr body  = juce::Typeface::createSystemTypefaceFor (BinaryData::Sora_500Medium_ttf, (size_t) BinaryData::Sora_500Medium_ttfSize);
        static juce::Typeface::Ptr bold  = juce::Typeface::createSystemTypefaceFor (BinaryData::Sora_600SemiBold_ttf, (size_t) BinaryData::Sora_600SemiBold_ttfSize);
        static juce::Typeface::Ptr title = juce::Typeface::createSystemTypefaceFor (BinaryData::Syncopate_700Bold_ttf, (size_t) BinaryData::Syncopate_700Bold_ttfSize);
        return f == Face::body ? body : f == Face::bodyBold ? bold : title;
    }

    inline juce::Font font (float size, bool bold = false)
    {
        auto tf = typeface (bold ? Face::bodyBold : Face::body);
        if (tf != nullptr) return juce::Font (juce::FontOptions (tf).withHeight (size));
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    inline juce::Font titleFont (float size)
    {
        auto tf = typeface (Face::title);
        if (tf != nullptr) return juce::Font (juce::FontOptions (tf).withHeight (size).withKerningFactor (0.12f));
        return juce::Font (juce::FontOptions (size, juce::Font::bold));
    }

    inline juce::ColourGradient accentGradient (juce::Rectangle<float> r, bool vertical = false)
    {
        return vertical ? juce::ColourGradient (mint, r.getX(), r.getBottom(), sky, r.getX(), r.getY(), false)
                        : juce::ColourGradient (mint, r.getX(), r.getY(), sky, r.getRight(), r.getY(), false);
    }

    // fundo: azul-noite com "aurora" verde, azul e violeta + logo em marca d'agua + cabecalho
    inline void paintBackground (juce::Graphics& g, juce::Rectangle<int> full, int headerHeight,
                                 const juce::String& title, const juce::String& subtitle,
                                 juce::Colour /*accent*/, const juce::Image& logo)
    {
        const auto f = full.toFloat();
        g.fillAll (bg);
        g.setGradientFill (juce::ColourGradient (mint.withAlpha (0.20f), f.getX() + f.getWidth() * 0.05f, f.getY() + 20.0f,
                                                 juce::Colours::transparentBlack, f.getX() + f.getWidth() * 0.65f, f.getY() + f.getHeight() * 0.45f, true));
        g.fillRect (f);
        g.setGradientFill (juce::ColourGradient (sky.withAlpha (0.18f), f.getRight() - 40.0f, f.getY() + f.getHeight() * 0.25f,
                                                 juce::Colours::transparentBlack, f.getX() + f.getWidth() * 0.25f, f.getY() + f.getHeight() * 0.25f, true));
        g.fillRect (f);
        g.setGradientFill (juce::ColourGradient (violet.withAlpha (0.20f), f.getX() + f.getWidth() * 0.55f, f.getBottom() + 10.0f,
                                                 juce::Colours::transparentBlack, f.getX() + f.getWidth() * 0.1f, f.getBottom() - f.getHeight() * 0.35f, true));
        g.fillRect (f);

        if (logo.isValid())
        {
            g.setOpacity (0.035f);
            const int s = juce::jmin (full.getWidth(), full.getHeight()) * 8 / 10;
            g.drawImageWithin (logo, full.getCentreX() - s / 2, full.getCentreY() - s / 2 + headerHeight / 2,
                               s, s, juce::RectanglePlacement::centred);
        }

        auto header = full.removeFromTop (headerHeight);
        g.setColour (juce::Colours::white.withAlpha (0.045f));
        g.fillRect (header);
        g.setGradientFill (juce::ColourGradient (mint.withAlpha (0.0f), (float) header.getX(), (float) header.getBottom(),
                                                 mint.withAlpha (0.0f), (float) header.getRight(), (float) header.getBottom(), false));
        {
            juce::ColourGradient line (mint.withAlpha (0.0f), (float) header.getX(), 0.0f, mint.withAlpha (0.0f), (float) header.getRight(), 0.0f, false);
            line.addColour (0.25, mint.withAlpha (0.75f));
            line.addColour (0.75, sky.withAlpha (0.75f));
            g.setGradientFill (line);
            g.fillRect (header.getX(), header.getBottom() - 1, header.getWidth(), 1);
        }

        auto inner = header.reduced (18, 10);
        if (logo.isValid())
        {
            const int lh = inner.getHeight();
            const int lw = (int) ((float) lh * (float) logo.getWidth() / (float) logo.getHeight());
            // brilho verde atras da estrela
            const auto c = juce::Point<float> ((float) inner.getX() + (float) lw * 0.5f, (float) inner.getCentreY());
            g.setGradientFill (juce::ColourGradient (mint.withAlpha (0.38f), c.x, c.y, juce::Colours::transparentBlack, c.x + (float) lw * 0.95f, c.y, true));
            g.fillEllipse (c.x - (float) lw, c.y - (float) lw, (float) lw * 2.0f, (float) lw * 2.0f);
            g.setOpacity (1.0f);
            g.drawImageWithin (logo, inner.getX(), inner.getY(), lw, lh, juce::RectanglePlacement::centred);
            inner.removeFromLeft (lw + 18);
        }

        auto titleArea = inner.removeFromTop (inner.getHeight() * 6 / 10);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, (float) titleArea.getX(), 0.0f,
                                                 mint, (float) titleArea.getX() + 260.0f, 0.0f, false));
        g.setFont (titleFont (23.0f));
        g.drawText (title.toUpperCase(), titleArea, juce::Justification::bottomLeft);
        g.setColour (dim);
        g.setFont (font (12.0f));
        g.drawText (subtitle, inner.withTrimmedTop (3), juce::Justification::topLeft);

        g.setColour (dim.withAlpha (0.85f));
        g.setFont (font (11.0f, true));
        g.drawText ("GREEN VIEW RECORDS", header.reduced (18, 0), juce::Justification::centredRight);
    }

    // painel de vidro
    inline void paintPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title = {})
    {
        const auto rf = r.toFloat();
        juce::Path p;
        p.addRoundedRectangle (rf, 16.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.40f), 14, { 0, 6 }).drawForPath (g, p);

        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.085f), rf.getX(), rf.getY(),
                                                 juce::Colours::white.withAlpha (0.040f), rf.getX(), rf.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        g.setColour (juce::Colours::white.withAlpha (0.10f));          // reflexo na borda de cima
        g.fillRect (rf.getX() + 16.0f, rf.getY() + 1.0f, rf.getWidth() - 32.0f, 1.0f);

        if (title.isNotEmpty())
        {
            g.setColour (mint.withAlpha (0.95f));
            g.fillEllipse (rf.getX() + 16.0f, rf.getY() + 14.0f, 5.0f, 5.0f);
            g.setColour (dim);
            g.setFont (font (10.5f, true).withExtraKerningFactor (0.10f));
            g.drawText (title.toUpperCase(), r.getX() + 28, r.getY() + 8, r.getWidth() - 44, 17, juce::Justification::centredLeft);
        }
    }
}

class ModernLNF : public juce::LookAndFeel_V4
{
public:
    explicit ModernLNF (juce::Colour accentColour) : accent (accentColour)
    {
        if (auto tf = theme::typeface (theme::Face::body)) setDefaultSansSerifTypeface (tf);
        setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::textColourId, theme::text);
        setColour (juce::ComboBox::arrowColourId, theme::mint);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff131a30));
        setColour (juce::PopupMenu::textColourId, theme::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::mint.withAlpha (0.22f));
        setColour (juce::PopupMenu::highlightedTextColourId, theme::text);
        setColour (juce::Label::textColourId, theme::text);
        setColour (juce::Slider::textBoxTextColourId, theme::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const float arcR = radius - 3.0f;
        const float thick = 4.0f;

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
        const auto box = juce::Rectangle<float> (centre.x - arcR, centre.y - arcR, arcR * 2.0f, arcR * 2.0f);
        if (pos > 0.002f)
        {
            // brilho (duas passadas largas e fracas) + linha nitida em degrade
            g.setColour (theme::mint.withAlpha (0.10f));
            g.strokePath (value, juce::PathStrokeType (thick + 9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (theme::sky.withAlpha (0.14f));
            g.strokePath (value, juce::PathStrokeType (thick + 4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (theme::accentGradient (box));
            g.strokePath (value, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // corpo de vidro
        const float body = radius * 0.62f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.18f), centre.x, centre.y - body,
                                                 juce::Colours::white.withAlpha (0.04f), centre.x, centre.y + body, false));
        g.fillEllipse (centre.x - body, centre.y - body, body * 2.0f, body * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.drawEllipse (centre.x - body, centre.y - body, body * 2.0f, body * 2.0f, 1.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.8f, -body + 4.0f, 3.6f, body * 0.42f, 1.8f);
        g.setColour (theme::mint);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (2.0f);
        const float h = juce::jmin (r.getHeight(), 24.0f);
        auto pill = juce::Rectangle<float> (r.getX(), r.getCentreY() - h * 0.5f, h * 1.8f, h);
        const bool on = b.getToggleState();
        if (on)
        {
            g.setColour (theme::mint.withAlpha (0.18f));
            g.fillRoundedRectangle (pill.expanded (3.0f), (h + 6.0f) * 0.5f);
            g.setGradientFill (theme::accentGradient (pill));
        }
        else
            g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRoundedRectangle (pill, h * 0.5f);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.0f : 0.14f));
        g.drawRoundedRectangle (pill.reduced (0.5f), h * 0.5f, 1.0f);
        const float d = h - 6.0f;
        g.setColour (on ? juce::Colour (0xff06101c) : theme::dim);
        g.fillEllipse (on ? pill.getRight() - d - 3.0f : pill.getX() + 3.0f, pill.getY() + 3.0f, d, d);
        g.setColour (on ? theme::text : theme::dim);
        g.setFont (theme::font (12.5f));
        g.drawText (b.getButtonText(), (int) (pill.getRight() + 9.0f), b.getLocalBounds().getY(),
                    b.getWidth() - (int) (pill.getWidth() + 11.0f), b.getHeight(), juce::Justification::centredLeft);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.12f), 0.0f, 0.0f,
                                                 juce::Colours::white.withAlpha (0.05f), 0.0f, (float) height, false));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (box.isPopupActive() ? 0.35f : 0.16f));
        g.drawRoundedRectangle (r, 10.0f, 1.0f);
        juce::Path arrow;
        const float cx = (float) width - 16.0f, cy = (float) height * 0.5f;
        arrow.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.0f);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (12, 1, box.getWidth() - 36, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return theme::font (13.0f, true); }
    juce::Font getPopupMenuFont() override { return theme::font (13.0f); }
    juce::Font getLabelFont (juce::Label&) override { return theme::font (12.5f); }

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
        label.setFont (theme::font (11.5f));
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
        label.setFont (theme::font (11.5f));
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
