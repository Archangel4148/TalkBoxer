#pragma once

#include "Palette.hpp"
#include "UserSettings.hpp"
#include "Widgets.hpp"

#include <functional>
#include <memory>
#include <vector>

namespace talkbox::ui {

// One shortcut row. The chip shows "No key" until a key is captured.
class ShortcutRow : public juce::Component {
public:
    ShortcutRow(juce::String actionId, juce::String name);

    const juce::String& actionId() const { return id_; }

    void setPalette(const Palette& palette);
    void setBinding(const juce::String& text, bool listening);

    std::function<void()> onClick;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;

private:
    juce::Rectangle<float> chip() const;

    juce::String id_;
    juce::String name_;
    juce::String binding_;
    bool listening_ = false;
    bool overChip_ = false;
    Palette palette_{};
};

// Gear page: theme, which tab opens next time, and saved shortcuts.
// Every shortcut starts as "No key".
class SettingsPage : public juce::Component {
public:
    explicit SettingsPage(UserSettings& settings);

    void setPalette(const Palette& palette);

    // Height of the full page, independent of the viewport.
    int preferredHeight();

    bool isListening() const { return listening_ >= 0; }
    void cancelListen();

    // While a row is listening, Escape cancels and Delete clears.
    // Returns true when the key was consumed for capture.
    bool takeCaptureKey(const juce::KeyPress& key);

    // Action id for this key, or empty when nothing is bound to it.
    juce::String commandFor(const juce::KeyPress& key) const;

    std::function<void(juce::String themeId)> onTheme;
    std::function<void()> onListen;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void refreshBindings();
    void listenTo(int index);
    void assign(const juce::String& description);
    int layoutContent(bool apply);

    UserSettings& settings_;
    Palette palette_{};
    int listening_ = -1;

    juce::Label title_;
    juce::Label intro_;
    juce::Label appearanceHeading_;
    juce::Label appearanceHint_;
    juce::Label windowHeading_;
    juce::Label openOnLabel_;
    juce::ComboBox openOn_;
    juce::Label windowHint_;
    juce::Label shortcutHeading_;
    juce::Label shortcutHint_;
    std::vector<std::unique_ptr<ThemeCard>> cards_;
    std::vector<std::unique_ptr<juce::Label>> headings_;
    std::vector<std::unique_ptr<ShortcutRow>> rows_;
};

}  // namespace talkbox::ui
