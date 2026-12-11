#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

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
        closeBtn.setButtonText("CERRAR");
        closeBtn.onClick = [this] { if (closeCallback) closeCallback(); };
        addAndMakeVisible(closeBtn);
        startTimerHz(30);
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff06080f).withAlpha(0.84f));
        g.fillRect(b);

        auto card = b.withSizeKeepingCentre(juce::jmin(520.0f, b.getWidth() * 0.85f),
                                            juce::jmin(260.0f, b.getHeight() * 0.72f));

        juce::ColourGradient grad(juce::Colour(0xff161d2e), card.getX(), card.getY(),
                                  juce::Colour(0xff0d121d), card.getX(), card.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(card, 14.0f);
        g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.75f));
        g.drawRoundedRectangle(card, 14.0f, 1.6f);

        g.setColour(juce::Colour(0xff94a3b8));
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawText("AFINADOR CROMATICO  |  A4 = 440 Hz",
                   card.reduced(18.0f, 12.0f).removeFromTop(24.0f).toNearestInt(),
                   juce::Justification::centredLeft);

        const bool hasSignal = currentLevel > 0.002f && currentFreq > 35.0f && currentFreq < 1200.0f;

        juce::String noteText = "--";
        juce::String centsText = "Toca una cuerda...";
        float cents = 0.0f;
        bool inTune = false;

        if (hasSignal)
        {
            const double midi = 69.0 + 12.0 * std::log2(currentFreq / 440.0);
            const int nearestMidi = juce::roundToInt(midi);
            cents = (float)((midi - nearestMidi) * 100.0);

            static const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            int noteIdx = ((nearestMidi % 12) + 12) % 12;
            int octave = (nearestMidi / 12) - 1;
            noteText = juce::String(noteNames[noteIdx]) + juce::String(octave);

            inTune = std::abs(cents) <= 3.5f;
            centsText = (cents >= 0.0f ? "+" : "") + juce::String(cents, 1) + " cents  (" + juce::String(currentFreq, 1) + " Hz)";
        }

        auto noteArea = card.reduced(20.0f, 44.0f).removeFromTop(84.0f);
        g.setColour(inTune ? juce::Colour(0xff22c55e) : juce::Colours::white);
        g.setFont(juce::FontOptions(56.0f, juce::Font::bold));
        g.drawText(noteText, noteArea.toNearestInt(), juce::Justification::centred);

        // Barra medidora de afinacion (-50 a +50 cents)
        auto meter = card.reduced(36.0f, 10.0f).withTrimmedTop(134.0f).removeFromTop(26.0f);
        g.setColour(juce::Colour(0xff090d16));
        g.fillRoundedRectangle(meter, 6.0f);
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawRoundedRectangle(meter, 6.0f, 1.0f);

        const float cx = meter.getCentreX();
        g.setColour(juce::Colour(0xff22c55e).withAlpha(0.35f));
        g.fillRect(cx - 10.0f, meter.getY() + 2.0f, 20.0f, meter.getHeight() - 4.0f);
        g.setColour(juce::Colours::white.withAlpha(0.75f));
        g.drawVerticalLine((int)cx, meter.getY(), meter.getBottom());

        if (hasSignal)
        {
            const float norm = juce::jlimit(-1.0f, 1.0f, cents / 50.0f);
            const float px = cx + norm * (meter.getWidth() * 0.46f);
            g.setColour(inTune ? juce::Colour(0xff22c55e) : juce::Colour(0xfff59e0b));
            g.fillRoundedRectangle(px - 4.0f, meter.getY() + 2.0f, 8.0f, meter.getHeight() - 4.0f, 3.0f);
        }

        g.setColour(inTune ? juce::Colour(0xff86efac) : juce::Colour(0xffcbd5e1));
        g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        g.drawText(centsText,
                   card.reduced(20.0f, 16.0f).removeFromBottom(34.0f).toNearestInt(),
                   juce::Justification::centred);
    }

    void resized() override
    {
        auto b = getLocalBounds();
        auto card = b.withSizeKeepingCentre(juce::jmin(520, (int)(b.getWidth() * 0.85f)),
                                            juce::jmin(260, (int)(b.getHeight() * 0.72f)));
        closeBtn.setBounds(card.getRight() - 94, card.getY() + 10, 80, 26);
    }

private:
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
    float currentFreq = 0.0f;
    float currentLevel = 0.0f;
};
