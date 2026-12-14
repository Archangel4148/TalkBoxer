#include "AppIcon.hpp"

#include "BinaryData.h"

namespace talkbox::ui {

const juce::Image& appIcon() {
    static const juce::Image image = juce::ImageFileFormat::loadFrom(BinaryData::talkbox_png, BinaryData::talkbox_pngSize);
    return image;
}

void applyAppIcon(juce::Component& window) {
    if (!appIcon().isValid()) {
        return;
    }
    if (auto* peer = window.getPeer()) {
        peer->setIcon(appIcon());
    }
}

}  // namespace talkbox::ui
