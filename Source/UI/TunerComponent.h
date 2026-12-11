#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <array>

class TunerOverlayComponent : public juce::Component,
                              private juce::Timer
{
public:
    TunerOverlayComponent(std::function<float()> getFreqFn,
                          std::function<float()> getLevelFn,
                          std::function<void()> onCloseFn)
        : fetchFrequency(std::move(getFreqFn)),
          fetchLevel(std::move(getLevelFn)),
          closeCallback(std::move(onCloseFn))
    {
        setWantsKeyboardFocus(true);

        closeBtn.setButtonText("CERRAR");
        closeBtn.onClick = [this] { if (closeCallback) closeCallback(); };
        addAndMakeVisible(closeBtn);

        calDownBtn.setButtonText("-");
        calDownBtn.onClick = [this]
        {
            a4RefHz = juce::jlimit(430.0f, 450.0f, a4RefHz - 0.5f);
            repaint();
        };
        addAndMakeVisible(calDownBtn);

        calUpBtn.setButtonText("+");
        calUpBtn.onClick = [this]
        {
            a4RefHz = juce::jlimit(430.0f, 450.0f, a4RefHz + 0.5f);
            repaint();
        };
        addAndMakeVisible(calUpBtn);

        calResetBtn.setButtonText("440");
        calResetBtn.onClick = [this]
        {
            a4RefHz = 440.0f;
            repaint();
        };
        addAndMakeVisible(calResetBtn);

        tuningCombo.addItemList({ "Standard (E A D G B E)", "Drop D (D A D G B E)", "Drop C (C G C F A D)", "Bass 4 (E A D G)" }, 1);
        tuningCombo.setSelectedId(1, juce::dontSendNotification);
        tuningCombo.onChange = [this] { repaint(); };
        addAndMakeVisible(tuningCombo);

        startTimerHz(30);
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            if (closeCallback)
                closeCallback();
            return true;
        }
        return false;
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!getCardRect().contains(e.position))
        {
            if (closeCallback)
                closeCallback();
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff06080f).withAlpha(0.86f));
        g.fillRect(b);

        auto card = getCardRect();

        juce::ColourGradient grad(juce::Colour(0xff161d2e), card.getX(), card.getY(),
                                  juce::Colour(0xff0c111c), card.getX(), card.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(card, 14.0f);
        g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.75f));
        g.drawRoundedRectangle(card, 14.0f, 1.6f);

        g.setColour(juce::Colour(0xff94a3b8));
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        g.drawText("AFINADOR CROMATICO  |  A4 = " + juce::String(a4RefHz, 1) + " Hz",
                   juce::Rectangle<float>(card.getX() + 18.0f, card.getY() + 12.0f, 220.0f, 24.0f).toNearestInt(),
                   juce::Justification::centredLeft);

        // Estado de senal (baja / ok / clip)
        juce::String sigStatus = "SIN SENAL";
        juce::Colour sigCol = juce::Colour(0xff64748b);
        if (currentLevel > 0.92f)
        {
            sigStatus = "CLIP";
            sigCol = juce::Colour(0xffef4444);
        }
        else if (currentLevel > 0.015f)
        {
            sigStatus = "SENAL OK";
            sigCol = juce::Colour(0xff22c55e);
        }
        else if (currentLevel > 0.002f)
        {
            sigStatus = "BAJA";
            sigCol = juce::Colour(0xfff59e0b);
        }

        auto sigBadge = juce::Rectangle<float>(card.getX() + 18.0f, card.getY() + 42.0f, 92.0f, 22.0f);
        g.setColour(sigCol.withAlpha(0.18f));
        g.fillRoundedRectangle(sigBadge, 5.0f);
        g.setColour(sigCol);
        g.drawRoundedRectangle(sigBadge, 5.0f, 1.0f);
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(sigStatus, sigBadge.toNearestInt(), juce::Justification::centred);

        const bool hasSignal = currentLevel > 0.0025f && currentFreq > 32.0f && currentFreq < 1300.0f;

        juce::String noteText = "--";
        juce::String centsText = "Toca una cuerda...";
        float cents = 0.0f;
        bool inTune = false;
        int nearestMidi = -1;

        if (hasSignal)
        {
            const double midi = 69.0 + 12.0 * std::log2(currentFreq / (double)a4RefHz);
            nearestMidi = juce::roundToInt(midi);
            cents = juce::jlimit(-50.0f, 50.0f, (float)((midi - nearestMidi) * 100.0));

            static const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            int noteIdx = ((nearestMidi % 12) + 12) % 12;
            int octave = (nearestMidi / 12) - 1;
            noteText = juce::String(noteNames[noteIdx]) + juce::String(octave);

            inTune = std::abs(cents) <= 3.5f;
            centsText = (cents >= 0.0f ? "+" : "") + juce::String(cents, 1) + " cents  (" + juce::String(currentFreq, 1) + " Hz)";
        }

        auto noteArea = juce::Rectangle<float>(card.getX() + 20.0f, card.getY() + 66.0f, card.getWidth() - 40.0f, 68.0f);
        g.setColour(hasSignal ? (inTune ? juce::Colour(0xff22c55e) : juce::Colours::white) : juce::Colour(0xff94a3b8));
        g.setFont(juce::FontOptions(52.0f, juce::Font::bold));
        g.drawText(noteText, noteArea.toNearestInt(), juce::Justification::centred);

        // Barra medidora graduada (-50 .. 0 .. +50 cents)
        auto meter = juce::Rectangle<float>(card.getX() + 36.0f, card.getY() + 142.0f, card.getWidth() - 72.0f, 28.0f);
        g.setColour(juce::Colour(0xff080c14));
        g.fillRoundedRectangle(meter, 6.0f);
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawRoundedRectangle(meter, 6.0f, 1.0f);

        const float cx = meter.getCentreX();
        g.setColour(juce::Colour(0xff22c55e).withAlpha(0.28f));
        g.fillRect(cx - 12.0f, meter.getY() + 2.0f, 24.0f, meter.getHeight() - 4.0f);

        // Marcas intermedias (-25, 0, +25)
        for (int m : { -25, 0, 25 })
        {
            const float mx = cx + (m / 50.0f) * (meter.getWidth() * 0.46f);
            g.setColour(m == 0 ? juce::Colour(0xff22c55e) : juce::Colours::white.withAlpha(0.35f));
            g.drawVerticalLine((int)mx, meter.getY() + 2.0f, meter.getBottom() - 2.0f);
        }

        if (hasSignal)
        {
            const float norm = juce::jlimit(-1.0f, 1.0f, cents / 50.0f);
            const float px = cx + norm * (meter.getWidth() * 0.46f);
            g.setColour(inTune ? juce::Colour(0xff22c55e) : juce::Colour(0xfff59e0b));
            g.fillRoundedRectangle(px - 4.5f, meter.getY() + 2.0f, 9.0f, meter.getHeight() - 4.0f, 3.0f);
        }

        g.setColour(hasSignal ? (inTune ? juce::Colour(0xff86efac) : juce::Colour(0xffe2e8f0)) : juce::Colour(0xff94a3b8));
        g.setFont(juce::FontOptions(13.5f, juce::Font::bold));
        g.drawText(centsText,
                   juce::Rectangle<float>(card.getX() + 20.0f, card.getY() + 174.0f, card.getWidth() - 40.0f, 24.0f).toNearestInt(),
                   juce::Justification::centred);

        // Guia de cuerdas de la afinacion seleccionada
        drawStringGuide(g, card, nearestMidi, hasSignal);
    }

    void resized() override
    {
        auto card = getCardRect().toNearestInt();
        closeBtn.setBounds(card.getRight() - 88, card.getY() + 10, 76, 26);

        // Calibracion A4 a la derecha debajo de CERRAR
        calDownBtn.setBounds(card.getRight() - 168, card.getY() + 42, 24, 22);
        calResetBtn.setBounds(card.getRight() - 140, card.getY() + 42, 36, 22);
        calUpBtn.setBounds(card.getRight() - 100, card.getY() + 42, 24, 22);

        tuningCombo.setBounds(card.getX() + 120, card.getY() + 41, 186, 24);
    }

private:
    juce::Rectangle<float> getCardRect() const
    {
        auto b = getLocalBounds().toFloat();
        return b.withSizeKeepingCentre(juce::jmin(560.0f, b.getWidth() * 0.88f),
                                     juce::jmin(295.0f, b.getHeight() * 0.78f));
    }

    void drawStringGuide(juce::Graphics& g, juce::Rectangle<float> card, int detectedMidi, bool hasSignal) const
    {
        struct TuningPreset
        {
            const char* names[6];
            int midis[6];
            int count;
        };

        static const TuningPreset presets[4] = {
            { { "E2", "A2", "D3", "G3", "B3", "E4" }, { 40, 45, 50, 55, 59, 64 }, 6 },
            { { "D2", "A2", "D3", "G3", "B3", "E4" }, { 38, 45, 50, 55, 59, 64 }, 6 },
            { { "C2", "G2", "C3", "F3", "A3", "D4" }, { 36, 43, 48, 53, 57, 62 }, 6 },
            { { "E1", "A1", "D2", "G2", "",   ""   }, { 28, 33, 38, 43, 0,  0  }, 4 }
        };

        const int tIdx = juce::jlimit(0, 3, tuningCombo.getSelectedItemIndex());
        const auto& tp = presets[tIdx];

        auto strip = juce::Rectangle<float>(card.getX() + 28.0f, card.getBottom() - 44.0f, card.getWidth() - 56.0f, 28.0f);
        const float pillW = (strip.getWidth() - (tp.count - 1) * 8.0f) / (float)tp.count;

        for (int i = 0; i < tp.count; ++i)
        {
            auto pill = juce::Rectangle<float>(strip.getX() + i * (pillW + 8.0f), strip.getY(), pillW, strip.getHeight());
            const bool isClosest = hasSignal && (std::abs(detectedMidi - tp.midis[i]) <= 1);

            g.setColour(isClosest ? juce::Colour(0xff0284c7).withAlpha(0.35f) : juce::Colour(0xff0d1320));
            g.fillRoundedRectangle(pill, 6.0f);
            g.setColour(isClosest ? juce::Colour(0xff38bdf8) : juce::Colours::white.withAlpha(0.16f));
            g.drawRoundedRectangle(pill, 6.0f, isClosest ? 1.4f : 1.0f);

            g.setColour(isClosest ? juce::Colours::white : juce::Colour(0xffcbd5e1));
            g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
            g.drawText(tp.names[i], pill.toNearestInt(), juce::Justification::centred);
        }
    }

    void timerCallback() override
    {
        if (!isVisible())
            return;
        if (fetchFrequency) currentFreq = fetchFrequency();
        if (fetchLevel) currentLevel = fetchLevel();
        repaint();
    }

    std::function<float()> fetchFrequency;
    std::function<float()> fetchLevel;
    std::function<void()> closeCallback;

    juce::TextButton closeBtn;
    juce::TextButton calDownBtn, calUpBtn, calResetBtn;
    juce::ComboBox tuningCombo;

    float a4RefHz = 440.0f;
    float currentFreq = 0.0f;
    float currentLevel = 0.0f;
};
