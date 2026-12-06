#pragma once
#include "GvProcessor.h"
#include "../Shared/Theme.h"

class GvEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GvEditor (GvProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p), lnf (accent), logo (theme::getLogo())
    {
        setLookAndFeel (&lnf);

        keyBox.init (*this, p.apvts, "key", "Tonalidade");
        scaleBox.init (*this, p.apvts, "scale", "Escala");
        midiMode.init (*this, p.apvts, "midimode", "Afinar pelo MIDI");

        speed.init (*this, p.apvts, "speed", "Velocidade");
        mix.init (*this, p.apvts, "mix", "Mix");
        transpose.init (*this, p.apvts, "transpose", "Transpor");
        vibDepth.init (*this, p.apvts, "vibdepth", "Vibrato");
        vibRate.init (*this, p.apvts, "vibrate", "Taxa vibrato");
        out.init (*this, p.apvts, "out", "Saida");

        setSize (720, 548);
        startTimerHz (30);
        timerCallback();
    }

    ~GvEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        theme::paintBackground (g, getLocalBounds(), 84, "Gv Tune", "Afinacao de voz  -  do natural ao hard tune", accent, logo);
        theme::paintPanel (g, meterRect, "Afinacao");
        theme::paintPanel (g, settingsRect, "Escala");
        theme::paintPanel (g, knobsRect, "Efeito");

        // ---- nota grande ----
        auto r = meterRect.reduced (18, 0);
        r.removeFromTop (22);
        auto left = r.removeFromLeft (170);
        g.setColour (theme::dim);
        g.setFont (theme::font (12.0f));
        g.drawText ("NOTA ALVO", left.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (active ? accent : theme::dim);
        g.setFont (theme::titleFont (34.0f));
        g.drawText (targetText, left.removeFromTop (54), juce::Justification::centredLeft);
        g.setColour (theme::dim);
        g.setFont (theme::font (12.5f));
        g.drawText (detailText, left, juce::Justification::topLeft);

        // ---- medidor de cents ----
        auto m = r.reduced (10, 10);
        m.removeFromTop (6);
        const auto bar = m.removeFromTop (16).toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.fillRoundedRectangle (bar, 8.0f);

        const float cx = bar.getCentreX();
        const float half = bar.getWidth() * 0.5f - 8.0f;
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        for (int c = -100; c <= 100; c += 25)
            g.fillRect (cx + half * (float) c / 100.0f - 0.5f, bar.getY() + 3.0f, 1.0f, bar.getHeight() - 6.0f);
        g.setColour (accent.withAlpha (0.9f));
        g.fillRect (cx - 1.0f, bar.getY(), 2.0f, bar.getHeight());

        if (active)
        {
            const float dev = juce::jlimit (-100.0f, 100.0f, deviationCents);
            const float px = cx + half * dev / 100.0f;
            g.setColour (std::abs (dev) < 12.0f ? accent : juce::Colour (0xffffb74d));
            g.fillEllipse (px - 8.0f, bar.getCentreY() - 8.0f, 16.0f, 16.0f);
        }

        g.setColour (theme::dim);
        g.setFont (theme::font (11.5f));
        auto labels = m.removeFromTop (18);
        g.drawText ("bemol", labels.removeFromLeft (80), juce::Justification::centredLeft);
        g.drawText ("sustenido", labels.removeFromRight (80), juce::Justification::centredRight);
        g.drawText (active ? juce::String (deviationCents, 0) + " cents" : juce::String ("-"), labels, juce::Justification::centred);

        g.setColour (theme::dim);
        g.setFont (theme::font (12.0f));
        g.drawText (statusText, m.removeFromTop (22), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (14, 0);
        area.removeFromTop (96);

        meterRect = area.removeFromTop (130);
        area.removeFromTop (10);

        settingsRect = area.removeFromTop (92);
        {
            auto r = settingsRect.reduced (14, 0);
            r.removeFromTop (24);
            const int w = (r.getWidth() - 2 * 14) / 3;
            keyBox.setBounds (r.removeFromLeft (w));   r.removeFromLeft (14);
            scaleBox.setBounds (r.removeFromLeft (w)); r.removeFromLeft (14);
            midiMode.button.setBounds (r.reduced (0, 20).withTrimmedTop (6));
        }
        area.removeFromTop (10);

        knobsRect = area.removeFromTop (176);
        {
            auto r = knobsRect.reduced (10, 0);
            r.removeFromTop (28);
            const int w = r.getWidth() / 6;
            speed.setBounds (r.removeFromLeft (w));
            mix.setBounds (r.removeFromLeft (w));
            transpose.setBounds (r.removeFromLeft (w));
            vibDepth.setBounds (r.removeFromLeft (w));
            vibRate.setBounds (r.removeFromLeft (w));
            out.setBounds (r.removeFromLeft (w));
        }
    }

private:
    void timerCallback() override
    {
        const float level = proc.dbgLevelDb.load();
        const bool voiced = proc.dbgVoiced.load() != 0;
        const int target = proc.dbgTarget.load();
        active = level > -70.0f && voiced && target >= 0;

        if (level < -70.0f)
        {
            statusText = "Sem sinal: coloque o plugin no efeito da faixa de voz.";
            targetText = "-"; detailText = {};
        }
        else if (! voiced)
        {
            statusText = "Sinal chegando, mas sem nota clara (consoante, ruido ou voz baixa).";
            targetText = "-"; detailText = {};
        }
        else if (target < 0)
        {
            statusText = "Modo MIDI ligado: segure uma nota no teclado para escolher a afinacao.";
            targetText = "-"; detailText = "cantando " + theme::noteName ((int) std::lround (proc.dbgMidi.load()));
        }
        else
        {
            const float midi = proc.dbgMidi.load();
            deviationCents = (midi - (float) target) * 100.0f;
            targetText = theme::noteName (target);
            detailText = "cantando " + juce::String (midi, 2) + " (MIDI)";
            statusText = "Correcao aplicada: " + juce::String (proc.dbgCorrection.load(), 0) + " cents";
        }
        repaint (meterRect);
    }

    GvProcessor& proc;
    const juce::Colour accent { 0xff3fe8b0 };
    ModernLNF lnf;
    juce::Image logo;

    juce::Rectangle<int> meterRect, settingsRect, knobsRect;
    juce::String targetText { "-" }, detailText, statusText;
    bool active = false;
    float deviationCents = 0.0f;

    ChoiceBox keyBox, scaleBox;
    Switch midiMode;
    Knob speed, mix, transpose, vibDepth, vibRate, out;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GvEditor)
};
