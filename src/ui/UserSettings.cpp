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

juce::String UserSettings::pluginFile() const { return file_->getValue("pluginFile"); }

void UserSettings::setPluginFile(const juce::String& path) { write("pluginFile", path); }

juce::String UserSettings::pluginFolder() const { return file_->getValue("pluginFolder"); }

void UserSettings::setPluginFolder(const juce::String& path) { write("pluginFolder", path); }

juce::String UserSettings::pluginState() const { return file_->getValue("pluginState"); }

void UserSettings::setPluginState(const juce::String& encoded) { write("pluginState", encoded); }

juce::String UserSettings::audioDevice() const { return file_->getValue("audioDevice"); }

void UserSettings::setAudioDevice(const juce::String& name) { write("audioDevice", name); }

int UserSettings::audioRate() const {
    const int rate = file_->getIntValue("audioRate", 48000);
    return rate >= 8000 && rate <= 384000 ? rate : 48000;
}

void UserSettings::setAudioRate(int rate) { write("audioRate", rate > 0 ? rate : 48000); }

int UserSettings::audioBuffer() const {
    const int samples = file_->getIntValue("audioBuffer", 256);
    return samples >= 32 && samples <= 4096 ? samples : 256;
}

void UserSettings::setAudioBuffer(int samples) { write("audioBuffer", samples); }

int UserSettings::audioChannel() const {
    const int channel = file_->getIntValue("audioChannel", 0);
    return channel >= 0 && channel < 64 ? channel : 0;
}

void UserSettings::setAudioChannel(int firstChannel) { write("audioChannel", firstChannel < 0 ? 0 : firstChannel); }

double UserSettings::outputGain() const {
    const double gain = file_->getDoubleValue("outputGain", 1.0);
    return gain >= 0.0 && gain <= 1.0 ? gain : 1.0;
}

void UserSettings::setOutputGain(double gain) { write("outputGain", juce::jlimit(0.0, 1.0, gain)); }

int UserSettings::startupTab() const {
    const int tab = file_->getIntValue("startupTab", 0);
    return tab >= 0 && tab <= 4 ? tab : 0;
}

void UserSettings::setStartupTab(int tab) { write("startupTab", tab >= 0 && tab <= 4 ? tab : 0); }

int UserSettings::lastTab() const {
    const int tab = file_->getIntValue("lastTab", 0);
    return tab >= 0 && tab <= 3 ? tab : 0;
}

void UserSettings::setLastTab(int tab) { write("lastTab", tab >= 0 && tab <= 3 ? tab : 0); }

juce::String UserSettings::shortcut(const juce::String& action) const { return file_->getValue("bind." + action); }

void UserSettings::setShortcut(const juce::String& action, const juce::String& description) {
    write("bind." + action, description);
}

}  // namespace talkbox::ui
