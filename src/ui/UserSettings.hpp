#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace talkbox::ui {

// Remembers the palette and the last device and routing choices. It does not
// reopen devices on launch; asserting DTR or grabbing a keyboard should be a
// click, not a side effect of starting the window.
class UserSettings {
public:
    UserSettings();

    juce::String themeId() const;
    void setThemeId(const juce::String& id);

    juce::String serial() const;
    void setSerial(const juce::String& name);
    juce::String keyboard() const;
    void setKeyboard(const juce::String& name);
    juce::String output() const;
    void setOutput(const juce::String& name);

    juce::String forward() const;
    void setForward(const juce::String& port);

    int talkboxChannel() const;
    void setTalkboxChannel(int channel);
    int keyboardChannel() const;
    void setKeyboardChannel(int channel);

    bool publishTalkbox() const;
    void setPublishTalkbox(bool enabled);
    bool publishKeyboard() const;
    void setPublishKeyboard(bool enabled);
    bool publishMerged() const;
    void setPublishMerged(bool enabled);

private:
    void write(const juce::String& key, const juce::var& value);
    int clampChannel(int channel) const;

    std::unique_ptr<juce::PropertiesFile> file_;
};

}  // namespace talkbox::ui
