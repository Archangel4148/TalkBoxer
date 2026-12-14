#pragma once

#include "Palette.hpp"

namespace talkbox::ui {

// Draws the window controls against the active palette. Widgets that paint
// themselves (meters, theme cards) read the palette directly.
class TalkboxLookAndFeel : public juce::LookAndFeel_V4 {
public:
    void setPalette(const Palette& palette);

    juce::Font font(float size, bool bold) const { return uiFont(size, bold); }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool highlighted,
                              bool down) override;
    void drawButtonText(juce::Graphics& g,
                        juce::TextButton& button,
                        bool highlighted,
                        bool down) override;
    void drawComboBox(juce::Graphics& g,
                      int width,
                      int height,
                      bool isButtonDown,
                      int buttonX,
                      int buttonY,
                      int buttonW,
                      int buttonH,
                      juce::ComboBox& box) override;
    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool highlighted,
                          bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;

private:
    Palette palette_{};
};

}  // namespace talkbox::ui
