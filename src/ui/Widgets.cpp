#include "Widgets.hpp"

#include <algorithm>
#include <cmath>

namespace talkbox::ui {

void MeterReadout::setPalette(const Palette& palette) {
    palette_ = palette;
    repaint();
}

void MeterReadout::setReading(const juce::String& title,
                              const juce::String& subtitle,
                              const juce::String& value,
                              const juce::String& detail,
                              float amount,
                              bool bipolar,
                              bool active) {
    title_ = title;
    subtitle_ = subtitle;
    value_ = value;
    detail_ = detail;
    amount_ = amount;
    bipolar_ = bipolar;
    active_ = active;
    repaint();
}

void MeterReadout::paint(juce::Graphics& g) {
    auto area = getLocalBounds().toFloat();
    g.setColour(palette_.text);
    g.setFont(uiFont(16.0f, true));
    g.drawFittedText(title_, area.removeFromTop(22.0f).toNearestInt(), juce::Justification::centredLeft, 1);

    g.setColour(palette_.muted);
    g.setFont(uiFont(12.5f, false));
    g.drawFittedText(subtitle_, area.removeFromTop(18.0f).toNearestInt(), juce::Justification::centredLeft, 1);
    area.removeFromTop(8.0f);

    g.setColour(active_ ? palette_.text : palette_.muted);
    g.setFont(uiFont(active_ ? 30.0f : 22.0f, true));
    g.drawFittedText(value_, area.removeFromTop(36.0f).toNearestInt(), juce::Justification::centredLeft, 1);

    g.setColour(palette_.muted);
    g.setFont(uiFont(12.5f, false));
    g.drawFittedText(detail_, area.removeFromTop(18.0f).toNearestInt(), juce::Justification::centredLeft, 1);

    auto track = area.removeFromBottom(10.0f).reduced(0.0f, 0.0f);
    if (track.getWidth() < 8.0f) {
        return;
    }
    g.setColour(palette_.meterTrack);
    g.fillRoundedRectangle(track, 5.0f);

    if (active_) {
        g.setColour(palette_.accent);
        if (bipolar_) {
            const float mid = track.getCentreX();
            const float half = track.getWidth() * 0.5f;
            const float end = mid + juce::jlimit(-1.0f, 1.0f, amount_) * half;
            const float left = std::min(mid, end);
            const float width = std::max(2.0f, std::abs(end - mid));
            g.fillRoundedRectangle(left, track.getY(), width, track.getHeight(), 5.0f);
            g.setColour(palette_.text.withAlpha(0.85f));
            g.fillRect(mid - 0.75f, track.getY() - 3.0f, 1.5f, track.getHeight() + 6.0f);
        } else {
            const float width = std::max(amount_ <= 0.0f ? 0.0f : 3.0f, juce::jlimit(0.0f, 1.0f, amount_) * track.getWidth());
            if (width > 0.0f) {
                g.fillRoundedRectangle(track.getX(), track.getY(), width, track.getHeight(), 5.0f);
            }
        }
    } else if (bipolar_) {
        g.setColour(palette_.muted.withAlpha(0.7f));
        const float mid = track.getCentreX();
        g.fillRect(mid - 0.75f, track.getY() - 3.0f, 1.5f, track.getHeight() + 6.0f);
    }
}

void SegmentedControl::setPalette(const Palette& palette) {
    palette_ = palette;
    repaint();
}

void SegmentedControl::setItems(const std::vector<juce::String>& items) {
    items_ = items;
    if (selected_ >= static_cast<int>(items_.size())) {
        selected_ = 0;
    }
    repaint();
}

void SegmentedControl::setSelectedIndex(int index, juce::NotificationType notification) {
    if (items_.empty()) {
        return;
    }
    selected_ = juce::jlimit(0, static_cast<int>(items_.size()) - 1, index);
    repaint();
    if (notification != juce::dontSendNotification && onChange) {
        onChange(selected_);
    }
}

int SegmentedControl::indexAt(juce::Point<float> position) const {
    if (items_.empty() || getWidth() <= 0) {
        return -1;
    }
    const float width = static_cast<float>(getWidth()) / static_cast<float>(items_.size());
    const int index = static_cast<int>(position.x / width);
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return -1;
    }
    return index;
}

void SegmentedControl::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(palette_.raised);
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(palette_.stroke);
    g.drawRoundedRectangle(bounds, 8.0f, 1.0f);
    if (items_.empty()) {
        return;
    }

    const float width = bounds.getWidth() / static_cast<float>(items_.size());
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        auto segment = bounds.withX(bounds.getX() + width * static_cast<float>(i)).withWidth(width).reduced(3.0f, 3.0f);
        const bool on = i == selected_;
        if (on) {
            g.setColour(palette_.accent);
            g.fillRoundedRectangle(segment, 6.0f);
        } else if (i == hover_) {
            g.setColour(palette_.text.withAlpha(0.06f));
            g.fillRoundedRectangle(segment, 6.0f);
        }
        g.setColour(on ? palette_.accentText : palette_.text);
        g.setFont(uiFont(13.0f, true));
        g.drawFittedText(items_[static_cast<std::size_t>(i)], segment.toNearestInt(), juce::Justification::centred, 1);
    }
}

void SegmentedControl::mouseDown(const juce::MouseEvent& event) {
    if (!event.mods.isLeftButtonDown()) {
        return;
    }
    const int index = indexAt(event.position);
    if (index < 0 || index == selected_) {
        return;
    }
    setSelectedIndex(index, juce::sendNotificationSync);
}

void SegmentedControl::mouseMove(const juce::MouseEvent& event) {
    const int next = indexAt(event.position);
    if (next != hover_) {
        hover_ = next;
        repaint();
    }
}

void SegmentedControl::mouseExit(const juce::MouseEvent&) {
    if (hover_ != -1) {
        hover_ = -1;
        repaint();
    }
}

ThemeCard::ThemeCard(const Palette& preview, const Palette& chrome)
    : juce::Button(preview.name), preview_(preview), chrome_(chrome), id_(preview.id) {
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void ThemeCard::setChrome(const Palette& chrome) {
    chrome_ = chrome;
    repaint();
}

void ThemeCard::setChosen(bool chosen) {
    chosen_ = chosen;
    repaint();
}

void ThemeCard::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    const auto full = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(down ? chrome_.raised : chrome_.surface);
    g.fillRoundedRectangle(full, 14.0f);

    auto preview = full.reduced(12.0f);
    auto nameArea = preview.removeFromBottom(28.0f);
    preview.removeFromBottom(8.0f);
    g.setColour(preview_.background);
    g.fillRoundedRectangle(preview, 10.0f);

    auto card = preview.reduced(10.0f);
    if (card.getHeight() > 28.0f) {
        card = card.withHeight(28.0f);
    }
    g.setColour(preview_.surface);
    g.fillRoundedRectangle(card, 6.0f);

    auto bar = juce::Rectangle<float>(card.getX() + 8.0f,
                                     card.getBottom() + 8.0f,
                                     std::min(40.0f, preview.getWidth() * 0.45f),
                                     6.0f);
    if (bar.getBottom() <= preview.getBottom() - 4.0f) {
        g.setColour(preview_.accent);
        g.fillRoundedRectangle(bar, 3.0f);
    }

    g.setColour(chosen_ || highlighted ? chrome_.text : chrome_.muted);
    g.setFont(uiFont(14.0f, true));
    g.drawFittedText(preview_.name, nameArea.toNearestInt(), juce::Justification::centredLeft, 1);

    g.setColour(chosen_ ? chrome_.accent : (highlighted ? chrome_.text.withAlpha(0.45f) : chrome_.stroke));
    g.drawRoundedRectangle(full, 14.0f, chosen_ ? 2.0f : 1.0f);
}

DeviceRow::DeviceRow(const juce::String& title) : title_({}, title), detail_({}, "Not connected") {
    addAndMakeVisible(title_);
    addAndMakeVisible(detail_);
    addAndMakeVisible(combo);
    addAndMakeVisible(action);
    title_.setBorderSize({});
    detail_.setBorderSize({});
    title_.setJustificationType(juce::Justification::centredLeft);
    detail_.setJustificationType(juce::Justification::centredRight);
    title_.setInterceptsMouseClicks(false, false);
    detail_.setInterceptsMouseClicks(false, false);
    detail_.setMinimumHorizontalScale(1.0f);
    combo.setTextWhenNothingSelected("Select a port");
    combo.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    action.setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void DeviceRow::setPlaceholder(const juce::String& text) { combo.setTextWhenNothingSelected(text); }

void DeviceRow::setShowsCombo(bool shows) {
    showsCombo_ = shows;
    combo.setVisible(shows);
    resized();
}

void DeviceRow::setDetail(const juce::String& text, juce::Colour colour) {
    detail_.setText(text, juce::dontSendNotification);
    detail_.setColour(juce::Label::textColourId, colour);
}

void DeviceRow::applyFonts(juce::Font titleFont, juce::Font detailFont, juce::Colour titleColour) {
    title_.setFont(titleFont);
    title_.setColour(juce::Label::textColourId, titleColour);
    title_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    detail_.setFont(detailFont);
    detail_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
}

void DeviceRow::resized() {
    auto area = getLocalBounds();
    auto header = area.removeFromTop(18);
    detail_.setBounds(header.removeFromRight(std::min(240, header.getWidth() / 2)));
    title_.setBounds(header);
    area.removeFromTop(6);
    auto controls = area.removeFromTop(36);
    action.setBounds(controls.removeFromRight(118));
    if (showsCombo_) {
        controls.removeFromRight(8);
        combo.setBounds(controls);
    }
}

GearButton::GearButton() : juce::Button("Settings") {
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void GearButton::setPalette(const Palette& palette) {
    palette_ = palette;
    repaint();
}

void GearButton::setActive(bool active) {
    if (active_ == active) {
        return;
    }
    active_ = active;
    repaint();
}

void GearButton::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    auto bounds = getLocalBounds().toFloat().reduced(2.0f);
    if (highlighted || down || active_) {
        g.setColour(active_ ? palette_.accent.withAlpha(0.22f) : palette_.text.withAlpha(0.08f));
        g.fillRoundedRectangle(bounds, 8.0f);
    }

    const auto centre = bounds.getCentre();
    const float body = 6.2f;
    const float hole = 2.5f;
    const float toothOuter = body + 2.5f;
    juce::Path gear;
    gear.addEllipse(centre.x - body, centre.y - body, body * 2.0f, body * 2.0f);
    for (int tooth = 0; tooth < 8; ++tooth) {
        juce::Path one;
        one.addRoundedRectangle(-1.35f, -toothOuter, 2.7f, toothOuter - body, 0.6f);
        one.applyTransform(juce::AffineTransform::rotation(tooth * juce::MathConstants<float>::twoPi / 8.0f)
                                .translated(centre.x, centre.y));
        gear.addPath(one);
    }
    gear.addEllipse(centre.x - hole, centre.y - hole, hole * 2.0f, hole * 2.0f);
    gear.setUsingNonZeroWinding(false);
    g.setColour(active_ ? palette_.accent : (highlighted || down ? palette_.text : palette_.muted));
    g.fillPath(gear);
}

void CaptionButtons::setPalette(const Palette& palette) {
    palette_ = palette;
    repaint();
}

void CaptionButtons::setMaximised(bool maximised) {
    if (maximised_ == maximised) {
        return;
    }
    maximised_ = maximised;
    repaint();
}

int CaptionButtons::indexAt(juce::Point<float> position) const {
    if (getWidth() <= 0 || !getLocalBounds().toFloat().contains(position)) {
        return -1;
    }
    const int index = static_cast<int>(position.x / (static_cast<float>(getWidth()) / 3.0f));
    return juce::jlimit(0, 2, index);
}

void CaptionButtons::paint(juce::Graphics& g) {
    const float width = static_cast<float>(getWidth()) / 3.0f;
    const float height = static_cast<float>(getHeight());
    for (int i = 0; i < 3; ++i) {
        auto cell = juce::Rectangle<float>(width * static_cast<float>(i), 0.0f, width, height).reduced(3.0f, 4.0f);
        const bool hot = i == hover_;
        if (hot) {
            g.setColour(i == 2 ? palette_.danger : palette_.text.withAlpha(0.08f));
            g.fillRoundedRectangle(cell, 7.0f);
        }
        g.setColour(hot && i == 2 ? palette_.dangerText : palette_.muted);
        if (hot && i != 2) {
            g.setColour(palette_.text);
        }
        const float cx = cell.getCentreX();
        const float cy = cell.getCentreY();
        if (i == 0) {
            g.drawLine(cx - 5.0f, cy, cx + 5.0f, cy, 1.4f);
        } else if (i == 1) {
            if (maximised_) {
                g.drawRect(cx - 2.0f, cy - 6.0f, 8.0f, 8.0f, 1.3f);
                g.setColour(palette_.background);
                g.fillRect(cx - 6.0f, cy - 2.0f, 8.0f, 8.0f);
                g.setColour(hot ? palette_.text : palette_.muted);
                g.drawRect(cx - 6.0f, cy - 2.0f, 8.0f, 8.0f, 1.3f);
            } else {
                g.drawRect(cx - 5.0f, cy - 5.0f, 10.0f, 10.0f, 1.3f);
            }
        } else {
            g.drawLine(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f, 1.4f);
            g.drawLine(cx - 4.5f, cy + 4.5f, cx + 4.5f, cy - 4.5f, 1.4f);
        }
    }
}

void CaptionButtons::mouseMove(const juce::MouseEvent& event) {
    const int next = indexAt(event.position);
    if (next != hover_) {
        hover_ = next;
        repaint();
    }
}

void CaptionButtons::mouseExit(const juce::MouseEvent&) {
    if (hover_ != -1) {
        hover_ = -1;
        repaint();
    }
}

void CaptionButtons::mouseDown(const juce::MouseEvent& event) {
    if (!event.mods.isLeftButtonDown()) {
        return;
    }
    const int index = indexAt(event.position);
    if (index == 0 && onMinimise) {
        onMinimise();
    } else if (index == 1 && onMaximise) {
        onMaximise();
    } else if (index == 2 && onClose) {
        onClose();
    }
}

void OutputMeter::setPalette(const Palette& palette) {
    palette_ = palette;
    repaint();
}

void OutputMeter::setLevel(float level, bool clipped) {
    level = juce::jlimit(0.0f, 1.0f, level);
    if (std::abs(level - level_) < 0.002f && clipped == clipped_) {
        return;
    }
    level_ = level;
    clipped_ = clipped;
    repaint();
}

void OutputMeter::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced(0.0f, 12.0f);
    auto mark = bounds.removeFromRight(14.0f);
    bounds.removeFromRight(8.0f);
    g.setColour(palette_.meterTrack);
    g.fillRoundedRectangle(bounds, 4.0f);
    const auto fill = bounds.withWidth(bounds.getWidth() * level_);
    g.setColour(clipped_ ? palette_.warn : palette_.accent);
    if (fill.getWidth() > 1.0f) {
        g.fillRoundedRectangle(fill, 4.0f);
    }
    g.setColour(clipped_ ? palette_.danger : palette_.stroke);
    g.fillEllipse(mark.withSizeKeepingCentre(10.0f, 10.0f));
}

void OutputMeter::mouseUp(const juce::MouseEvent&) {
    if (clipped_ && onClearClip) {
        onClearClip();
    }
}

void HintLabel::setText(const juce::String& text) {
    text_ = text;
    repaint();
}

void HintLabel::setAppearance(juce::Font font, juce::Colour colour) {
    font_ = font;
    colour_ = colour;
    repaint();
}

void HintLabel::paint(juce::Graphics& g) {
    g.setFont(font_);
    g.setColour(colour_);
    g.drawFittedText(text_, getLocalBounds(), juce::Justification::topLeft, 3);
}

}  // namespace talkbox::ui
