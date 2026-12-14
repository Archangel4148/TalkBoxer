#include "UserSettings.hpp"

namespace talkbox::ui {

UserSettings::UserSettings() {
    juce::PropertiesFile::Options options;
    options.applicationName = "Talkbox";
    options.filenameSuffix = ".xml";
    options.folderName = "Talkbox";
    options.osxLibrarySubFolder = "Application Support";
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    const juce::File file = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                .getChildFile("Talkbox")
                                .getChildFile("settings.xml");
    file_ = std::make_unique<juce::PropertiesFile>(file, options);
}

void UserSettings::write(const juce::String& key, const juce::var& value) {
    file_->setValue(key, value);
    file_->saveIfNeeded();
}

int UserSettings::clampChannel(int channel) const {
    if (channel < 0 || channel > 16) {
        return 0;
    }
    return channel;
}

juce::String UserSettings::themeId() const { return file_->getValue("theme", "graphite"); }

void UserSettings::setThemeId(const juce::String& id) { write("theme", id); }

juce::String UserSettings::serial() const { return file_->getValue("serial"); }

void UserSettings::setSerial(const juce::String& name) { write("serial", name); }

juce::String UserSettings::keyboard() const { return file_->getValue("keyboard"); }

void UserSettings::setKeyboard(const juce::String& name) { write("keyboard", name); }

juce::String UserSettings::output() const { return file_->getValue("output"); }

void UserSettings::setOutput(const juce::String& name) { write("output", name); }

juce::String UserSettings::forward() const { return file_->getValue("forward", "merged"); }

void UserSettings::setForward(const juce::String& port) { write("forward", port); }

int UserSettings::talkboxChannel() const { return clampChannel(file_->getIntValue("talkboxChannel", 0)); }

void UserSettings::setTalkboxChannel(int channel) { write("talkboxChannel", clampChannel(channel)); }

int UserSettings::keyboardChannel() const { return clampChannel(file_->getIntValue("keyboardChannel", 0)); }

void UserSettings::setKeyboardChannel(int channel) { write("keyboardChannel", clampChannel(channel)); }

bool UserSettings::publishTalkbox() const { return file_->getBoolValue("publishTalkbox", true); }

void UserSettings::setPublishTalkbox(bool enabled) { write("publishTalkbox", enabled); }

bool UserSettings::publishKeyboard() const { return file_->getBoolValue("publishKeyboard", true); }

void UserSettings::setPublishKeyboard(bool enabled) { write("publishKeyboard", enabled); }

bool UserSettings::publishMerged() const { return file_->getBoolValue("publishMerged", true); }

void UserSettings::setPublishMerged(bool enabled) { write("publishMerged", enabled); }

}  // namespace talkbox::ui
