#include "AppIcon.hpp"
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

class PopoutContent : public juce::Component {
public:
    PopoutContent(SectionPanel& panel, juce::LookAndFeel* laf, const Palette& palette, std::function<void()> onDock)
        : panel_(panel), onDock_(std::move(onDock)) {
        setLookAndFeel(laf);
        setPalette(palette);
        addAndMakeVisible(panel_);
        close_.onClick = [this] {
            if (onDock_) {
                onDock_();
            }
        };
        addAndMakeVisible(close_);
    }

    ~PopoutContent() override { setLookAndFeel(nullptr); }

    void setPalette(const Palette& palette) {
        palette_ = palette;
        close_.ink = palette_.text;
        close_.hot = palette_.danger;
        close_.hotText = palette_.dangerText;
        repaint();
    }

    bool wantsDrag(juce::Point<float> position) const {
        return position.y >= 0.0f && position.y < 44.0f && !close_.getBounds().contains(position.roundToInt());
    }

    // Linux does not turn a caption hit into a window move. Ask the window
    // manager on press, the same way the resize border does.
    void mouseDown(const juce::MouseEvent& event) override {
        if (!event.mods.isLeftButtonDown() || !wantsDrag(event.position)) {
            return;
        }
        if (auto* peer = getPeer()) {
            peer->startHostManagedResize({}, {});
        }
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(palette_.background);
        g.setColour(palette_.text);
        g.setFont(uiFont(15.0f, true));
        g.drawText(getName(), 16, 10, juce::jmax(0, getWidth() - 56), 24, juce::Justification::centredLeft, true);
    }

    void resized() override {
        close_.setBounds(getWidth() - 40, 8, 28, 28);
        panel_.setBounds(getLocalBounds().reduced(12, 0).withTrimmedTop(44).withTrimmedBottom(12));
    }

    SectionPanel& panel_;
    std::function<void()> onDock_;
    Palette palette_{};

    struct CloseButton : juce::Button {
        CloseButton() : juce::Button("Dock") {}
        void paintButton(juce::Graphics& g, bool highlighted, bool down) override {
            if (highlighted || down) {
                g.setColour(down ? hot : ink.withAlpha(0.08f));
                g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), 6.0f);
            }
            g.setColour(highlighted ? hotText : ink.withAlpha(0.8f));
            const float cx = static_cast<float>(getWidth()) * 0.5f;
            const float cy = static_cast<float>(getHeight()) * 0.5f;
            g.drawLine(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f, 1.4f);
            g.drawLine(cx - 4.5f, cy + 4.5f, cx + 4.5f, cy - 4.5f, 1.4f);
        }
        juce::Colour ink{juce::Colours::white};
        juce::Colour hot{juce::Colours::white};
        juce::Colour hotText{juce::Colours::white};
    } close_;
};

class PopoutWindow : public juce::DocumentWindow {
public:
    PopoutWindow(const juce::String& title,
                 SectionPanel& panel,
                 juce::LookAndFeel* laf,
                 const Palette& palette,
                 std::function<void()> onDock)
        : juce::DocumentWindow(title, palette.background, 0), onDock_(std::move(onDock)) {
        setUsingNativeTitleBar(false);
        setTitleBarHeight(0);
        setDropShadowEnabled(true);
        auto* content = new PopoutContent(panel, laf, palette, [this] {
            if (onDock_) {
                onDock_();
            }
        });
        content->setName(title);
        setContentOwned(content, true);
        setResizable(true, false);
        if (auto* limits = getConstrainer()) {
            limits->setMinimumSize(420, 360);
            limits->setMaximumSize(1800, 1400);
        }
        setVisible(true);
        applyAppIcon(*this);
    }

    void setPalette(const Palette& palette) {
        setColour(juce::DocumentWindow::backgroundColourId, palette.background);
        setColour(juce::ResizableWindow::backgroundColourId, palette.background);
        if (auto* content = dynamic_cast<PopoutContent*>(getContentComponent())) {
            content->setPalette(palette);
        }
    }

    void closeButtonPressed() override {
        if (onDock_) {
            onDock_();
        }
    }

    juce::Component::WindowControlKind findControlAtPoint(juce::Point<float> point) const override {
        constexpr float edge = 6.0f;
        const float width = static_cast<float>(getWidth());
        const float height = static_cast<float>(getHeight());
        const bool left = point.x < edge;
        const bool right = point.x >= width - edge;
        const bool top = point.y < edge;
        const bool bottom = point.y >= height - edge;
        if (top && left) {
            return juce::Component::WindowControlKind::sizeTopLeft;
        }
        if (top && right) {
            return juce::Component::WindowControlKind::sizeTopRight;
        }
        if (bottom && left) {
            return juce::Component::WindowControlKind::sizeBottomLeft;
        }
        if (bottom && right) {
            return juce::Component::WindowControlKind::sizeBottomRight;
        }
        if (top) {
            return juce::Component::WindowControlKind::sizeTop;
        }
        if (bottom) {
            return juce::Component::WindowControlKind::sizeBottom;
        }
        if (left) {
            return juce::Component::WindowControlKind::sizeLeft;
        }
        if (right) {
            return juce::Component::WindowControlKind::sizeRight;
        }
        if (auto* content = dynamic_cast<PopoutContent*>(getContentComponent())) {
            if (content->wantsDrag(content->getLocalPoint(this, point))) {
                return juce::Component::WindowControlKind::caption;
            }
        }
        return juce::Component::WindowControlKind::client;
    }

private:
    std::function<void()> onDock_;
};

}  // namespace

struct PoppedPanel {
    std::unique_ptr<PopoutWindow> window;
};

MainComponent::MainComponent()
    : palette_(paletteById(settings_.themeId())),
      host_(controller_.instrumentQueue()),
      serialRow_("Talkbox"),
      keyboardRow_("Keyboard"),
      outputRow_("MIDI output"),
      cableLabel_({}, "Cable carries"),
      talkboxChannelLabel_({}, "Talkbox channel"),
      keyboardChannelLabel_({}, "Keyboard channel"),
      publishTalkbox_("Publish talkbox"),
      publishKeyboard_("Publish keyboard"),
      publishMerged_("Publish merged"),
      pluginLabel_({}, "Plugin"),
      audioLabel_({}, "Audio"),
      levelLabel_({}, "Level"),
      settingsPage_(settings_) {
    laf_.setPalette(palette_);
    setLookAndFeel(&laf_);
    setOpaque(true);
    setWantsKeyboardFocus(true);

    title_.setText("TalkBoxer", juce::dontSendNotification);
    subtitle_.setText("Controller and instrument", juce::dontSendNotification);
    liveTitle_.setText("Live", juce::dontSendNotification);
    devicesTitle_.setText("Devices", juce::dontSendNotification);
    routingTitle_.setText("Routing", juce::dontSendNotification);
    instrumentTitle_.setText("Instrument", juce::dontSendNotification);
    editorTitle_.setText("Instrument", juce::dontSendNotification);
    instrumentStatus_.setText({}, juce::dontSendNotification);
    deviceHint_.setVisible(false);
    routingHint_.setVisible(false);
    liveHint_.setVisible(false);
#ifdef _WIN32
    outputRow_.setPlaceholder("Select a cable");
    cable_.setItems({"Merged", "Talkbox", "Keyboard"});
#else
    outputRow_.setShowsCombo(false);
#endif
    serialRow_.setPlaceholder("Select a port");
    keyboardRow_.setPlaceholder("Select a keyboard");

    refreshButton_.setButtonText("Refresh");
    panicTalkbox_.setButtonText("Panic talkbox");
    panicKeyboard_.setButtonText("Panic keyboard");
    panicAll_.setButtonText("Panic all");
    folderButton_.setButtonText("Folder");
    scanButton_.setButtonText("Scan");
    pluginButton_.setButtonText("Load");
    audioButton_.setButtonText("Enable");
    pluginCombo_.setTextWhenNothingSelected("Select a VST3");
    audioDevice_.setTextWhenNothingSelected("Select an output");
    settingsButton_.onClick = [this] {
        page_ = page_ == Page::Appearance ? Page::Main : Page::Appearance;
        applyPage();
    };
    host_.onScanFinished = [this] {
        refillPlugins();
        sync();
    };
    host_.onEditorChanged = [this] {
        selectedTab_ = 3;
        tabs_.setSelected(3);
        applyPage();
        if (popped_[3] != nullptr && popped_[3]->window != nullptr) {
            popped_[3]->window->toFront(true);
        }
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
    setRole(folderButton_, "Folder", "quiet");
    setRole(scanButton_, "Scan", "quiet");
    setRole(pluginButton_, "Load", "primary");
    setRole(editorButton_, "Show editor", "quiet");
    editorButton_.setVisible(false);
    setRole(audioButton_, "Enable", "primary");
    setRole(testButton_, "Test", "quiet");
    gainSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    gainSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 20);
    gainSlider_.setRange(0.0, 1.0, 0.01);
    gainSlider_.setValue(settings_.outputGain(), juce::dontSendNotification);
    gainSlider_.textFromValueFunction = [](double value) { return juce::String(juce::roundToInt(value * 100.0)) + "%"; };
    gainSlider_.valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue() / 100.0; };
    gainSlider_.onValueChange = [this] {
        host_.setOutputGain(static_cast<float>(gainSlider_.getValue()));
        if (!gainSlider_.isMouseButtonDown()) {
            settings_.setOutputGain(gainSlider_.getValue());
        }
    };
    gainSlider_.onDragEnd = [this] { settings_.setOutputGain(gainSlider_.getValue()); };
    host_.setOutputGain(static_cast<float>(settings_.outputGain()));
    outputMeter_.onClearClip = [this] { host_.clearOutputClip(); };
    testButton_.onClick = [this] {
        const int channel = channelFromCombo(keyboardChannel_);
        host_.playTestNote(channel > 0 ? channel : 1);
    };
    setRole(panicTalkbox_, "Panic talkbox", "quiet");
    setRole(panicKeyboard_, "Panic keyboard", "quiet");
    setRole(panicAll_, "Panic all", "danger");
    for (juce::TextButton* button : {&refreshButton_, &folderButton_, &scanButton_, &pluginButton_, &editorButton_,
                                     &audioButton_, &testButton_, &panicTalkbox_, &panicKeyboard_, &panicAll_}) {
        button->setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    cable_.setMouseCursor(juce::MouseCursor::PointingHandCursor);

    for (juce::Label* label : {&title_, &subtitle_, &liveTitle_, &devicesTitle_, &routingTitle_, &instrumentTitle_,
                               &instrumentStatus_, &editorTitle_, &talkboxStatus_, &keyboardStatus_, &parserLabel_,
                               &cableLabel_, &talkboxChannelLabel_, &keyboardChannelLabel_, &pluginLabel_,
                               &audioLabel_, &levelLabel_, &latencyLabel_}) {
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

    juce::Component* const chrome[] = {&title_,
                                       &subtitle_,
                                       &settingsButton_,
                                       &caption_,
                                       &tabs_,
                                       &panicTalkbox_,
                                       &panicKeyboard_,
                                       &panicAll_};
    for (juce::Component* child : chrome) {
        addAndMakeVisible(child);
    }

    juce::Component* const liveChildren[] = {&pitch_, &wheel_, &talkboxStatus_, &keyboardStatus_, &parserLabel_, &liveHint_};
    juce::Component* const deviceChildren[] = {&refreshButton_, &serialRow_, &keyboardRow_, &outputRow_, &cableLabel_,
                                               &cable_, &deviceHint_};
    juce::Component* const routingChildren[] = {&talkboxChannelLabel_, &talkboxChannel_, &keyboardChannelLabel_,
                                                &keyboardChannel_, &publishTalkbox_, &publishKeyboard_, &publishMerged_,
                                                &routingHint_};
    juce::Component* const instrumentChildren[] = {&pluginLabel_, &instrumentStatus_, &pluginCombo_, &folderButton_,
                                                   &scanButton_, &pluginButton_, &editorButton_, &audioLabel_,
                                                   &audioDevice_, &sampleRate_, &bufferSize_, &channelPair_,
                                                   &audioButton_, &levelLabel_, &latencyLabel_, &gainSlider_,
                                                   &outputMeter_, &testButton_, &host_};
    auto adopt = [](SectionPanel& panel, juce::Component* const* children, int count) {
        for (int i = 0; i < count; ++i) {
            panel.addAndMakeVisible(children[i]);
        }
    };
    adopt(panels_[0], liveChildren, 6);
    adopt(panels_[1], deviceChildren, 7);
    adopt(panels_[2], routingChildren, 8);
    adopt(panels_[3], instrumentChildren, 19);
    panels_[0].setLayOut([this](juce::Rectangle<int> area) { layoutLive(area); });
    panels_[1].setLayOut([this](juce::Rectangle<int> area) { layoutDevices(area); });
    panels_[2].setLayOut([this](juce::Rectangle<int> area) { layoutRouting(area); });
    panels_[3].setLayOut([this](juce::Rectangle<int> area) { layoutInstrument(area); });
    for (auto& panel : panels_) {
        panel.setPalette(palette_);
        addAndMakeVisible(panel);
    }
    tabs_.setPalette(palette_);
    tabs_.setTabs({"Live", "Devices", "Routing", "Instrument"});
    tabs_.onSelect = [this](int index) { selectTab(index, true); };
    tabs_.onTogglePopout = [this](int index) {
        if (popped_[static_cast<std::size_t>(index)] != nullptr) {
            dock(index);
        } else {
            popOut(index);
        }
    };

    settingsPage_.onTheme = [this](const juce::String& id) { selectTheme(paletteById(id)); };
    settingsPage_.onListen = [this] { grabKeyboardFocus(); };
    settingsViewport_.setViewedComponent(&settingsPage_, false);
    settingsViewport_.setScrollBarsShown(true, false);
    settingsViewport_.setOpaque(false);
    addAndMakeVisible(settingsViewport_);
    {
        const int mode = settings_.startupTab();
        const int initial = mode >= 4 ? settings_.lastTab() : mode;
        selectedTab_ = juce::jlimit(0, 3, initial);
        tabs_.setSelected(selectedTab_);
    }

    refreshDevices();
    refillPlugins();
    refillAudio(false);
    selectNamed(serialRow_.combo, settings_.serial());
    selectNamed(keyboardRow_.combo, settings_.keyboard());
    selectNamed(outputRow_.combo, settings_.output());

    refreshButton_.onClick = [this] {
        refreshDevices();
        refillAudio(true);
    };
    folderButton_.onClick = [this] { chooseFolder(); };
    scanButton_.onClick = [this] { scanPlugins(); };
    pluginButton_.onClick = [this] { togglePlugin(); };
    editorButton_.onClick = [this] { host_.toggleEditor(); };
    audioButton_.onClick = [this] { toggleAudio(); };
    pluginCombo_.onChange = [this] {
        if (!host_.loaded()) {
            settings_.setPluginFile(selectedPlugin().description.fileOrIdentifier);
        }
    };
    audioDevice_.onChange = [this] {
        settings_.setAudioDevice(audioDevice_.getText());
        refillAudio(true);
    };
    sampleRate_.onChange = [this] { settings_.setAudioRate(sampleRate_.getText().getIntValue()); };
    bufferSize_.onChange = [this] { settings_.setAudioBuffer(bufferSize_.getText().getIntValue()); };
    channelPair_.onChange = [this] { settings_.setAudioChannel((channelPair_.getSelectedId() - 1) * 2); };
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
    setSize(1080, 760);
    applyPage();
    startTimerHz(30);
}

MainComponent::~MainComponent() {
    stopTimer();
    host_.disableOutput();
    rememberPluginState();
    for (auto& popped : popped_) {
        popped.reset();
    }
    setLookAndFeel(nullptr);
}

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(palette_.background);
    if (!headerMark_.isEmpty() && appIcon().isValid()) {
        g.drawImage(appIcon(), headerMark_.toFloat(), juce::RectanglePlacement::centred);
    }
    if (!bannerText_.isEmpty() && !bannerBounds_.isEmpty()) {
        g.setColour(palette_.warn.withAlpha(0.18f));
        g.fillRoundedRectangle(bannerBounds_.toFloat(), 10.0f);
        g.setColour(palette_.text);
        g.setFont(uiFont(13.5f, false));
        g.drawFittedText(bannerText_, bannerBounds_.reduced(14, 6), juce::Justification::centredLeft, 2);
    }
    if (page_ == Page::Appearance || placeholderBounds_.isEmpty()) {
        return;
    }
    g.setColour(palette_.muted);
    g.setFont(uiFont(14.0f, false));
    const juce::String name = selectedTab_ >= 0 && selectedTab_ < 4
                                  ? juce::String(std::array<const char*, 4>{"Live", "Devices", "Routing", "Instrument"}[static_cast<std::size_t>(selectedTab_)])
                                  : juce::String();
    g.drawFittedText(name + " is open.",
                     placeholderBounds_,
                     juce::Justification::centred,
                     3);
}

void MainComponent::resized() {
    auto area = getLocalBounds().reduced(24, 0).withTrimmedTop(10).withTrimmedBottom(18);
    auto header = area.removeFromTop(40);
    headerMark_ = {header.getX(), header.getCentreY() - 16, 32, 32};
    header.removeFromLeft(40);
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

    if (page_ == Page::Appearance) {
        placeholderBounds_ = {};
        for (auto& panel : panels_) {
            if (panel.getParentComponent() == this) {
                panel.setVisible(false);
            }
        }
        settingsViewport_.setBounds(area);
        const int needed = settingsPage_.preferredHeight();
        const int bar = needed > area.getHeight() ? settingsViewport_.getScrollBarThickness() : 0;
        settingsPage_.setSize(juce::jmax(0, area.getWidth() - bar), needed);
        return;
    }

    tabs_.setBounds(area.removeFromTop(40));
    area.removeFromTop(12);
    auto panic = area.removeFromBottom(40);
    area.removeFromBottom(16);
    panicAll_.setBounds(panic.removeFromRight(148));
    panic.removeFromRight(8);
    panicKeyboard_.setBounds(panic.removeFromRight(168));
    panic.removeFromRight(8);
    panicTalkbox_.setBounds(panic.removeFromRight(158));

    const bool popped = selectedTab_ >= 0 && popped_[static_cast<std::size_t>(selectedTab_)] != nullptr;
    placeholderBounds_ = popped ? area : juce::Rectangle<int>{};
    for (int i = 0; i < 4; ++i) {
        auto& panel = panels_[static_cast<std::size_t>(i)];
        if (panel.getParentComponent() != this) {
            continue;
        }
        const bool show = !popped && i == selectedTab_;
        panel.setVisible(show);
        if (show) {
            const bool unchanged = panel.getBounds() == area;
            panel.setBounds(area);
            if (unchanged) {
                panel.resized();
            }
        }
    }
}

void MainComponent::layoutLive(juce::Rectangle<int> area) {
    auto meters = area.removeFromTop(juce::jmin(area.getHeight(), 132));
    auto left = meters.removeFromLeft(meters.getWidth() / 2);
    left.removeFromRight(10);
    meters.removeFromLeft(10);
    pitch_.setBounds(left);
    wheel_.setBounds(meters);

    area.removeFromTop(16);
    auto footer = area.removeFromTop(juce::jmin(58, area.getHeight()));
    auto status = footer.removeFromTop(18);
    talkboxStatus_.setBounds(status.removeFromLeft(status.getWidth() / 2));
    keyboardStatus_.setBounds(status);
    footer.removeFromTop(2);
    parserLabel_.setBounds(footer.removeFromTop(18));
}

void MainComponent::layoutDevices(juce::Rectangle<int> area) {
    auto header = area.removeFromTop(32);
    refreshButton_.setBounds(header.removeFromRight(104).withSizeKeepingCentre(104, 28));
    area.removeFromTop(8);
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
}

void MainComponent::layoutRouting(juce::Rectangle<int> area) {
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
}

void MainComponent::layoutInstrument(juce::Rectangle<int> area) {
    pluginLabel_.setBounds(area.removeFromTop(18));
    area.removeFromTop(6);
    auto plugins = area.removeFromTop(36);
    pluginButton_.setBounds(plugins.removeFromRight(104));
    plugins.removeFromRight(8);
    if (host_.loaded() && host_.hasEditor()) {
        editorButton_.setVisible(true);
        editorButton_.setBounds(plugins.removeFromRight(124));
        plugins.removeFromRight(8);
    } else {
        editorButton_.setVisible(false);
        editorButton_.setBounds({});
    }
    scanButton_.setBounds(plugins.removeFromRight(84));
    plugins.removeFromRight(8);
    folderButton_.setBounds(plugins.removeFromRight(84));
    plugins.removeFromRight(8);
    pluginCombo_.setBounds(plugins);
    area.removeFromTop(16);
    audioLabel_.setBounds(area.removeFromTop(18));
    area.removeFromTop(6);
    auto audio = area.removeFromTop(36);
    audioButton_.setBounds(audio.removeFromRight(104));
    audio.removeFromRight(8);
    if (outputChannels_ > 2) {
        channelPair_.setVisible(true);
        channelPair_.setBounds(audio.removeFromRight(96));
        audio.removeFromRight(8);
    } else {
        channelPair_.setVisible(false);
        channelPair_.setBounds({});
    }
    bufferSize_.setBounds(audio.removeFromRight(88));
    audio.removeFromRight(8);
    sampleRate_.setBounds(audio.removeFromRight(96));
    audio.removeFromRight(8);
    audioDevice_.setBounds(audio);
    area.removeFromTop(16);
    auto levelTitle = area.removeFromTop(18);
    latencyLabel_.setBounds(levelTitle.removeFromRight(72));
    levelLabel_.setBounds(levelTitle);
    area.removeFromTop(6);
    auto level = area.removeFromTop(36);
    testButton_.setBounds(level.removeFromRight(72));
    level.removeFromRight(8);
    outputMeter_.setBounds(level.removeFromRight(juce::jmin(220, juce::jmax(80, level.getWidth() / 2))));
    level.removeFromRight(8);
    gainSlider_.setBounds(level);
    area.removeFromTop(10);
    instrumentStatus_.setBounds(area.removeFromTop(22));
    host_.setVisible(false);
    host_.setBounds({});
}

bool MainComponent::keyPressed(const juce::KeyPress& key) { return handleShortcutKey(key); }

bool MainComponent::keyPressed(const juce::KeyPress& key, juce::Component*) { return handleShortcutKey(key); }

bool MainComponent::handleShortcutKey(const juce::KeyPress& key) {
    if (settingsPage_.takeCaptureKey(key)) {
        return true;
    }
    if (page_ != Page::Main && key == juce::KeyPress::escapeKey) {
        page_ = Page::Main;
        applyPage();
        return true;
    }
    if (popupOpen()) {
        return false;
    }
    const juce::String action = settingsPage_.commandFor(key);
    if (action.isEmpty()) {
        return false;
    }
    runCommand(action);
    return true;
}

void MainComponent::parentHierarchyChanged() { colourWindow(); }

void MainComponent::timerCallback() {
    host_.serviceTestNote();
    if (++tick_ >= 60) {
        tick_ = 0;
        if (!popupOpen()) {
            refreshDevices();
        }
    }
    sync();
}

void MainComponent::applyPage() {
    const bool main = page_ == Page::Main;
    tabs_.setVisible(main);
    panicTalkbox_.setVisible(main);
    panicKeyboard_.setVisible(main);
    panicAll_.setVisible(main);
#ifdef _WIN32
    cableLabel_.setVisible(true);
    cable_.setVisible(true);
#else
    cableLabel_.setVisible(false);
    cable_.setVisible(false);
#endif
    const bool appearance = page_ == Page::Appearance;
    settingsViewport_.setVisible(appearance);
    if (!appearance) {
        settingsPage_.cancelListen();
    }
    settingsButton_.setActive(appearance);
    resized();
    repaint();
}

void MainComponent::applyFonts() {
    title_.setFont(uiFont(20.0f, true));
    title_.setColour(juce::Label::textColourId, palette_.text);
    subtitle_.setFont(uiFont(12.0f, false));
    settingsButton_.setPalette(palette_);
    subtitle_.setColour(juce::Label::textColourId, palette_.muted);
    for (juce::Label* label : {&liveTitle_, &devicesTitle_, &routingTitle_, &instrumentTitle_, &editorTitle_}) {
        label->setFont(uiFont(16.0f, true));
        label->setColour(juce::Label::textColourId, palette_.text);
    }
    for (juce::Label* label : {&talkboxStatus_, &keyboardStatus_, &parserLabel_, &instrumentStatus_}) {
        label->setFont(uiFont(12.5f, false));
    }
    for (juce::Label* label : {&cableLabel_, &talkboxChannelLabel_, &keyboardChannelLabel_}) {
        label->setFont(uiFont(13.0f, false));
        label->setColour(juce::Label::textColourId, palette_.muted);
    }
    serialRow_.applyFonts(uiFont(13.0f, true), uiFont(12.0f, false), palette_.text);
    keyboardRow_.applyFonts(uiFont(13.0f, true), uiFont(12.0f, false), palette_.text);
    outputRow_.applyFonts(uiFont(13.0f, true), uiFont(12.0f, false), palette_.text);
    for (juce::Label* label : {&pluginLabel_, &audioLabel_, &levelLabel_}) {
        label->setFont(uiFont(13.0f, true));
        label->setColour(juce::Label::textColourId, palette_.text);
    }
    latencyLabel_.setFont(uiFont(12.5f, false));
    latencyLabel_.setColour(juce::Label::textColourId, palette_.muted);
    latencyLabel_.setJustificationType(juce::Justification::centredRight);
    gainSlider_.setColour(juce::Slider::backgroundColourId, palette_.raised);
    gainSlider_.setColour(juce::Slider::trackColourId, palette_.accent);
    gainSlider_.setColour(juce::Slider::thumbColourId, palette_.text);
    gainSlider_.setColour(juce::Slider::textBoxTextColourId, palette_.text);
    gainSlider_.setColour(juce::Slider::textBoxBackgroundColourId, palette_.surface);
    gainSlider_.setColour(juce::Slider::textBoxOutlineColourId, palette_.stroke);
    outputMeter_.setPalette(palette_);
    deviceHint_.setAppearance(uiFont(12.5f, false), palette_.muted);
    routingHint_.setAppearance(uiFont(12.5f, false), palette_.muted);
    liveHint_.setAppearance(uiFont(12.5f, false), palette_.warn);
    settingsPage_.setPalette(palette_);
    pitch_.setPalette(palette_);
    wheel_.setPalette(palette_);
    cable_.setPalette(palette_);
    caption_.setPalette(palette_);
    tabs_.setPalette(palette_);
    for (auto& panel : panels_) {
        panel.setPalette(palette_);
    }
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

void MainComponent::mouseDown(const juce::MouseEvent& event) {
    if (!event.mods.isLeftButtonDown() || !wantsWindowDrag(event.position)) {
        return;
    }
    // Windows drags from the caption hit in findControlAtPoint. The Linux
    // peer ignores that and only moves a window through this call.
    if (auto* peer = getPeer()) {
        peer->startHostManagedResize({}, {});
    }
}

void MainComponent::selectTheme(const Palette& palette) {
    palette_ = palette;
    laf_.setPalette(palette_);
    sendLookAndFeelChange();
    applyFonts();
    settings_.setThemeId(palette_.id);
    colourWindow();
    for (auto& popped : popped_) {
        if (popped != nullptr && popped->window != nullptr) {
            popped->window->setPalette(palette_);
        }
    }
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
           || talkboxChannel_.isPopupActive() || keyboardChannel_.isPopupActive() || pluginCombo_.isPopupActive()
           || audioDevice_.isPopupActive() || sampleRate_.isPopupActive() || bufferSize_.isPopupActive()
           || channelPair_.isPopupActive();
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
        pitch_.setReading("Pitch bend", "Stick", "Waiting", {}, 0.0f, true, false);
    } else {
        const int delta = snap.pitchBend - 8192;
        juce::String detail = delta == 0 ? juce::String("Center") : juce::String(snap.pitchBend);
        detail += dot() + "Channel " + juce::String(snap.pitchBendChannel);
        pitch_.setReading("Pitch bend", "Stick", signedOffset(delta), detail, static_cast<float>(delta) / 8192.0f, true, true);
    }
    if (!snap.hasModWheel) {
        wheel_.setReading("Mod wheel", "Wheel", "Waiting", {}, 0.0f, false, false);
    } else {
        wheel_.setReading("Mod wheel",
                          "Wheel",
                          juce::String(snap.modWheel),
                          "Channel " + juce::String(snap.modWheelChannel),
                          static_cast<float>(snap.modWheel) / 127.0f,
                          false,
                          true);
    }

    const auto nowMs = juce::Time::getMillisecondCounter();
    if (snap.parser.messagesEmitted != lastTalkboxMessages_) {
        lastTalkboxMessages_ = snap.parser.messagesEmitted;
        lastTalkboxMessageMs_ = nowMs;
    }
    const bool talkboxQuiet = lastTalkboxMessages_ == 0 || static_cast<juce::int32>(nowMs - lastTalkboxMessageMs_) > 1000;

    juce::String parser;
    juce::Colour parserColour = palette_.muted;
    if (controller_.serialOpen() && snap.esp32Connected && talkboxQuiet) {
        parser = "Connected, waiting";
    } else if (!snap.esp32Connected && snap.parser.bytesSeen == 0 && !snap.hasPitchBend) {
        parser = {};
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

    if (host_.scanning()) {
        instrumentStatus_.setText("Scanning", juce::dontSendNotification);
        instrumentStatus_.setColour(juce::Label::textColourId, palette_.muted);
    } else if (host_.loaded() && host_.outputEnabled()) {
        instrumentStatus_.setText(host_.loadedName() + dot() + "Playing through " + host_.outputDeviceName(),
                                  juce::dontSendNotification);
        instrumentStatus_.setColour(juce::Label::textColourId, palette_.ok);
    } else if (host_.loaded()) {
        juce::String status = host_.loadedName() + dot() + "Loaded";
        if (!host_.hasEditor()) {
            status += dot() + "No editor";
        } else if (!host_.editorOpen()) {
            status += dot() + "Editor closed";
        } else if (!host_.hasCustomEditor()) {
            status += dot() + "Parameters";
        }
        instrumentStatus_.setText(status, juce::dontSendNotification);
        instrumentStatus_.setColour(juce::Label::textColourId, palette_.text);
    } else if (pluginCombo_.getNumItems() == 0) {
        juce::String status;
        if (settings_.pluginFolder().isNotEmpty()) {
            status = juce::File(settings_.pluginFolder()).getFileName();
        }
        instrumentStatus_.setText(status, juce::dontSendNotification);
        instrumentStatus_.setColour(juce::Label::textColourId, palette_.muted);
    } else {
        instrumentStatus_.setText(juce::String(pluginCombo_.getNumItems()) + " plugins",
                                  juce::dontSendNotification);
        instrumentStatus_.setColour(juce::Label::textColourId, palette_.muted);
    }
    editorTitle_.setText(host_.loaded() ? host_.loadedName() : juce::String("Instrument"), juce::dontSendNotification);

    const bool pluginBusy = host_.scanning();
    pluginCombo_.setEnabled(!host_.loaded() && !pluginBusy);
    scanButton_.setEnabled(!pluginBusy);
    folderButton_.setEnabled(!pluginBusy);
    setRole(scanButton_, pluginBusy ? "Scanning" : "Scan", "quiet");
    setRole(pluginButton_, host_.loaded() ? "Unload" : "Load", host_.loaded() ? "quiet" : "primary");
    pluginButton_.setEnabled(host_.loaded() || pluginCombo_.getSelectedId() > 0);
    const double rate = sampleRate_.getText().getDoubleValue();
    const int buffer = bufferSize_.getText().getIntValue();
    if (rate > 0.0 && buffer > 0) {
        const double milliseconds = 1000.0 * static_cast<double>(buffer) / rate;
        latencyLabel_.setText(juce::String(milliseconds, milliseconds >= 10.0 ? 0 : 1) + " ms", juce::dontSendNotification);
    } else {
        latencyLabel_.setText({}, juce::dontSendNotification);
    }
    const float instant = host_.takeOutputPeak();
    outputMeterLevel_ = juce::jmax(instant, outputMeterLevel_ * 0.82f);
    if (!host_.outputEnabled()) {
        outputMeterLevel_ = 0.0f;
        host_.clearOutputClip();
    }
    outputMeter_.setLevel(outputMeterLevel_, host_.outputEnabled() && host_.outputClipped());
    testButton_.setEnabled(host_.loaded() && host_.outputEnabled());

    const bool showEditorButton = host_.loaded() && host_.hasEditor();
    editorButton_.setVisible(showEditorButton);
    if (showEditorButton) {
        setRole(editorButton_, host_.editorOpen() ? "Hide editor" : "Show editor", "quiet");
    }
    setRole(audioButton_, host_.outputEnabled() ? "Disable" : "Enable", host_.outputEnabled() ? "quiet" : "primary");
    audioButton_.setEnabled(host_.outputEnabled() || audioDevice_.getSelectedId() > 0);
    audioDevice_.setEnabled(!host_.outputEnabled());
    sampleRate_.setEnabled(!host_.outputEnabled());
    bufferSize_.setEnabled(!host_.outputEnabled());
    channelPair_.setEnabled(!host_.outputEnabled());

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

PluginChoice MainComponent::selectedPlugin() const {
    const int index = pluginCombo_.getSelectedItemIndex();
    if (index >= 0 && index < static_cast<int>(host_.plugins().size())) {
        return host_.plugins()[static_cast<std::size_t>(index)];
    }
    PluginChoice choice;
    choice.name = pluginCombo_.getText();
    choice.description.name = choice.name;
    choice.description.fileOrIdentifier = settings_.pluginFile();
    choice.described = false;
    return choice;
}

void MainComponent::refillPlugins() {
    const juce::String keep = host_.loaded() ? host_.loadedPath() : settings_.pluginFile();
    pluginCombo_.clear(juce::dontSendNotification);
    int id = 1;
    juce::StringArray seen;
    for (const PluginChoice& choice : host_.plugins()) {
        juce::String label = choice.name.isNotEmpty() ? choice.name : juce::String("Plugin");
        if (seen.contains(label)) {
            const juce::String maker = choice.description.manufacturerName;
            if (maker.isNotEmpty()) {
                label += "  " + maker;
            }
        }
        seen.add(choice.name);
        pluginCombo_.addItem(label, id++);
    }
    if (!keep.isEmpty()) {
        bool found = false;
        const auto& plugins = host_.plugins();
        for (int i = 0; i < static_cast<int>(plugins.size()); ++i) {
            if (plugins[static_cast<std::size_t>(i)].description.fileOrIdentifier == keep) {
                pluginCombo_.setSelectedId(i + 1, juce::dontSendNotification);
                found = true;
                break;
            }
        }
        if (!found) {
            pluginCombo_.addItem(juce::File(keep).getFileNameWithoutExtension(), id);
            pluginCombo_.setSelectedId(id, juce::dontSendNotification);
        }
    }
}

void MainComponent::refillAudio(bool probe) {
    const juce::String device = audioDevice_.getText().isNotEmpty() ? audioDevice_.getText() : settings_.audioDevice();
    const OutputChoices choices = host_.outputChoices(device, probe);
    outputChannels_ = juce::jmax(1, choices.outputChannels);

    juce::StringArray devices;
    for (const auto& name : choices.devices) {
        devices.add(name);
    }
    const juce::String previousDevice = audioDevice_.getText();
    bool sameDevices = audioDevice_.getNumItems() == devices.size();
    for (int i = 0; sameDevices && i < devices.size(); ++i) {
        sameDevices = audioDevice_.getItemText(i) == devices[i];
    }
    if (!sameDevices) {
        audioDevice_.clear(juce::dontSendNotification);
        for (int i = 0; i < devices.size(); ++i) {
            audioDevice_.addItem(devices[i], i + 1);
        }
    }
    const juce::String wantedDevice = previousDevice.isNotEmpty() ? previousDevice : settings_.audioDevice();
    selectNamed(audioDevice_, wantedDevice);

    const juce::String previousRate = sampleRate_.getText();
    sampleRate_.clear(juce::dontSendNotification);
    for (int i = 0; i < choices.sampleRates.size(); ++i) {
        sampleRate_.addItem(juce::String(juce::roundToInt(choices.sampleRates[i])), i + 1);
    }
    const juce::String wantedRate = previousRate.isNotEmpty() ? previousRate : juce::String(settings_.audioRate());
    selectNamed(sampleRate_, wantedRate);
    if (sampleRate_.getSelectedId() <= 0 && sampleRate_.getNumItems() > 0) {
        const int fallback = sampleRate_.getNumItems() > 1 ? 2 : 1;
        sampleRate_.setSelectedId(fallback, juce::dontSendNotification);
    }

    const juce::String previousBuffer = bufferSize_.getText();
    bufferSize_.clear(juce::dontSendNotification);
    for (int i = 0; i < choices.bufferSizes.size(); ++i) {
        bufferSize_.addItem(juce::String(choices.bufferSizes[i]), i + 1);
    }
    const juce::String wantedBuffer = previousBuffer.isNotEmpty() ? previousBuffer : juce::String(settings_.audioBuffer());
    selectNamed(bufferSize_, wantedBuffer);
    if (bufferSize_.getSelectedId() <= 0) {
        selectNamed(bufferSize_, "256");
    }
    if (bufferSize_.getSelectedId() <= 0 && bufferSize_.getNumItems() > 0) {
        bufferSize_.setSelectedId(1, juce::dontSendNotification);
    }

    const int previousChannel = channelPair_.getSelectedId();
    channelPair_.clear(juce::dontSendNotification);
    const int pairs = juce::jmax(1, (outputChannels_ + 1) / 2);
    for (int pair = 0; pair < pairs; ++pair) {
        const int first = pair * 2 + 1;
        const int last = juce::jmin(outputChannels_, first + 1);
        const juce::String label = first == last ? "Ch " + juce::String(first) : juce::String(first) + "-" + juce::String(last);
        channelPair_.addItem(label, pair + 1);
    }
    const int savedPair = previousChannel > 0 ? previousChannel : settings_.audioChannel() / 2 + 1;
    channelPair_.setSelectedId(juce::jlimit(1, pairs, savedPair), juce::dontSendNotification);
    channelPair_.setVisible(outputChannels_ > 2);
}

void MainComponent::rememberPluginState() {
    if (!host_.loaded()) {
        return;
    }
    settings_.setPluginFile(host_.loadedPath());
    const juce::MemoryBlock block = host_.state();
    settings_.setPluginState(block.getSize() == 0 ? juce::String() : block.toBase64Encoding());
}

void MainComponent::togglePlugin() {
    if (host_.loaded()) {
        rememberPluginState();
        host_.unload();
        clearBanner();
        applyPage();
        sync();
        return;
    }

    const PluginChoice choice = selectedPlugin();
    if (choice.description.fileOrIdentifier.isEmpty() && !choice.described) {
        return;
    }
    const juce::String previousPath = settings_.pluginFile();
    const juce::String previousState = settings_.pluginState();
    juce::String error;
    if (!host_.load(choice, error)) {
        setBanner(error.toStdString());
        sync();
        return;
    }
    clearBanner();
    if (host_.loadedPath() == previousPath && previousState.isNotEmpty()) {
        juce::MemoryBlock block;
        if (block.fromBase64Encoding(previousState)) {
            host_.restoreState(block);
        }
    } else {
        settings_.setPluginFile(host_.loadedPath());
        settings_.setPluginState({});
    }
    selectedTab_ = 3;
    tabs_.setSelected(3);
    applyPage();
    if (popped_[3] != nullptr && popped_[3]->window != nullptr) {
        popped_[3]->window->toFront(true);
    }
    host_.raiseEditor();
    sync();
}

void MainComponent::toggleAudio() {
    if (host_.outputEnabled()) {
        host_.disableOutput();
        clearBanner();
        sync();
        return;
    }
    const int channel = outputChannels_ > 2 ? juce::jmax(0, channelPair_.getSelectedId() - 1) * 2 : 0;
    juce::String error;
    if (!host_.enableOutput(audioDevice_.getText(),
                            sampleRate_.getText().getDoubleValue(),
                            bufferSize_.getText().getIntValue(),
                            channel,
                            error)) {
        setBanner(error.toStdString());
    } else {
        settings_.setAudioDevice(audioDevice_.getText());
        settings_.setAudioRate(sampleRate_.getText().getIntValue());
        settings_.setAudioBuffer(bufferSize_.getText().getIntValue());
        settings_.setAudioChannel(channel);
        clearBanner();
    }
    sync();
}

void MainComponent::selectTab(int index, bool remember) {
    if (index < 0 || index > 3) {
        return;
    }
    selectedTab_ = index;
    if (remember) {
        settings_.setLastTab(index);
    }
    tabs_.setSelected(index);
    if (page_ != Page::Main) {
        page_ = Page::Main;
    }
    if (popped_[static_cast<std::size_t>(index)] != nullptr && popped_[static_cast<std::size_t>(index)]->window != nullptr) {
        popped_[static_cast<std::size_t>(index)]->window->toFront(true);
    }
    applyPage();
}

void MainComponent::runCommand(const juce::String& action) {
    if (action == "panicTalkbox") {
        controller_.panic(InputSource::Esp32);
    } else if (action == "panicKeyboard") {
        controller_.panic(InputSource::Keyboard);
    } else if (action == "panicAll") {
        controller_.panicAll();
    } else if (action == "toggleSerial") {
        toggleSerial();
    } else if (action == "toggleKeyboard") {
        toggleKeyboard();
    } else if (action == "toggleOutput") {
        toggleOutput();
    } else if (action == "refreshDevices") {
        refreshDevices();
        refillAudio(true);
    } else if (action == "scanPlugins") {
        scanPlugins();
    } else if (action == "togglePlugin") {
        togglePlugin();
    } else if (action == "toggleAudio") {
        toggleAudio();
    } else if (action == "showLive") {
        selectTab(0, true);
    } else if (action == "showDevices") {
        selectTab(1, true);
    } else if (action == "showRouting") {
        selectTab(2, true);
    } else if (action == "showInstrument") {
        selectTab(3, true);
    } else if (action == "togglePopout") {
        if (popped_[static_cast<std::size_t>(selectedTab_)] != nullptr) {
            dock(selectedTab_);
        } else {
            popOut(selectedTab_);
        }
    } else if (action == "toggleSettings") {
        page_ = page_ == Page::Appearance ? Page::Main : Page::Appearance;
        applyPage();
    }
}

void MainComponent::popOut(int index) {
    if (index < 0 || index >= 4 || popped_[static_cast<std::size_t>(index)] != nullptr) {
        return;
    }
    auto& panel = panels_[static_cast<std::size_t>(index)];
    if (panel.getParentComponent() != nullptr) {
        panel.getParentComponent()->removeChildComponent(&panel);
    }
    const char* names[] = {"Live", "Devices", "Routing", "Instrument"};
    const int widths[] = {780, 860, 560, 980};
    const int heights[] = {520, 640, 560, 760};
    juce::Component::SafePointer<MainComponent> safe(this);
    auto window = std::make_unique<PopoutWindow>(names[index], panel, &laf_, palette_, [safe, index] {
        juce::MessageManager::callAsync([safe, index] {
            if (safe != nullptr) {
                safe->dock(index);
            }
        });
    });
    if (auto* top = findParentComponentOfClass<juce::DocumentWindow>()) {
        window->setBounds(top->getX() + 32 + index * 26, top->getY() + 32 + index * 26, widths[index], heights[index]);
    } else {
        window->centreWithSize(widths[index], heights[index]);
    }
    window->addKeyListener(this);
    window->toFront(true);
    popped_[static_cast<std::size_t>(index)] = std::make_unique<PoppedPanel>();
    popped_[static_cast<std::size_t>(index)]->window = std::move(window);
    tabs_.setPopped(index, true);
    selectedTab_ = index;
    tabs_.setSelected(index);
    applyPage();
}

void MainComponent::dock(int index) {
    if (index < 0 || index >= 4 || popped_[static_cast<std::size_t>(index)] == nullptr) {
        return;
    }
    auto& panel = panels_[static_cast<std::size_t>(index)];
    if (panel.getParentComponent() != nullptr) {
        panel.getParentComponent()->removeChildComponent(&panel);
    }
    addAndMakeVisible(panel);
    popped_[static_cast<std::size_t>(index)].reset();
    tabs_.setPopped(index, false);
    selectedTab_ = index;
    tabs_.setSelected(index);
    applyPage();
}

void MainComponent::chooseFolder() {
    juce::File start = settings_.pluginFolder().isNotEmpty() ? juce::File(settings_.pluginFolder())
                                                              : juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    folderChooser_ = std::make_unique<juce::FileChooser>("VST3 folder", start, juce::String(), true);
    const int browserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories;
    juce::Component::SafePointer<MainComponent> safe(this);
    folderChooser_->launchAsync(browserFlags, [safe](const juce::FileChooser& chooser) {
        if (safe == nullptr) {
            return;
        }
        auto* self = safe.getComponent();
        const juce::File folder = chooser.getResult();
        if (!folder.isDirectory()) {
            return;
        }
        self->settings_.setPluginFolder(folder.getFullPathName());
        self->scanPlugins();
    });
}

void MainComponent::scanPlugins() {
    juce::StringArray folders = InstrumentHost::defaultFolders();
    if (settings_.pluginFolder().isNotEmpty()) {
        folders.addIfNotAlreadyThere(settings_.pluginFolder());
    }
    host_.scan(folders);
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
