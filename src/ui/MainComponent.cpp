#include "MainComponent.hpp"

namespace talkbox::ui {
namespace {

juce::String dot() { return juce::String::fromUTF8("  \xc2\xb7  "); }

void prepare(juce::Label& label) {
    label.setBorderSize({});
    label.setJustificationType(juce::Justification::centredLeft);
    label.setInterceptsMouseClicks(false, false);
    label.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label.setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
}

void setRole(juce::TextButton& button, const juce::String& text, const char* role) {
    if (button.getButtonText() != text) {
        button.setButtonText(text);
    }
    if (button.getProperties()["role"].toString() != role) {
        button.getProperties().set("role", role);
        button.repaint();
    }
}

void fillChannelCombo(juce::ComboBox& box, int channel) {
    box.clear(juce::dontSendNotification);
    box.addItem("As sent", 1);
    for (int number = 1; number <= 16; ++number) {
        box.addItem("Channel " + juce::String(number), number + 1);
    }
    const int id = channel <= 0 || channel > 16 ? 1 : channel + 1;
    box.setSelectedId(id, juce::dontSendNotification);
}

int channelFromCombo(const juce::ComboBox& box) {
    const int id = box.getSelectedId();
    if (id <= 1) {
        return 0;
    }
    return id - 1;
}

int forwardIndex(const juce::String& name) {
    if (name == "talkbox") {
        return 1;
    }
    if (name == "keyboard") {
        return 2;
    }
    return 0;
}

const char* forwardId(OutputPort port) {
    switch (port) {
    case OutputPort::Talkbox:
        return "talkbox";
    case OutputPort::Keyboard:
        return "keyboard";
    case OutputPort::Merged:
        return "merged";
    }
    return "merged";
}

juce::String sendingLabel(OutputPort port) {
    switch (port) {
    case OutputPort::Talkbox:
        return "Sending talkbox";
    case OutputPort::Keyboard:
        return "Sending keyboard";
    case OutputPort::Merged:
        return "Sending merged";
    }
    return "Sending merged";
}

OutputPort portFromIndex(int index) {
    if (index == 1) {
        return OutputPort::Talkbox;
    }
    if (index == 2) {
        return OutputPort::Keyboard;
    }
    return OutputPort::Merged;
}

void refill(juce::ComboBox& box, const std::vector<std::string>& names, const std::string& keep) {
    juce::StringArray next;
    for (const std::string& name : names) {
        if (!name.empty()) {
            next.addIfNotAlreadyThere(juce::String(name));
        }
    }
    if (!keep.empty()) {
        const juce::String extra(keep);
        if (!next.contains(extra)) {
            next.add(extra);
        }
    }
    const juce::String selected = box.getText();
    bool same = box.getNumItems() == next.size();
    for (int i = 0; same && i < next.size(); ++i) {
        same = box.getItemText(i) == next[i];
    }
    if (same) {
        return;
    }
    box.clear(juce::dontSendNotification);
    for (int i = 0; i < next.size(); ++i) {
        box.addItem(next[i], i + 1);
    }
    const int index = next.indexOf(selected);
    if (index >= 0) {
        box.setSelectedId(index + 1, juce::dontSendNotification);
    }
}

void selectNamed(juce::ComboBox& box, const juce::String& name) {
    if (name.isEmpty()) {
        return;
    }
    for (int i = 0; i < box.getNumItems(); ++i) {
        if (box.getItemText(i) == name) {
            box.setSelectedId(i + 1, juce::dontSendNotification);
            return;
        }
    }
}

juce::String signedOffset(int delta) {
    if (delta > 0) {
        return "+" + juce::String(delta);
    }
    return juce::String(delta);
}

}  // namespace

MainComponent::MainComponent()
    : palette_(paletteById(settings_.themeId())),
      serialRow_("Talkbox"),
      keyboardRow_("Keyboard"),
      outputRow_("MIDI output"),
      cableLabel_({}, "Cable carries"),
      talkboxChannelLabel_({}, "Talkbox channel"),
      keyboardChannelLabel_({}, "Keyboard channel"),
      publishTalkbox_("Publish talkbox"),
      publishKeyboard_("Publish keyboard"),
      publishMerged_("Publish merged") {
    laf_.setPalette(palette_);
    setLookAndFeel(&laf_);
    setOpaque(true);
    setWantsKeyboardFocus(true);

    title_.setText("TalkBoxer", juce::dontSendNotification);
    subtitle_.setText("MIDI controller", juce::dontSendNotification);
    liveTitle_.setText("Live", juce::dontSendNotification);
    devicesTitle_.setText("Devices", juce::dontSendNotification);
    routingTitle_.setText("Routing", juce::dontSendNotification);
    appearanceTitle_.setText("Appearance", juce::dontSendNotification);
    appearanceHint_.setText("Choose a palette. It is saved on this computer.");
#ifdef _WIN32
    deviceHint_.setText("The cable carries one stream. Merged is the stick, the wheel, and the keyboard together.");
    outputRow_.setPlaceholder("Select a cable");
    cable_.setItems({"Merged", "Talkbox", "Keyboard"});
#else
    deviceHint_.setText("Other programs connect to the ALSA ports Talkbox, Keyboard, and Merged.");
    outputRow_.setShowsCombo(false);
#endif
    routingHint_.setText(
        "New messages use these channels. Notes already held keep the channel they were sent on. "
        "Panic still goes out if a port is turned off.");
    serialRow_.setPlaceholder("Select a port");
    keyboardRow_.setPlaceholder("Select a keyboard");

    refreshButton_.setButtonText("Refresh");
    panicTalkbox_.setButtonText("Panic talkbox");
    panicKeyboard_.setButtonText("Panic keyboard");
    panicAll_.setButtonText("Panic all");
    settingsButton_.onClick = [this] {
        settingsOpen_ = !settingsOpen_;
        applyPage();
    };
    caption_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    caption_.onMinimise = [this] {
        if (auto* window = findParentComponentOfClass<juce::DocumentWindow>()) {
            window->setMinimised(true);
        }
    };
    caption_.onMaximise = [this] {
        if (auto* window = findParentComponentOfClass<juce::DocumentWindow>()) {
            window->setFullScreen(!window->isFullScreen());
            caption_.setMaximised(window->isFullScreen());
        }
    };
    caption_.onClose = [] {
        if (auto* app = juce::JUCEApplication::getInstance()) {
            app->systemRequestedQuit();
        }
    };
    setRole(refreshButton_, "Refresh", "quiet");
    setRole(panicTalkbox_, "Panic talkbox", "quiet");
    setRole(panicKeyboard_, "Panic keyboard", "quiet");
    setRole(panicAll_, "Panic all", "danger");
    for (juce::TextButton* button : {&refreshButton_, &panicTalkbox_, &panicKeyboard_, &panicAll_}) {
        button->setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    cable_.setMouseCursor(juce::MouseCursor::PointingHandCursor);

    for (juce::Label* label : {&title_, &subtitle_, &liveTitle_, &devicesTitle_, &routingTitle_, &appearanceTitle_,
                               &talkboxStatus_, &keyboardStatus_, &parserLabel_, &cableLabel_, &talkboxChannelLabel_,
                               &keyboardChannelLabel_}) {
        prepare(*label);
    }

    fillChannelCombo(talkboxChannel_, settings_.talkboxChannel());
    fillChannelCombo(keyboardChannel_, settings_.keyboardChannel());
    publishTalkbox_.setToggleState(settings_.publishTalkbox(), juce::dontSendNotification);
    publishKeyboard_.setToggleState(settings_.publishKeyboard(), juce::dontSendNotification);
    publishMerged_.setToggleState(settings_.publishMerged(), juce::dontSendNotification);
    cable_.setSelectedIndex(forwardIndex(settings_.forward()), juce::dontSendNotification);
    controller_.setForward(portFromIndex(cable_.selectedIndex()));
    pushRouting();

    if (!controller_.outputStartupError().empty()) {
        bannerText_ = juce::String(controller_.outputStartupError());
    }

    juce::Component* const children[] = {&title_,
                                         &subtitle_,
                                         &settingsButton_,
                                         &caption_,
                                         &liveTitle_,
                                         &devicesTitle_,
                                         &routingTitle_,
                                         &pitch_,
                                         &wheel_,
                                         &talkboxStatus_,
                                         &keyboardStatus_,
                                         &parserLabel_,
                                         &liveHint_,
                                         &refreshButton_,
                                         &serialRow_,
                                         &keyboardRow_,
                                         &outputRow_,
                                         &cableLabel_,
                                         &cable_,
                                         &deviceHint_,
                                         &talkboxChannelLabel_,
                                         &keyboardChannelLabel_,
                                         &talkboxChannel_,
                                         &keyboardChannel_,
                                         &publishTalkbox_,
                                         &publishKeyboard_,
                                         &publishMerged_,
                                         &routingHint_,
                                         &panicTalkbox_,
                                         &panicKeyboard_,
                                         &panicAll_,
                                         &appearanceTitle_,
                                         &appearanceHint_};
    for (juce::Component* child : children) {
        addAndMakeVisible(child);
    }

    for (const Palette& preview : palettes()) {
        auto card = std::make_unique<ThemeCard>(preview, palette_);
        const juce::String id(preview.id);
        card->onClick = [this, id] { selectTheme(paletteById(id)); };
        addAndMakeVisible(*card);
        themeCards_.push_back(std::move(card));
    }

    refreshDevices();
    selectNamed(serialRow_.combo, settings_.serial());
    selectNamed(keyboardRow_.combo, settings_.keyboard());
    selectNamed(outputRow_.combo, settings_.output());

    refreshButton_.onClick = [this] { refreshDevices(); };
    serialRow_.action.onClick = [this] { toggleSerial(); };
    keyboardRow_.action.onClick = [this] { toggleKeyboard(); };
    outputRow_.action.onClick = [this] { toggleOutput(); };
    serialRow_.combo.onChange = [this] { settings_.setSerial(serialRow_.combo.getText()); };
    keyboardRow_.combo.onChange = [this] { settings_.setKeyboard(keyboardRow_.combo.getText()); };
    outputRow_.combo.onChange = [this] { settings_.setOutput(outputRow_.combo.getText()); };
    const auto routingChanged = [this] { pushRouting(); };
    talkboxChannel_.onChange = routingChanged;
    keyboardChannel_.onChange = routingChanged;
    publishTalkbox_.onClick = routingChanged;
    publishKeyboard_.onClick = routingChanged;
    publishMerged_.onClick = routingChanged;
    cable_.onChange = [this](int index) {
        const OutputPort port = portFromIndex(index);
        controller_.setForward(port);
        settings_.setForward(forwardId(port));
        sync();
    };
    panicTalkbox_.onClick = [this] { controller_.panic(InputSource::Esp32); };
    panicKeyboard_.onClick = [this] { controller_.panic(InputSource::Keyboard); };
    panicAll_.onClick = [this] { controller_.panicAll(); };

    selectTheme(palette_);
    setSize(1120, 900);
    applyPage();
    startTimerHz(30);
}

MainComponent::~MainComponent() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(palette_.background);
    if (!headerMark_.isEmpty()) {
        const auto mark = headerMark_.toFloat();
        g.setColour(palette_.accent);
        g.fillRoundedRectangle(mark, 9.0f);
        g.setColour(palette_.accentText);
        const float x = mark.getCentreX();
        g.fillEllipse(x - 3.5f, mark.getY() + 7.0f, 7.0f, 7.0f);
        g.drawLine(x, mark.getY() + 14.0f, x, mark.getBottom() - 7.0f, 2.0f);
    }
    if (!bannerText_.isEmpty() && !bannerBounds_.isEmpty()) {
        g.setColour(palette_.warn.withAlpha(0.18f));
        g.fillRoundedRectangle(bannerBounds_.toFloat(), 10.0f);
        g.setColour(palette_.text);
        g.setFont(uiFont(13.5f, false));
        g.drawFittedText(bannerText_, bannerBounds_.reduced(14, 6), juce::Justification::centredLeft, 2);
    }
    if (settingsOpen_) {
        return;
    }
    paintCard(g, liveBounds_);
    paintCard(g, devicesBounds_);
    paintCard(g, routingBounds_);
}

void MainComponent::paintCard(juce::Graphics& g, juce::Rectangle<int> bounds) const {
    if (bounds.isEmpty()) {
        return;
    }
    const auto card = bounds.toFloat();
    g.setColour(palette_.surface);
    g.fillRoundedRectangle(card, 16.0f);
    g.setColour(palette_.stroke);
    g.drawRoundedRectangle(card.reduced(0.5f), 16.0f, 1.0f);
}

void MainComponent::resized() {
    auto area = getLocalBounds().reduced(24, 0).withTrimmedTop(10).withTrimmedBottom(18);
    auto header = area.removeFromTop(40);
    headerMark_ = {header.getX(), header.getCentreY() - 13, 26, 26};
    header.removeFromLeft(34);
    caption_.setBounds(header.removeFromRight(120).withSizeKeepingCentre(120, 28));
    header.removeFromRight(4);
    settingsButton_.setBounds(header.removeFromRight(32).withSizeKeepingCentre(32, 32));
    header.removeFromRight(8);
    title_.setBounds(header.removeFromTop(22));
    subtitle_.setBounds(header.removeFromTop(16));

    area.removeFromTop(12);
    bannerBounds_ = {};
    if (!bannerText_.isEmpty()) {
        bannerBounds_ = area.removeFromTop(48);
        area.removeFromTop(12);
    }

    if (settingsOpen_) {
        appearanceTitle_.setBounds(area.removeFromTop(32));
        appearanceHint_.setBounds(area.removeFromTop(24));
        area.removeFromTop(20);
        const int columns = static_cast<int>(themeCards_.size());
        const int gap = 12;
        const int cardW = columns > 0 ? (area.getWidth() - gap * (columns - 1)) / columns : 0;
        const int cardH = juce::jmin(180, area.getHeight());
        for (int i = 0; i < columns; ++i) {
            themeCards_[static_cast<std::size_t>(i)]->setBounds(area.getX() + i * (cardW + gap), area.getY(), cardW, cardH);
        }
        return;
    }

    auto panic = area.removeFromBottom(40);
    area.removeFromBottom(16);
    panicAll_.setBounds(panic.removeFromRight(148));
    panic.removeFromRight(8);
    panicKeyboard_.setBounds(panic.removeFromRight(168));
    panic.removeFromRight(8);
    panicTalkbox_.setBounds(panic.removeFromRight(158));

    const int liveH = juce::jlimit(268, 320, area.getHeight() * 2 / 5);
    liveBounds_ = area.removeFromTop(liveH);
    area.removeFromTop(16);
    devicesBounds_ = area.removeFromLeft(juce::roundToInt(static_cast<float>(area.getWidth()) * 0.58f));
    area.removeFromLeft(16);
    routingBounds_ = area;

    layoutLive(liveBounds_.reduced(20));
    layoutDevices(devicesBounds_.reduced(20));
    layoutRouting(routingBounds_.reduced(20));
}

void MainComponent::layoutLive(juce::Rectangle<int> area) {
    liveTitle_.setBounds(area.removeFromTop(24));
    area.removeFromTop(6);
    auto footer = area.removeFromBottom(58);
    area.removeFromBottom(8);
    auto left = area.removeFromLeft(area.getWidth() / 2);
    left.removeFromRight(10);
    area.removeFromLeft(10);
    pitch_.setBounds(left);
    wheel_.setBounds(area);

    auto status = footer.removeFromTop(18);
    talkboxStatus_.setBounds(status.removeFromLeft(status.getWidth() / 2));
    keyboardStatus_.setBounds(status);
    footer.removeFromTop(2);
    parserLabel_.setBounds(footer.removeFromTop(18));
    liveHint_.setBounds(footer);
}

void MainComponent::layoutDevices(juce::Rectangle<int> area) {
    auto header = area.removeFromTop(28);
    refreshButton_.setBounds(header.removeFromRight(104).withSizeKeepingCentre(104, 28));
    devicesTitle_.setBounds(header);
    area.removeFromTop(12);
    serialRow_.setBounds(area.removeFromTop(60));
    area.removeFromTop(10);
    keyboardRow_.setBounds(area.removeFromTop(60));
    area.removeFromTop(10);
    outputRow_.setBounds(area.removeFromTop(60));
#ifdef _WIN32
    area.removeFromTop(14);
    cableLabel_.setBounds(area.removeFromTop(18));
    area.removeFromTop(6);
    cable_.setBounds(area.removeFromTop(36).withTrimmedRight(126));
#endif
    area.removeFromTop(10);
    deviceHint_.setBounds(area);
}

void MainComponent::layoutRouting(juce::Rectangle<int> area) {
    routingTitle_.setBounds(area.removeFromTop(28));
    area.removeFromTop(12);
    talkboxChannelLabel_.setBounds(area.removeFromTop(18));
    area.removeFromTop(4);
    talkboxChannel_.setBounds(area.removeFromTop(34));
    area.removeFromTop(10);
    keyboardChannelLabel_.setBounds(area.removeFromTop(18));
    area.removeFromTop(4);
    keyboardChannel_.setBounds(area.removeFromTop(34));
    area.removeFromTop(14);
    publishTalkbox_.setBounds(area.removeFromTop(28));
    area.removeFromTop(4);
    publishKeyboard_.setBounds(area.removeFromTop(28));
    area.removeFromTop(4);
    publishMerged_.setBounds(area.removeFromTop(28));
    area.removeFromTop(10);
    routingHint_.setBounds(area);
}

bool MainComponent::keyPressed(const juce::KeyPress& key) {
    if (settingsOpen_ && key == juce::KeyPress::escapeKey) {
        settingsOpen_ = false;
        applyPage();
        return true;
    }
    return false;
}

void MainComponent::parentHierarchyChanged() { colourWindow(); }

void MainComponent::timerCallback() {
    if (++tick_ >= 60) {
        tick_ = 0;
        if (!popupOpen()) {
            refreshDevices();
        }
    }
    sync();
}

void MainComponent::applyPage() {
    const bool main = !settingsOpen_;
    for (juce::Component* child : {static_cast<juce::Component*>(&liveTitle_),
                                   static_cast<juce::Component*>(&devicesTitle_),
                                   static_cast<juce::Component*>(&routingTitle_),
                                   static_cast<juce::Component*>(&pitch_),
                                   static_cast<juce::Component*>(&wheel_),
                                   static_cast<juce::Component*>(&talkboxStatus_),
                                   static_cast<juce::Component*>(&keyboardStatus_),
                                   static_cast<juce::Component*>(&parserLabel_),
                                   static_cast<juce::Component*>(&liveHint_),
                                   static_cast<juce::Component*>(&refreshButton_),
                                   static_cast<juce::Component*>(&serialRow_),
                                   static_cast<juce::Component*>(&keyboardRow_),
                                   static_cast<juce::Component*>(&outputRow_),
                                   static_cast<juce::Component*>(&talkboxChannelLabel_),
                                   static_cast<juce::Component*>(&keyboardChannelLabel_),
                                   static_cast<juce::Component*>(&talkboxChannel_),
                                   static_cast<juce::Component*>(&keyboardChannel_),
                                   static_cast<juce::Component*>(&publishTalkbox_),
                                   static_cast<juce::Component*>(&publishKeyboard_),
                                   static_cast<juce::Component*>(&publishMerged_),
                                   static_cast<juce::Component*>(&routingHint_),
                                   static_cast<juce::Component*>(&panicTalkbox_),
                                   static_cast<juce::Component*>(&panicKeyboard_),
                                   static_cast<juce::Component*>(&panicAll_),
                                   static_cast<juce::Component*>(&deviceHint_)}) {
        child->setVisible(main);
    }
#ifdef _WIN32
    cableLabel_.setVisible(main);
    cable_.setVisible(main);
#else
    cableLabel_.setVisible(false);
    cable_.setVisible(false);
#endif
    appearanceTitle_.setVisible(!main);
    appearanceHint_.setVisible(!main);
    for (const auto& card : themeCards_) {
        card->setVisible(!main);
    }
    settingsButton_.setActive(!main);
    resized();
    repaint();
}

void MainComponent::applyFonts() {
    title_.setFont(uiFont(20.0f, true));
    title_.setColour(juce::Label::textColourId, palette_.text);
    subtitle_.setFont(uiFont(12.0f, false));
    settingsButton_.setPalette(palette_);
    subtitle_.setColour(juce::Label::textColourId, palette_.muted);
    for (juce::Label* label : {&liveTitle_, &devicesTitle_, &routingTitle_, &appearanceTitle_}) {
        label->setFont(uiFont(16.0f, true));
        label->setColour(juce::Label::textColourId, palette_.text);
    }
    for (juce::Label* label : {&talkboxStatus_, &keyboardStatus_, &parserLabel_}) {
        label->setFont(uiFont(12.5f, false));
    }
    for (juce::Label* label : {&cableLabel_, &talkboxChannelLabel_, &keyboardChannelLabel_}) {
        label->setFont(uiFont(13.0f, false));
        label->setColour(juce::Label::textColourId, palette_.muted);
    }
    serialRow_.applyFonts(uiFont(13.0f, true), uiFont(12.0f, false), palette_.text);
    keyboardRow_.applyFonts(uiFont(13.0f, true), uiFont(12.0f, false), palette_.text);
    outputRow_.applyFonts(uiFont(13.0f, true), uiFont(12.0f, false), palette_.text);
    deviceHint_.setAppearance(uiFont(12.5f, false), palette_.muted);
    routingHint_.setAppearance(uiFont(12.5f, false), palette_.muted);
    liveHint_.setAppearance(uiFont(12.5f, false), palette_.warn);
    appearanceHint_.setAppearance(uiFont(13.0f, false), palette_.muted);
    pitch_.setPalette(palette_);
    wheel_.setPalette(palette_);
    cable_.setPalette(palette_);
    caption_.setPalette(palette_);
}

bool MainComponent::wantsWindowDrag(juce::Point<float> positionInContent) const {
    if (positionInContent.y < 0.0f || positionInContent.y > 50.0f) {
        return false;
    }
    const auto point = positionInContent.roundToInt();
    if (settingsButton_.getBounds().contains(point) || caption_.getBounds().contains(point)) {
        return false;
    }
    return true;
}

void MainComponent::selectTheme(const Palette& palette) {
    palette_ = palette;
    laf_.setPalette(palette_);
    sendLookAndFeelChange();
    applyFonts();
    for (const auto& card : themeCards_) {
        card->setChrome(palette_);
        card->setChosen(card->paletteId() == palette_.id);
    }
    settings_.setThemeId(palette_.id);
    colourWindow();
    sync();
    repaint();
}

void MainComponent::colourWindow() {
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>()) {
        window->setColour(juce::DocumentWindow::backgroundColourId, palette_.background);
        window->setColour(juce::ResizableWindow::backgroundColourId, palette_.background);
    }
}

void MainComponent::pushRouting() {
    RouterSettings routing;
    routing.publishTalkbox = publishTalkbox_.getToggleState();
    routing.publishKeyboard = publishKeyboard_.getToggleState();
    routing.publishMerged = publishMerged_.getToggleState();
    routing.talkboxChannel = channelFromCombo(talkboxChannel_);
    routing.keyboardChannel = channelFromCombo(keyboardChannel_);
    controller_.setRouterSettings(routing);
    settings_.setPublishTalkbox(routing.publishTalkbox);
    settings_.setPublishKeyboard(routing.publishKeyboard);
    settings_.setPublishMerged(routing.publishMerged);
    settings_.setTalkboxChannel(routing.talkboxChannel);
    settings_.setKeyboardChannel(routing.keyboardChannel);
}

void MainComponent::refreshDevices() {
    const DeviceLists lists = controller_.listDevices();
    refill(serialRow_.combo, lists.serialPorts, controller_.serialOpen() ? controller_.serialName() : std::string{});
    refill(keyboardRow_.combo, lists.midiInputs, controller_.keyboardOpen() ? controller_.keyboardName() : std::string{});
    refill(outputRow_.combo, lists.midiOutputs, controller_.outputOpen() ? controller_.outputName() : std::string{});
}

bool MainComponent::popupOpen() const {
    return serialRow_.combo.isPopupActive() || keyboardRow_.combo.isPopupActive() || outputRow_.combo.isPopupActive()
           || talkboxChannel_.isPopupActive() || keyboardChannel_.isPopupActive();
}

void MainComponent::sync() {
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>()) {
        caption_.setMaximised(window->isFullScreen());
    }
    const SessionSnapshot snap = controller_.snapshot();

    auto detailFor = [&](bool open, bool connected, bool notes, const juce::String& name) {
        juce::String text = name + dot();
        juce::Colour colour = palette_.muted;
        if (open && connected) {
            text += "Connected";
            colour = palette_.ok;
            if (notes) {
                text += dot() + "Note held";
            }
        } else if (open) {
            text += "Device lost";
            colour = palette_.warn;
        } else {
            text += "Not connected";
        }
        return std::pair<juce::String, juce::Colour>(text, colour);
    };

    const auto talkbox = detailFor(controller_.serialOpen(), snap.esp32Connected, snap.esp32NotesHeld, "Talkbox");
    const auto keyboard = detailFor(controller_.keyboardOpen(), snap.keyboardConnected, snap.keyboardNotesHeld, "Keyboard");
    talkboxStatus_.setText(talkbox.first, juce::dontSendNotification);
    talkboxStatus_.setColour(juce::Label::textColourId, talkbox.second);
    keyboardStatus_.setText(keyboard.first, juce::dontSendNotification);
    keyboardStatus_.setColour(juce::Label::textColourId, keyboard.second);

    if (!snap.hasPitchBend) {
        pitch_.setReading("Pitch bend", "Stick", "Waiting", "Center is 8192", 0.0f, true, false);
    } else {
        const int delta = snap.pitchBend - 8192;
        juce::String detail = delta == 0 ? juce::String("Center") : juce::String(snap.pitchBend);
        detail += dot() + "Channel " + juce::String(snap.pitchBendChannel);
        pitch_.setReading("Pitch bend", "Stick", signedOffset(delta), detail, static_cast<float>(delta) / 8192.0f, true, true);
    }
    if (!snap.hasModWheel) {
        wheel_.setReading("Mod wheel", "Wheel", "Waiting", "CC 1, 0 to 127", 0.0f, false, false);
    } else {
        wheel_.setReading("Mod wheel",
                          "Wheel",
                          juce::String(snap.modWheel),
                          "Channel " + juce::String(snap.modWheelChannel),
                          static_cast<float>(snap.modWheel) / 127.0f,
                          false,
                          true);
    }

    juce::String parser;
    juce::Colour parserColour = palette_.muted;
    if (!snap.esp32Connected && snap.parser.bytesSeen == 0 && !snap.hasPitchBend) {
        parser = "The stick and wheel show up here once the talkbox is connected.";
    } else {
        parser << juce::String(static_cast<juce::int64>(snap.parser.messagesEmitted)) << " messages" << dot()
               << juce::String(static_cast<juce::int64>(snap.parser.bytesDropped)) << " dropped" << dot()
               << juce::String(static_cast<juce::int64>(snap.parser.resyncs)) << " resyncs";
        if (snap.parser.bytesDropped > 0 || snap.parser.resyncs > 0) {
            parserColour = palette_.warn;
        }
    }
    parserLabel_.setText(parser, juce::dontSendNotification);
    parserLabel_.setColour(juce::Label::textColourId, parserColour);

    const bool wantOutputHint = (controller_.serialOpen() || controller_.keyboardOpen()) && !controller_.outputOpen();
    liveHint_.setText(wantOutputHint ? juce::String("Connect a MIDI output to send this to a synth.") : juce::String());

    auto bindRow = [](DeviceRow& row, bool open, const juce::String& live, const juce::String& idle, juce::Colour liveColour,
                      juce::Colour idleColour, const char* liveRole, const char* idleRole, const juce::String& liveText,
                      const juce::String& idleText) {
        if (open) {
            row.setDetail(live, liveColour);
            setRole(row.action, liveText, liveRole);
        } else {
            row.setDetail(idle, idleColour);
            setRole(row.action, idleText, idleRole);
        }
        row.action.setEnabled(open || row.combo.getSelectedId() > 0 || !row.combo.isVisible());
        row.combo.setEnabled(!open);
    };

    juce::String serialLive = "Connected";
    juce::Colour serialColour = palette_.ok;
    if (controller_.serialOpen() && !snap.esp32Connected) {
        serialLive = "Device lost";
        serialColour = palette_.warn;
    }
    bindRow(serialRow_, controller_.serialOpen(), serialLive, "Not connected", serialColour, palette_.muted, "quiet", "primary",
            "Disconnect", "Connect");

    juce::String keyboardLive = "Connected";
    juce::Colour keyboardColour = palette_.ok;
    if (controller_.keyboardOpen() && !snap.keyboardConnected) {
        keyboardLive = "Device lost";
        keyboardColour = palette_.warn;
    }
    bindRow(keyboardRow_, controller_.keyboardOpen(), keyboardLive, "Not connected", keyboardColour, palette_.muted, "quiet",
            "primary", "Disconnect", "Connect");

#ifdef _WIN32
    bindRow(outputRow_, controller_.outputOpen(), sendingLabel(controller_.forward()), "Not connected", palette_.ok, palette_.muted,
            "quiet", "primary", "Disconnect", "Connect");
    outputRow_.action.setEnabled(controller_.outputOpen() || outputRow_.combo.getSelectedId() > 0);
#else
    bindRow(outputRow_, controller_.outputOpen(), "Talkbox, Keyboard, Merged", "Not connected", palette_.ok, palette_.muted, "quiet",
            "primary", "Stop", "Start");
    outputRow_.action.setEnabled(true);
#endif
}

void MainComponent::setBanner(const std::string& error) {
    bannerText_ = juce::String(error);
    resized();
    repaint();
}

void MainComponent::clearBanner() {
    if (bannerText_.isEmpty()) {
        return;
    }
    bannerText_.clear();
    resized();
    repaint();
}

void MainComponent::toggleSerial() {
    if (controller_.serialOpen()) {
        controller_.disconnectSerial();
        clearBanner();
    } else {
        std::string error;
        if (!controller_.connectSerial(serialRow_.combo.getText().toStdString(), error)) {
            setBanner(error);
        } else {
            clearBanner();
        }
    }
    sync();
}

void MainComponent::toggleKeyboard() {
    if (controller_.keyboardOpen()) {
        controller_.disconnectKeyboard();
        clearBanner();
    } else {
        std::string error;
        if (!controller_.connectKeyboard(keyboardRow_.combo.getText().toStdString(), error)) {
            setBanner(error);
        } else {
            clearBanner();
        }
    }
    sync();
}

void MainComponent::toggleOutput() {
    if (controller_.outputOpen()) {
        controller_.disconnectOutput();
        clearBanner();
    } else {
        std::string error;
#ifdef _WIN32
        const std::string name = outputRow_.combo.getText().toStdString();
#else
        const std::string name = "Talkbox";
#endif
        if (!controller_.connectOutput(name, error)) {
            setBanner(error);
        } else {
            clearBanner();
        }
    }
    sync();
}

}  // namespace talkbox::ui
