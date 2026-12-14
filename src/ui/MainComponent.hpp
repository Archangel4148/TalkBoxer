#pragma once

#include "BridgeController.hpp"
#include "TalkboxLookAndFeel.hpp"
#include "UserSettings.hpp"
#include "Widgets.hpp"

#include <vector>

namespace talkbox::ui {

// Mode 1 window. It calls the session for settings, panic, and a snapshot.
// It does not parse serial bytes or talk to a plugin.
class MainComponent : public juce::Component, private juce::Timer {
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    void parentHierarchyChanged() override;

    // True when a click here should drag or double-click-maximize the window.
    // Settings and the caption buttons stay ordinary clicks.
    bool wantsWindowDrag(juce::Point<float> positionInContent) const;

private:
    void timerCallback() override;

    void applyPage();
    void applyFonts();
    void selectTheme(const Palette& palette);
    void pushRouting();
    void refreshDevices();
    void sync();
    void setBanner(const std::string& error);
    void clearBanner();
    void toggleSerial();
    void toggleKeyboard();
    void toggleOutput();
    void layoutLive(juce::Rectangle<int> area);
    void layoutDevices(juce::Rectangle<int> area);
    void layoutRouting(juce::Rectangle<int> area);
    bool popupOpen() const;
    void paintCard(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void colourWindow();

    UserSettings settings_;
    Palette palette_;
    TalkboxLookAndFeel laf_;
    BridgeController controller_;

    juce::Label title_;
    juce::Label subtitle_;
    GearButton settingsButton_;
    CaptionButtons caption_;
    juce::Label liveTitle_;
    juce::Label devicesTitle_;
    juce::Label routingTitle_;
    juce::Label appearanceTitle_;
    MeterReadout pitch_;
    MeterReadout wheel_;
    juce::Label talkboxStatus_;
    juce::Label keyboardStatus_;
    juce::Label parserLabel_;
    HintLabel liveHint_;
    juce::TextButton refreshButton_;
    DeviceRow serialRow_;
    DeviceRow keyboardRow_;
    DeviceRow outputRow_;
    juce::Label cableLabel_;
    SegmentedControl cable_;
    HintLabel deviceHint_;
    juce::Label talkboxChannelLabel_;
    juce::Label keyboardChannelLabel_;
    juce::ComboBox talkboxChannel_;
    juce::ComboBox keyboardChannel_;
    juce::ToggleButton publishTalkbox_;
    juce::ToggleButton publishKeyboard_;
    juce::ToggleButton publishMerged_;
    HintLabel routingHint_;
    juce::TextButton panicTalkbox_;
    juce::TextButton panicKeyboard_;
    juce::TextButton panicAll_;
    HintLabel appearanceHint_;
    std::vector<std::unique_ptr<ThemeCard>> themeCards_;

    bool settingsOpen_ = false;
    juce::String bannerText_;
    int tick_ = 0;
    juce::Rectangle<int> headerMark_;
    juce::Rectangle<int> bannerBounds_;
    juce::Rectangle<int> liveBounds_;
    juce::Rectangle<int> devicesBounds_;
    juce::Rectangle<int> routingBounds_;
};

}  // namespace talkbox::ui
