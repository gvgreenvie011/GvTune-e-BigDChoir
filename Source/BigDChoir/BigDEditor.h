#pragma once
#include "BigDProcessor.h"
#include "../Shared/Theme.h"

class BigDEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BigDEditor (BigDProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p), lnf (accent), logo (theme::getLogo())
    {
        setLookAndFeel (&lnf);

        keyBox.init (*this, p.apvts, "key", "Tonalidade");
        scaleBox.init (*this, p.apvts, "scale", "Escala");
        roleBox.init (*this, p.apvts, "role", "Sua voz e");
        richBox.init (*this, p.apvts, "rich", "Acordes");
        choirBox.init (*this, p.apvts, "choir", "Coro");

        for (int i = 0; i < 4; ++i)
        {
            const juce::String id = "p" + juce::String (i + 1) + "_";
            partOn[i].init (*this, p.apvts, id + "on", "Ativo");
            partLevel[i].init (*this, p.apvts, id + "level", "Volume");
            partPan[i].init (*this, p.apvts, id + "pan", "Pan");
        }

        dry.init (*this, p.apvts, "dry", "Voz original");
        wet.init (*this, p.apvts, "wet", "Coral");
        hum.init (*this, p.apvts, "humanize", "Humanizacao");
        wid.init (*this, p.apvts, "width", "Abertura");
        breath.init (*this, p.apvts, "breath", "Consoantes");
        dbl.init (*this, p.apvts, "double", "Dobrar minha voz");

        roomBox.init (*this, p.apvts, "room", "Ambiente");
        amount.init (*this, p.apvts, "amount", "Quantidade");
        rsize.init (*this, p.apvts, "rsize", "Tamanho");
        bright.init (*this, p.apvts, "bright", "Brilho");
        send.init (*this, p.apvts, "send", "Na sua voz");

        setSize (800, 782);
        startTimerHz (15);
        timerCallback();
    }

    ~BigDEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        theme::paintBackground (g, getLocalBounds(), 84, "BigD Choir", "Coro inteligente em 4 vozes  -  soprano, contralto, tenor e baixo", accent, logo);

        theme::paintPanel (g, statusRect, "Leitura");
        theme::paintPanel (g, settingsRect, "Harmonia");
        for (int i = 0; i < 4; ++i)
            theme::paintPanel (g, partRect[i]);
        theme::paintPanel (g, masterRect, "Mistura");
        theme::paintPanel (g, roomRect, "Ambiente  -  escolha Seco para o som sem reverb");

        // ---- painel de leitura ----
        auto r = statusRect.reduced (16, 0);
        r.removeFromTop (22);
        auto left = r.removeFromLeft (230);
        g.setColour (theme::dim);
        g.setFont (theme::font (12.0f));
        g.drawText ("ACORDE", left.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (hasSignal ? accent : theme::dim);
        g.setFont (theme::titleFont (30.0f));
        g.drawText (chordText, left.removeFromTop (44), juce::Justification::centredLeft);

        auto mid = r.removeFromLeft (190);
        g.setColour (theme::dim);
        g.setFont (theme::font (12.0f));
        g.drawText ("SUA VOZ", mid.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (theme::text);
        g.setFont (theme::font (20.0f, true));
        g.drawText (voiceText, mid.removeFromTop (28), juce::Justification::centredLeft);
        g.setColour (theme::dim);
        g.setFont (theme::font (12.0f));
        g.drawText (levelText, mid.removeFromTop (16), juce::Justification::centredLeft);

        const int cellW = r.getWidth() / 4;
        const char* names[4] = { "S", "A", "T", "B" };
        for (int i = 0; i < 4; ++i)
        {
            auto c = juce::Rectangle<int> (r.getX() + i * cellW, r.getY() + 2, cellW - 8, 54);
            const bool isLead = i == leadRole;
            g.setColour (isLead ? accent.withAlpha (0.18f) : juce::Colours::white.withAlpha (0.07f));
            g.fillRoundedRectangle (c.toFloat(), 8.0f);
            if (isLead) { g.setColour (accent); g.drawRoundedRectangle (c.toFloat().reduced (0.5f), 8.0f, 1.2f); }
            g.setColour (theme::dim);
            g.setFont (theme::font (11.5f, true));
            g.drawText (names[i], c.removeFromTop (18).withTrimmedLeft (10), juce::Justification::centredLeft);
            g.setColour (theme::text);
            g.setFont (theme::font (19.0f, true));
            g.drawText (partNote[i], c, juce::Justification::centred);
        }

        // ---- titulos das partes ----
        const char* titles[4] = { "SOPRANO", "CONTRALTO", "TENOR", "BAIXO" };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (i == leadRole ? accent : theme::dim);
            g.setFont (theme::font (11.5f, true));
            g.drawText (juce::String (titles[i]) + (i == leadRole ? "  (sua voz)" : ""),
                        partRect[i].getX() + 14, partRect[i].getY() + 6, partRect[i].getWidth() - 28, 16,
                        juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (14, 0);
        area.removeFromTop (96);

        statusRect = area.removeFromTop (84);
        area.removeFromTop (10);

        settingsRect = area.removeFromTop (92);
        {
            auto r = settingsRect.reduced (14, 0);
            r.removeFromTop (24);
            const int w = (r.getWidth() - 4 * 12) / 5;
            keyBox.setBounds (r.removeFromLeft (w));    r.removeFromLeft (12);
            scaleBox.setBounds (r.removeFromLeft (w));  r.removeFromLeft (12);
            roleBox.setBounds (r.removeFromLeft (w));   r.removeFromLeft (12);
            richBox.setBounds (r.removeFromLeft (w));   r.removeFromLeft (12);
            choirBox.setBounds (r.removeFromLeft (w));
        }
        area.removeFromTop (10);

        auto parts = area.removeFromTop (176);
        const int pw = (parts.getWidth() - 3 * 10) / 4;
        for (int i = 0; i < 4; ++i)
        {
            partRect[i] = parts.removeFromLeft (pw);
            parts.removeFromLeft (10);
            auto r = partRect[i].reduced (10, 0);
            r.removeFromTop (26);
            partOn[i].button.setBounds (r.removeFromTop (28));
            r.removeFromTop (2);
            auto k = r.removeFromTop (110);
            partLevel[i].setBounds (k.removeFromLeft (k.getWidth() / 2));
            partPan[i].setBounds (k);
        }
        area.removeFromTop (10);

        masterRect = area.removeFromTop (130);
        {
            auto r = masterRect.reduced (10, 0);
            r.removeFromTop (24);
            const int w = r.getWidth() / 6;
            dry.setBounds (r.removeFromLeft (w));
            wet.setBounds (r.removeFromLeft (w));
            hum.setBounds (r.removeFromLeft (w));
            wid.setBounds (r.removeFromLeft (w));
            breath.setBounds (r.removeFromLeft (w));
            dbl.button.setBounds (r.reduced (6, 34));
        }
        area.removeFromTop (10);

        roomRect = area.removeFromTop (130);
        {
            auto r = roomRect.reduced (14, 0);
            r.removeFromTop (28);
            const int w = r.getWidth() / 5;
            roomBox.setBounds (r.removeFromLeft (w).reduced (0, 6).withTrimmedRight (14));
            amount.setBounds (r.removeFromLeft (w));
            rsize.setBounds (r.removeFromLeft (w));
            bright.setBounds (r.removeFromLeft (w));
            send.setBounds (r.removeFromLeft (w));
        }
    }

private:
    void timerCallback() override
    {
        const float level = proc.dbgLevelDb.load();
        hasSignal = level > -70.0f && proc.dbgVoiced.load() != 0 && proc.dbgChordRoot.load() >= 0;
        leadRole = proc.dbgLeadRole.load();

        levelText = "Entrada: " + juce::String (level, 1) + " dB";

        if (level < -70.0f)
        {
            voiceText = "sem sinal";
            chordText = "-";
        }
        else if (proc.dbgVoiced.load() == 0)
        {
            voiceText = "sem nota clara";
            chordText = "-";
        }
        else
        {
            const int note = proc.dbgNote.load();
            voiceText = note >= 0 ? theme::noteName (note) + "   " + juce::String (proc.dbgFreq.load(), 0) + " Hz" : "...";
            const int root = proc.dbgChordRoot.load();
            if (root >= 0)
            {
                static const char* q[4] = { "", "m", "dim", "aug" };
                chordText = juce::String (harmony::noteNameOfPc (root)) + q[juce::jlimit (0, 3, proc.dbgChordQuality.load())];
            }
            else chordText = "-";
        }

        for (int i = 0; i < 4; ++i)
        {
            const int n = proc.dbgPitch[i].load();
            partNote[i] = n >= 0 ? theme::noteName (n) : juce::String ("-");
        }
        repaint (statusRect);
        for (int i = 0; i < 4; ++i)
            repaint (partRect[i].withHeight (24));
    }

    BigDProcessor& proc;
    const juce::Colour accent { 0xff3fe8b0 };
    ModernLNF lnf;
    juce::Image logo;

    juce::Rectangle<int> statusRect, settingsRect, masterRect, roomRect, partRect[4];
    juce::String chordText { "-" }, voiceText, levelText, partNote[4];
    bool hasSignal = false;
    int leadRole = 1;

    ChoiceBox keyBox, scaleBox, roleBox, richBox, choirBox;
    Switch partOn[4];
    Knob partLevel[4], partPan[4];
    Knob dry, wet, hum, wid, breath;
    Switch dbl;
    ChoiceBox roomBox;
    Knob amount, rsize, bright, send;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BigDEditor)
};
