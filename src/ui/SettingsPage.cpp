#include "SettingsPage.hpp"

namespace talkbox::ui {
namespace {

struct Command {
    const char* id;
    const char* group;
    const char* name;
};

const Command kCommands[] = {
    {"panicTalkbox", "Panic", "Panic talkbox"},
    {"panicKeyboard", "Panic", "Panic keyboard"},
    {"panicAll", "Panic", "Panic all"},
    {"toggleSerial", "Devices", "Talkbox"},
    {"toggleKeyboard", "Devices", "Keyboard"},
    {"toggleOutput", "Devices", "MIDI output"},
    {"refreshDevices", "Devices", "Refresh"},
    {"scanPlugins", "Instrument", "Scan plugins"},
    {"togglePlugin", "Instrument", "Plugin"},
    {"toggleAudio", "Instrument", "Audio"},
    {"showLive", "Window", "Show Live"},
    {"showDevices", "Window", "Show Devices"},
    {"showRouting", "Window", "Show Routing"},
    {"showInstrument", "Window", "Show Instrument"},
    {"togglePopout", "Window", "Pop out tab"},
    {"toggleSettings", "Window", "Settings"},
};

void prepare(juce::Label& label) {
    label.setBorderSize({});
    label.setJustificationType(juce::Justification::centredLeft);
    label.setInterceptsMouseClicks(false, false);
    label.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label.setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
}

juce::String bindingLabel(const juce::String& stored) {
    if (stored.isEmpty()) {
        return "No key";
    }
    const juce::KeyPress key = juce::KeyPress::createFromDescription(stored);
    if (!key.isValid()) {
        return "No key";
    }
    return key.getTextDescription();
}

}  // namespace

ShortcutRow::ShortcutRow(juce::String actionId, juce::String name)
    : id_(std::move(actionId)), name_(std::move(name)) {}

void ShortcutRow::setPalette(const Palette& palette) {
    palette_ = palette;
    repaint();
}

void ShortcutRow::setBinding(const juce::String& text, bool listening) {
    binding_ = text;
    listening_ = listening;
    repaint();
}

juce::Rectangle<float> ShortcutRow::chip() const {
    return juce::Rectangle<float>(static_cast<float>(getWidth() - 148),
                                  static_cast<float>(getHeight() - 28) * 0.5f,
                                  136.0f,
                                  28.0f);
}

void ShortcutRow::paint(juce::Graphics& g) {
    g.setColour(palette_.text);
    g.setFont(uiFont(13.5f, false));
    g.drawFittedText(name_, 2, 0, juce::jmax(0, getWidth() - 160), getHeight(), juce::Justification::centredLeft, 1);

    const auto box = chip();
    g.setColour(listening_ ? palette_.accent.withAlpha(0.16f) : palette_.raised);
    g.fillRoundedRectangle(box, 8.0f);
    g.setColour(listening_ || overChip_ ? palette_.accent : palette_.stroke);
    g.drawRoundedRectangle(box.reduced(0.5f), 8.0f, listening_ ? 1.5f : 1.0f);
    g.setColour(listening_ ? palette_.accent : (binding_ == "No key" ? palette_.muted : palette_.text));
    g.setFont(uiFont(13.0f, false));
    g.drawFittedText(listening_ ? "Press a key" : binding_, box.toNearestInt().reduced(8, 0), juce::Justification::centred, 1);
}

void ShortcutRow::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isLeftButtonDown() && onClick) {
        onClick();
    }
}

void ShortcutRow::mouseMove(const juce::MouseEvent& event) {
    const bool over = chip().contains(event.position);
    if (over != overChip_) {
        overChip_ = over;
        repaint();
    }
    setMouseCursor(over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void ShortcutRow::mouseExit(const juce::MouseEvent&) {
    overChip_ = false;
    setMouseCursor(juce::MouseCursor::NormalCursor);
    repaint();
}

SettingsPage::SettingsPage(UserSettings& settings) : settings_(settings) {
    for (juce::Label* label : {&title_, &intro_, &appearanceHeading_, &appearanceHint_, &windowHeading_, &openOnLabel_,
                               &windowHint_, &shortcutHeading_, &shortcutHint_}) {
        prepare(*label);
        addAndMakeVisible(label);
    }
    title_.setText("Settings", juce::dontSendNotification);
    appearanceHeading_.setText("Appearance", juce::dontSendNotification);
    windowHeading_.setText("Window", juce::dontSendNotification);
    openOnLabel_.setText("Open on", juce::dontSendNotification);
    shortcutHeading_.setText("Shortcuts", juce::dontSendNotification);
    for (juce::Label* hint : {&intro_, &appearanceHint_, &windowHint_, &shortcutHint_}) {
        hint->setVisible(false);
    }

    openOn_.addItem("Live", 1);
    openOn_.addItem("Devices", 2);
    openOn_.addItem("Routing", 3);
    openOn_.addItem("Instrument", 4);
    openOn_.addItem("Last used", 5);
    openOn_.setSelectedId(settings_.startupTab() + 1, juce::dontSendNotification);
    openOn_.onChange = [this] {
        settings_.setStartupTab(openOn_.getSelectedId() - 1);
    };
    addAndMakeVisible(openOn_);

    for (const Palette& preview : palettes()) {
        auto card = std::make_unique<ThemeCard>(preview, palette_);
        const juce::String id(preview.id);
        card->onClick = [this, id] {
            if (onTheme) {
                onTheme(id);
            }
        };
        addAndMakeVisible(*card);
        cards_.push_back(std::move(card));
    }

    juce::String group;
    for (const Command& command : kCommands) {
        if (group != command.group) {
            group = command.group;
            auto heading = std::make_unique<juce::Label>(juce::String(), command.group);
            prepare(*heading);
            addAndMakeVisible(*heading);
            headings_.push_back(std::move(heading));
        }
        auto row = std::make_unique<ShortcutRow>(command.id, command.name);
        const int index = static_cast<int>(rows_.size());
        row->onClick = [this, index] { listenTo(index); };
        addAndMakeVisible(*row);
        rows_.push_back(std::move(row));
    }
    refreshBindings();
}

void SettingsPage::setPalette(const Palette& palette) {
    palette_ = palette;
    title_.setFont(uiFont(20.0f, true));
    title_.setColour(juce::Label::textColourId, palette_.text);
    for (juce::Label* heading : {&appearanceHeading_, &windowHeading_, &shortcutHeading_}) {
        heading->setFont(uiFont(16.0f, true));
        heading->setColour(juce::Label::textColourId, palette_.text);
    }
    for (juce::Label* hint : {&intro_, &appearanceHint_, &windowHint_, &shortcutHint_}) {
        hint->setFont(uiFont(12.5f, false));
        hint->setColour(juce::Label::textColourId, palette_.muted);
    }
    openOnLabel_.setFont(uiFont(13.5f, false));
    openOnLabel_.setColour(juce::Label::textColourId, palette_.text);
    for (const auto& card : cards_) {
        card->setChrome(palette_);
        card->setChosen(card->paletteId() == palette_.id);
    }
    for (const auto& heading : headings_) {
        heading->setFont(uiFont(12.5f, true));
        heading->setColour(juce::Label::textColourId, palette_.muted);
    }
    for (const auto& row : rows_) {
        row->setPalette(palette_);
    }
    repaint();
}

int SettingsPage::preferredHeight() { return layoutContent(false); }

void SettingsPage::cancelListen() {
    if (listening_ < 0) {
        return;
    }
    listening_ = -1;
    refreshBindings();
}

bool SettingsPage::takeCaptureKey(const juce::KeyPress& key) {
    if (listening_ < 0) {
        return false;
    }
    if (key == juce::KeyPress::escapeKey) {
        cancelListen();
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        assign({});
        return true;
    }
    if (!key.isValid()) {
        return true;
    }
    assign(key.getTextDescription());
    return true;
}

juce::String SettingsPage::commandFor(const juce::KeyPress& key) const {
    if (listening_ >= 0 || !key.isValid()) {
        return {};
    }
    for (const auto& row : rows_) {
        const juce::String stored = settings_.shortcut(row->actionId());
        if (stored.isEmpty()) {
            continue;
        }
        const juce::KeyPress saved = juce::KeyPress::createFromDescription(stored);
        if (saved.isValid() && saved == key) {
            return row->actionId();
        }
    }
    return {};
}

void SettingsPage::paint(juce::Graphics& g) { g.fillAll(palette_.background); }

void SettingsPage::resized() { layoutContent(true); }

void SettingsPage::refreshBindings() {
    for (size_t i = 0; i < rows_.size(); ++i) {
        const bool listening = static_cast<int>(i) == listening_;
        rows_[i]->setBinding(bindingLabel(settings_.shortcut(rows_[i]->actionId())), listening);
    }
}

void SettingsPage::listenTo(int index) {
    if (index < 0 || index >= static_cast<int>(rows_.size())) {
        return;
    }
    listening_ = listening_ == index ? -1 : index;
    refreshBindings();
    if (listening_ >= 0 && onListen) {
        onListen();
    }
}

void SettingsPage::assign(const juce::String& description) {
    if (listening_ < 0 || listening_ >= static_cast<int>(rows_.size())) {
        return;
    }
    const juce::String id = rows_[static_cast<size_t>(listening_)]->actionId();
    if (description.isNotEmpty()) {
        for (const auto& row : rows_) {
            if (row->actionId() != id && settings_.shortcut(row->actionId()) == description) {
                settings_.setShortcut(row->actionId(), {});
            }
        }
    }
    settings_.setShortcut(id, description);
    listening_ = -1;
    refreshBindings();
}

int SettingsPage::layoutContent(bool apply) {
    const int width = juce::jmax(getWidth(), 320);
    int y = 0;
    auto place = [&](juce::Component& component, int height, int gapAfter) {
        if (apply) {
            component.setBounds(0, y, width, height);
        }
        y += height + gapAfter;
    };

    place(title_, 28, 16);
    place(appearanceHeading_, 24, 8);
    if (apply) {
        const int columns = static_cast<int>(cards_.size());
        const int gap = 12;
        const int cardW = columns > 0 ? (width - gap * (columns - 1)) / columns : 0;
        for (int i = 0; i < columns; ++i) {
            cards_[static_cast<size_t>(i)]->setBounds(i * (cardW + gap), y, cardW, 112);
        }
    }
    y += 112 + 20;
    place(windowHeading_, 24, 8);
    if (apply) {
        openOnLabel_.setBounds(0, y, 88, 32);
        openOn_.setBounds(96, y, 200, 32);
    }
    y += 32 + 16;
    place(shortcutHeading_, 24, 8);

    int heading = 0;
    juce::String group;
    for (size_t i = 0; i < rows_.size(); ++i) {
        if (group != kCommands[i].group) {
            group = kCommands[i].group;
            if (apply && heading < static_cast<int>(headings_.size())) {
                headings_[static_cast<size_t>(heading)]->setBounds(0, y, width, 22);
            }
            y += 22 + 2;
            ++heading;
        }
        if (apply) {
            rows_[i]->setBounds(0, y, width, 32);
        }
        y += 32 + 4;
    }
    return y + 8;
}

}  // namespace talkbox::ui
