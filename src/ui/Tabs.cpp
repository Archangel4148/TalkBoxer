#include "Tabs.hpp"

namespace talkbox::ui {
namespace {

// Window with one corner left open, and an arrow through that corner.
// Popped points back into the window. Stroke matches the caption buttons.
void drawPopIcon(juce::Graphics& g, juce::Rectangle<float> box, bool popped) {
    const auto icon = box.withSizeKeepingCentre(13.0f, 13.0f);
    const float x = icon.getX();
    const float y = icon.getY();
    juce::Path path;
    if (popped) {
        path.startNewSubPath(x + 5.6f, y + 7.6f);
        path.lineTo(x + 9.6f, y + 7.6f);
        path.quadraticTo(x + 11.2f, y + 7.6f, x + 11.2f, y + 6.0f);
        path.lineTo(x + 11.2f, y + 3.2f);
        path.quadraticTo(x + 11.2f, y + 1.6f, x + 9.6f, y + 1.6f);
        path.lineTo(x + 5.2f, y + 1.6f);
        path.quadraticTo(x + 3.6f, y + 1.6f, x + 3.6f, y + 3.2f);
        path.lineTo(x + 3.6f, y + 5.4f);
        path.startNewSubPath(x + 5.2f, y + 6.6f);
        path.lineTo(x + 1.2f, y + 11.2f);
        path.startNewSubPath(x + 3.8f, y + 11.2f);
        path.lineTo(x + 1.2f, y + 11.2f);
        path.lineTo(x + 1.2f, y + 8.6f);
    } else {
        path.startNewSubPath(x + 7.4f, y + 5.4f);
        path.lineTo(x + 3.4f, y + 5.4f);
        path.quadraticTo(x + 1.8f, y + 5.4f, x + 1.8f, y + 7.0f);
        path.lineTo(x + 1.8f, y + 9.8f);
        path.quadraticTo(x + 1.8f, y + 11.4f, x + 3.4f, y + 11.4f);
        path.lineTo(x + 7.8f, y + 11.4f);
        path.quadraticTo(x + 9.4f, y + 11.4f, x + 9.4f, y + 9.8f);
        path.lineTo(x + 9.4f, y + 7.6f);
        path.startNewSubPath(x + 7.8f, y + 6.4f);
        path.lineTo(x + 11.8f, y + 1.8f);
        path.startNewSubPath(x + 9.2f, y + 1.8f);
        path.lineTo(x + 11.8f, y + 1.8f);
        path.lineTo(x + 11.8f, y + 4.4f);
    }
    g.strokePath(path, juce::PathStrokeType(1.25f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

}  // namespace

void SectionPanel::setPalette(const Palette& palette) {
    palette_ = palette;
    repaint();
}

void SectionPanel::setLayOut(std::function<void(juce::Rectangle<int>)> layOut) { layOut_ = std::move(layOut); }

void SectionPanel::paint(juce::Graphics& g) {
    const auto card = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(palette_.surface);
    g.fillRoundedRectangle(card, 16.0f);
    g.setColour(palette_.stroke);
    g.drawRoundedRectangle(card, 16.0f, 1.0f);
}

void SectionPanel::resized() {
    if (layOut_) {
        layOut_(getLocalBounds().reduced(20, 16));
    }
}

void TabStrip::setPalette(const Palette& palette) {
    palette_ = palette;
    repaint();
}

void TabStrip::setTabs(const std::vector<juce::String>& names) {
    tabs_.clear();
    tabs_.reserve(names.size());
    for (const auto& name : names) {
        Tab tab;
        tab.name = name;
        tabs_.push_back(tab);
    }
    if (selected_ >= static_cast<int>(tabs_.size())) {
        selected_ = 0;
    }
    repaint();
}

void TabStrip::setSelected(int index) {
    if (index < 0 || index >= static_cast<int>(tabs_.size()) || index == selected_) {
        return;
    }
    selected_ = index;
    repaint();
}

void TabStrip::setPopped(int index, bool popped) {
    if (index < 0 || index >= static_cast<int>(tabs_.size()) || tabs_[static_cast<std::size_t>(index)].popped == popped) {
        return;
    }
    tabs_[static_cast<std::size_t>(index)].popped = popped;
    repaint();
}

void TabStrip::paint(juce::Graphics& g) {
    float x = 0.0f;
    const float height = static_cast<float>(getHeight());
    g.setFont(uiFont(13.5f, true));
    for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
        auto& tab = tabs_[static_cast<std::size_t>(i)];
        const float textW = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), tab.name);
        const float width = textW + 36.0f;
        tab.bounds = {x, 2.0f, width, height - 4.0f};
        tab.icon = {tab.bounds.getRight() - 20.0f, tab.bounds.getCentreY() - 8.0f, 16.0f, 16.0f};
        const bool selected = i == selected_;
        const bool iconHot = i == hoverIcon_;
        if (selected) {
            g.setColour(palette_.raised);
            g.fillRoundedRectangle(tab.bounds, 10.0f);
            g.setColour(palette_.stroke);
            g.drawRoundedRectangle(tab.bounds.reduced(0.5f), 10.0f, 1.0f);
        } else if (i == hoverTab_) {
            g.setColour(palette_.text.withAlpha(0.06f));
            g.fillRoundedRectangle(tab.bounds, 10.0f);
        }
        g.setColour(selected && !tab.popped ? palette_.text : palette_.muted);
        g.drawText(tab.name, tab.bounds.withTrimmedRight(22.0f).withTrimmedLeft(12.0f), juce::Justification::centredLeft, false);
        g.setColour(iconHot || tab.popped ? palette_.accent : palette_.muted);
        if (iconHot) {
            g.setColour(palette_.text.withAlpha(0.08f));
            g.fillRoundedRectangle(tab.icon.reduced(1.0f), 5.0f);
            g.setColour(palette_.text);
        }
        drawPopIcon(g, tab.icon, tab.popped);
        x += width + 8.0f;
    }
}

void TabStrip::mouseMove(const juce::MouseEvent& event) {
    const auto position = event.position;
    int icon = -1;
    const bool overIcon = iconAt(position, icon);
    const int tab = tabAt(position);
    if (icon != hoverIcon_ || tab != hoverTab_) {
        hoverIcon_ = overIcon ? icon : -1;
        hoverTab_ = tab;
        repaint();
    }
    setMouseCursor(tab >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void TabStrip::mouseExit(const juce::MouseEvent&) {
    hoverIcon_ = -1;
    hoverTab_ = -1;
    setMouseCursor(juce::MouseCursor::NormalCursor);
    repaint();
}

void TabStrip::mouseDown(const juce::MouseEvent& event) {
    int icon = -1;
    if (iconAt(event.position, icon)) {
        if (onTogglePopout) {
            onTogglePopout(icon);
        }
        return;
    }
    const int tab = tabAt(event.position);
    if (tab < 0) {
        return;
    }
    setSelected(tab);
    if (onSelect) {
        onSelect(tab);
    }
}

int TabStrip::tabAt(juce::Point<float> position) const {
    for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
        if (tabs_[static_cast<std::size_t>(i)].bounds.contains(position)) {
            return i;
        }
    }
    return -1;
}

bool TabStrip::iconAt(juce::Point<float> position, int& tab) const {
    for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
        if (tabs_[static_cast<std::size_t>(i)].icon.contains(position)) {
            tab = i;
            return true;
        }
    }
    return false;
}

}  // namespace talkbox::ui
