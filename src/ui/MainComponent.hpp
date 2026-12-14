#pragma once

#include "BridgeController.hpp"
#include "InstrumentHost.hpp"
#include "SettingsPage.hpp"
#include "Tabs.hpp"
#include "TalkboxLookAndFeel.hpp"
#include "UserSettings.hpp"
#include "Widgets.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace talkbox::ui {

struct PoppedPanel;

// Window over the session. It calls the session for settings, panic, and a
// snapshot, and it hosts one VST3 on the merged stream. It does not parse.
class MainComponent : public juce::Component, private juce::Timer, private juce::KeyListener {
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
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
    void layoutInstrument(juce::Rectangle<int> area);
    void refillPlugins();
    void refillAudio(bool probe);
    void rememberPluginState();
    void togglePlugin();
    void toggleAudio();
    void chooseFolder();
    void scanPlugins();
    PluginChoice selectedPlugin() const;
    void popOut(int index);
    void dock(int index);
    void selectTab(int index, bool remember);
    void runCommand(const juce::String& action);
    bool handleShortcutKey(const juce::KeyPress& key);
    bool keyPressed(const juce::KeyPress& key, juce::Component* originating) override;
    bool popupOpen() const;
    void colourWindow();

    enum class Page { Main, Appearance };

    UserSettings settings_;
    Palette palette_;
    TalkboxLookAndFeel laf_;
    BridgeController controller_;
    InstrumentHost host_;

    juce::Label title_;
    juce::Label subtitle_;
    GearButton settingsButton_;
    CaptionButtons caption_;
    juce::Label liveTitle_;
    juce::Label devicesTitle_;
    juce::Label routingTitle_;
    juce::Label instrumentTitle_;
    juce::Label instrumentStatus_;
    juce::Label editorTitle_;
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
    juce::Label pluginLabel_;
    juce::Label audioLabel_;
    juce::Label levelLabel_;
    juce::Label latencyLabel_;
    juce::Slider gainSlider_;
    OutputMeter outputMeter_;
    juce::TextButton testButton_;
    juce::ComboBox pluginCombo_;
    juce::ComboBox audioDevice_;
    juce::ComboBox sampleRate_;
    juce::ComboBox bufferSize_;
    juce::ComboBox channelPair_;
    juce::TextButton folderButton_;
    juce::TextButton scanButton_;
    juce::TextButton pluginButton_;
    juce::TextButton editorButton_;
    juce::TextButton audioButton_;
    TabStrip tabs_;
    std::array<SectionPanel, 4> panels_;
    std::array<std::unique_ptr<PoppedPanel>, 4> popped_;
    SettingsPage settingsPage_;
    juce::Viewport settingsViewport_;

    Page page_ = Page::Main;
    int selectedTab_ = 0;
    juce::String bannerText_;
    int tick_ = 0;
    int outputChannels_ = 2;
    float outputMeterLevel_ = 0.0f;
    std::uint64_t lastTalkboxMessages_ = 0;
    juce::uint32 lastTalkboxMessageMs_ = 0;
    std::unique_ptr<juce::FileChooser> folderChooser_;
    juce::Rectangle<int> headerMark_;
    juce::Rectangle<int> bannerBounds_;
    juce::Rectangle<int> placeholderBounds_;
};

}  // namespace talkbox::ui
