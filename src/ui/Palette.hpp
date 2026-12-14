#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace talkbox::ui {

struct Palette {
    const char* id = "graphite";
    const char* name = "Graphite";
    juce::Colour background;
    juce::Colour surface;
    juce::Colour raised;
    juce::Colour stroke;
    juce::Colour text;
    juce::Colour muted;
    juce::Colour accent;
    juce::Colour accentText;
    juce::Colour ok;
    juce::Colour warn;
    juce::Colour danger;
    juce::Colour dangerText;
    juce::Colour meterTrack;
};

// Five palettes. Graphite is the default. Ids are what settings store.
const std::array<Palette, 5>& palettes();
const Palette& paletteById(const juce::String& id);

inline juce::Font uiFont(float size, bool bold) {
    juce::FontOptions options;
    options = options.withHeight(size);
    if (bold) {
        options = options.withStyle("Bold");
    }
    return juce::Font(options);
}

}  // namespace talkbox::ui
