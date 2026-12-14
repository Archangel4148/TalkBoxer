#include "Palette.hpp"

#include <array>

namespace talkbox::ui {

const std::array<Palette, 5>& palettes() {
    static const std::array<Palette, 5> all{{
        {"graphite",
         "Graphite",
         juce::Colour(0xff101114),
         juce::Colour(0xff191c22),
         juce::Colour(0xff23272f),
         juce::Colour(0xff343842),
         juce::Colour(0xfff3f5f7),
         juce::Colour(0xff9aa1ac),
         juce::Colour(0xff8ea2ff),
         juce::Colour(0xff12141c),
         juce::Colour(0xff3dcb8e),
         juce::Colour(0xffe2b15c),
         juce::Colour(0xffc4453c),
         juce::Colour(0xffffffff),
         juce::Colour(0xff12141a)},
        {"amber",
         "Amber",
         juce::Colour(0xff14110e),
         juce::Colour(0xff1e1914),
         juce::Colour(0xff2a231c),
         juce::Colour(0xff3d342b),
         juce::Colour(0xfff6f1e8),
         juce::Colour(0xffb3a394),
         juce::Colour(0xffe2a45c),
         juce::Colour(0xff1c130c),
         juce::Colour(0xff7dcea0),
         juce::Colour(0xffe2a45c),
         juce::Colour(0xffc45448),
         juce::Colour(0xffffffff),
         juce::Colour(0xff16130f)},
        {"harbor",
         "Harbor",
         juce::Colour(0xff0e1417),
         juce::Colour(0xff162126),
         juce::Colour(0xff1d2c33),
         juce::Colour(0xff2e424b),
         juce::Colour(0xffe8f2f4),
         juce::Colour(0xff8eabb6),
         juce::Colour(0xff6ec8d4),
         juce::Colour(0xff062024),
         juce::Colour(0xff4ec99a),
         juce::Colour(0xffe2b15c),
         juce::Colour(0xffc4453c),
         juce::Colour(0xffffffff),
         juce::Colour(0xff0c1418)},
        {"daylight",
         "Daylight",
         juce::Colour(0xfff3f0ea),
         juce::Colour(0xfffffdf9),
         juce::Colour(0xffebe6dc),
         juce::Colour(0xffddd6c8),
         juce::Colour(0xff1c1915),
         juce::Colour(0xff6b645b),
         juce::Colour(0xff1f6b4d),
         juce::Colour(0xfff6f3ee),
         juce::Colour(0xff1b7a4a),
         juce::Colour(0xff9a5b12),
         juce::Colour(0xffa33a32),
         juce::Colour(0xffffffff),
         juce::Colour(0xffe4ddd0)},
        {"contrast",
         "Contrast",
         juce::Colour(0xff000000),
         juce::Colour(0xff0c0c0c),
         juce::Colour(0xff161616),
         juce::Colour(0xff3a3a3a),
         juce::Colour(0xffffffff),
         juce::Colour(0xffd0d0d0),
         juce::Colour(0xffffe14a),
         juce::Colour(0xff141400),
         juce::Colour(0xff5dff9d),
         juce::Colour(0xffffc14a),
         juce::Colour(0xffff4d4d),
         juce::Colour(0xff1a0000),
         juce::Colour(0xff101010)},
    }};
    return all;
}

const Palette& paletteById(const juce::String& id) {
    for (const Palette& palette : palettes()) {
        if (id == palette.id) {
            return palette;
        }
    }
    return palettes().front();
}

}  // namespace talkbox::ui
