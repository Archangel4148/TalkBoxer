#include "TalkboxLookAndFeel.hpp"

namespace talkbox::ui {
namespace {

juce::String roleOf(const juce::Button& button) { return button.getProperties()["role"].toString(); }

void fillRounded(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour fill, float radius) {
    g.setColour(fill);
    g.fillRoundedRectangle(bounds, radius);
}

}  // namespace

void TalkboxLookAndFeel::setPalette(const Palette& palette) {
    palette_ = palette;
    setColour(juce::Label::textColourId, palette.text);
    setColour(juce::ComboBox::backgroundColourId, palette.raised);
    setColour(juce::ComboBox::textColourId, palette.text);
    setColour(juce::ComboBox::outlineColourId, palette.stroke);
    setColour(juce::ComboBox::arrowColourId, palette.muted);
    setColour(juce::PopupMenu::backgroundColourId, palette.surface);
    setColour(juce::PopupMenu::textColourId, palette.text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, palette.accent);
    setColour(juce::PopupMenu::highlightedTextColourId, palette.accentText);
    setColour(juce::TextButton::buttonColourId, palette.raised);
    setColour(juce::TextButton::buttonOnColourId, palette.accent);
    setColour(juce::TextButton::textColourOffId, palette.text);
    setColour(juce::TextButton::textColourOnId, palette.accentText);
    setColour(juce::ScrollBar::thumbColourId, palette.stroke);
    setColour(juce::CaretComponent::caretColourId, palette.accent);
}

void TalkboxLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                             juce::Button& button,
                                             const juce::Colour&,
                                             bool highlighted,
                                             bool down) {
    const juce::String role = roleOf(button);
    const bool enabled = button.isEnabled();
    juce::Colour fill = palette_.raised;
    if (enabled && role == "primary") {
        fill = palette_.accent;
    } else if (enabled && role == "danger") {
        fill = palette_.danger;
    }
    if (!enabled) {
        fill = palette_.raised;
    } else if (down) {
        fill = fill.darker(0.12f);
    } else if (highlighted) {
        fill = fill.brighter(0.08f);
    }

    const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    fillRounded(g, bounds, fill, 8.0f);
    if (!enabled || (role != "primary" && role != "danger")) {
        g.setColour(palette_.stroke);
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);
    }
    if (button.hasKeyboardFocus(false)) {
        g.setColour(palette_.accent);
        g.drawRoundedRectangle(bounds.reduced(1.5f), 7.0f, 1.5f);
    }
}

void TalkboxLookAndFeel::drawButtonText(juce::Graphics& g,
                                       juce::TextButton& button,
                                       bool,
                                       bool) {
    const juce::String role = roleOf(button);
    juce::Colour colour = palette_.text;
    if (!button.isEnabled()) {
        colour = palette_.muted;
    } else if (role == "primary") {
        colour = palette_.accentText;
    } else if (role == "danger") {
        colour = palette_.dangerText;
    }
    g.setColour(colour);
    g.setFont(uiFont(14.0f, true));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(8, 2), juce::Justification::centred, 1);
}

void TalkboxLookAndFeel::drawComboBox(juce::Graphics& g,
                                     int width,
                                     int height,
                                     bool,
                                     int,
                                     int,
                                     int,
                                     int,
                                     juce::ComboBox& box) {
    auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
    const bool enabled = box.isEnabled();
    fillRounded(g, bounds, enabled ? palette_.raised : palette_.raised.withMultipliedAlpha(0.55f), 8.0f);
    g.setColour(box.hasKeyboardFocus(false) ? palette_.accent : palette_.stroke);
    g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

    juce::Path arrow;
    const float arrowX = static_cast<float>(width) - 16.0f;
    const float arrowY = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(arrowX - 4.0f, arrowY - 2.0f, arrowX + 4.0f, arrowY - 2.0f, arrowX, arrowY + 3.0f);
    g.setColour(enabled ? palette_.muted : palette_.muted.withMultipliedAlpha(0.5f));
    g.fillPath(arrow);
}

void TalkboxLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    g.fillAll(palette_.surface);
    g.setColour(palette_.stroke);
    g.drawRect(0, 0, width, height);
}

void TalkboxLookAndFeel::drawToggleButton(juce::Graphics& g,
                                         juce::ToggleButton& button,
                                         bool highlighted,
                                         bool) {
    auto area = button.getLocalBounds().toFloat();
    const float trackW = 36.0f;
    const float trackH = 20.0f;
    auto track = juce::Rectangle<float>(area.getX(), area.getCentreY() - trackH * 0.5f, trackW, trackH);
    const bool on = button.getToggleState();
    juce::Colour trackColour = on ? palette_.accent : palette_.raised;
    if (!button.isEnabled()) {
        trackColour = trackColour.withMultipliedAlpha(0.4f);
    } else if (highlighted) {
        trackColour = trackColour.brighter(0.06f);
    }
    fillRounded(g, track, trackColour, trackH * 0.5f);
    g.setColour(on ? juce::Colours::transparentBlack : palette_.stroke);
    if (!on) {
        g.drawRoundedRectangle(track, trackH * 0.5f, 1.0f);
    }

    const float knob = 16.0f;
    const float knobX = on ? track.getRight() - knob - 2.0f : track.getX() + 2.0f;
    g.setColour(on ? palette_.accentText : palette_.text);
    g.fillEllipse(knobX, track.getCentreY() - knob * 0.5f, knob, knob);

    g.setColour(button.isEnabled() ? palette_.text : palette_.muted);
    g.setFont(uiFont(13.5f, false));
    auto text = area.withTrimmedLeft(trackW + 10.0f);
    g.drawFittedText(button.getButtonText(), text.toNearestInt(), juce::Justification::centredLeft, 1);

    if (button.hasKeyboardFocus(false)) {
        g.setColour(palette_.accent);
        g.drawRoundedRectangle(area.reduced(1.0f), 6.0f, 1.5f);
    }
}

juce::Font TalkboxLookAndFeel::getTextButtonFont(juce::TextButton&, int) { return uiFont(14.0f, true); }

juce::Font TalkboxLookAndFeel::getComboBoxFont(juce::ComboBox&) { return uiFont(14.0f, false); }

juce::Font TalkboxLookAndFeel::getPopupMenuFont() { return uiFont(14.0f, false); }

}  // namespace talkbox::ui
