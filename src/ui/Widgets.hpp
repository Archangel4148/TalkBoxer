#pragma once

#include "Palette.hpp"

#include <functional>
#include <vector>

namespace talkbox::ui {

class MeterReadout : public juce::Component {
public:
    void setPalette(const Palette& palette);
    // `amount` is -1..1 when bipolar (pitch, center is 0) and 0..1 otherwise.
    void setReading(const juce::String& title,
                    const juce::String& subtitle,
                    const juce::String& value,
                    const juce::String& detail,
                    float amount,
                    bool bipolar,
                    bool active);

    void paint(juce::Graphics& g) override;

private:
    Palette palette_{};
    juce::String title_;
    juce::String subtitle_;
    juce::String value_;
    juce::String detail_;
    float amount_ = 0.0f;
    bool bipolar_ = true;
    bool active_ = false;
};

class SegmentedControl : public juce::Component {
public:
    void setPalette(const Palette& palette);
    void setItems(const std::vector<juce::String>& items);
    int selectedIndex() const { return selected_; }
    void setSelectedIndex(int index, juce::NotificationType notification);

    std::function<void(int)> onChange;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;

private:
    int indexAt(juce::Point<float> position) const;

    Palette palette_{};
    std::vector<juce::String> items_;
    int selected_ = 0;
    int hover_ = -1;
};

class ThemeCard : public juce::Button {
public:
    ThemeCard(const Palette& preview, const Palette& chrome);

    void setChrome(const Palette& chrome);
    void setChosen(bool chosen);
    const juce::String& paletteId() const { return id_; }

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override;

private:
    Palette preview_;
    Palette chrome_;
    juce::String id_;
    bool chosen_ = false;
};

class DeviceRow : public juce::Component {
public:
    explicit DeviceRow(const juce::String& title);

    void setPlaceholder(const juce::String& text);
    void setShowsCombo(bool shows);
    void setDetail(const juce::String& text, juce::Colour colour);
    void applyFonts(juce::Font titleFont, juce::Font detailFont, juce::Colour titleColour);

    void resized() override;

    juce::ComboBox combo;
    juce::TextButton action;

private:
    juce::Label title_;
    juce::Label detail_;
    bool showsCombo_ = true;
};

// Square header button. The word "Settings" stays as the accessible name.
class GearButton : public juce::Button {
public:
    GearButton();

    void setPalette(const Palette& palette);
    void setActive(bool active);

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override;

private:
    Palette palette_{};
    bool active_ = false;
};

// Minimize, maximize, and close, drawn in the window header. The native title
// bar stays off so a light system strip does not sit on the dark palette.
class CaptionButtons : public juce::Component {
public:
    void setPalette(const Palette& palette);
    void setMaximised(bool maximised);

    std::function<void()> onMinimise;
    std::function<void()> onMaximise;
    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;

private:
    int indexAt(juce::Point<float> position) const;

    Palette palette_{};
    bool maximised_ = false;
    int hover_ = -1;
};

// Plugin output level after the gain control. Clicking clears a held clip.
class OutputMeter : public juce::Component {
public:
    void setPalette(const Palette& palette);
    void setLevel(float level, bool clipped);
    std::function<void()> onClearClip;

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& event) override;

private:
    Palette palette_{};
    float level_ = 0.0f;
    bool clipped_ = false;
};

class HintLabel : public juce::Component {
public:
    void setText(const juce::String& text);
    void setAppearance(juce::Font font, juce::Colour colour);
    void paint(juce::Graphics& g) override;

private:
    juce::String text_;
    juce::Font font_{uiFont(12.5f, false)};
    juce::Colour colour_{juce::Colours::grey};
};

}  // namespace talkbox::ui
