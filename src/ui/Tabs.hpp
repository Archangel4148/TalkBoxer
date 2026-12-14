#pragma once

#include "Palette.hpp"

#include <functional>
#include <vector>

namespace talkbox::ui {

// One card that can live in the main window or in a popped-out window.
// resized() asks the owner to lay its children out inside the card.
class SectionPanel : public juce::Component {
public:
    void setPalette(const Palette& palette);
    void setLayOut(std::function<void(juce::Rectangle<int>)> layOut);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    Palette palette_{};
    std::function<void(juce::Rectangle<int>)> layOut_;
};

// Tabs with a pop-out icon on the trailing edge of each one.
// Clicking the name selects the tab. Clicking the icon pops it out or docks it.
class TabStrip : public juce::Component {
public:
    void setPalette(const Palette& palette);
    void setTabs(const std::vector<juce::String>& names);
    void setSelected(int index);
    void setPopped(int index, bool popped);
    int selected() const { return selected_; }

    std::function<void(int)> onSelect;
    std::function<void(int)> onTogglePopout;

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;

private:
    struct Tab {
        juce::String name;
        bool popped = false;
        juce::Rectangle<float> bounds;
        juce::Rectangle<float> icon;
    };

    int tabAt(juce::Point<float> position) const;
    bool iconAt(juce::Point<float> position, int& tab) const;

    Palette palette_{};
    std::vector<Tab> tabs_;
    int selected_ = 0;
    int hoverTab_ = -1;
    int hoverIcon_ = -1;
};

}  // namespace talkbox::ui
