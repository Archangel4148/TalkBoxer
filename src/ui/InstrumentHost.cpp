#include "AppIcon.hpp"
#include "InstrumentHost.hpp"
#include "Palette.hpp"

#include <cmath>

namespace talkbox::ui {
namespace {

juce::StringArray preferredRates(const juce::Array<double>& available) {
    juce::StringArray labels;
    const double wanted[] = {44100.0, 48000.0};
    for (double rate : wanted) {
        for (double candidate : available) {
            if (candidate > rate - 1.0 && candidate < rate + 1.0) {
                labels.add(juce::String(juce::roundToInt(candidate)));
                break;
            }
        }
    }
    if (labels.isEmpty()) {
        const int limit = juce::jmin(6, available.size());
        for (int i = 0; i < limit; ++i) {
            labels.add(juce::String(juce::roundToInt(available[i])));
        }
    }
    if (labels.isEmpty()) {
        labels.add("44100");
        labels.add("48000");
    }
    return labels;
}

juce::Array<int> preferredBuffers(const juce::Array<int>& available) {
    const int wanted[] = {64, 128, 256, 512};
    juce::Array<int> buffers;
    for (int size : wanted) {
        if (available.contains(size)) {
            buffers.add(size);
        }
    }
    if (buffers.isEmpty()) {
        for (int size : available) {
            if (size >= 32 && size <= 1024 && buffers.size() < 6) {
                buffers.add(size);
            }
        }
    }
    if (buffers.isEmpty()) {
        buffers.add(128);
        buffers.add(256);
        buffers.add(512);
    }
    return buffers;
}

class PluginEditorWindow : public juce::DocumentWindow {
public:
    PluginEditorWindow(const juce::String& title, juce::AudioProcessorEditor& editor, bool resizable, std::function<void()> onHidden)
        : juce::DocumentWindow(title, juce::Colour(0xff161616), juce::DocumentWindow::closeButton),
          onHidden_(std::move(onHidden)) {
        setUsingNativeTitleBar(true);
        setContentNonOwned(&editor, true);
        setResizable(resizable, false);
        if (resizable) {
            setResizeLimits(240, 160, 4000, 3000);
        }
    }

    void closeButtonPressed() override {
        // The window is deleted after this returns. Deleting it here would
        // run during the click that is still using it, and the default close
        // would quit the whole application.
        if (onHidden_) {
            onHidden_();
        }
    }

private:
    std::function<void()> onHidden_;
};

void placeEditorWindow(juce::Component& owner, juce::DocumentWindow& window) {
    auto* top = owner.getTopLevelComponent();
    if (top == nullptr || top == &owner) {
        window.centreWithSize(window.getWidth(), window.getHeight());
        return;
    }
    const auto main = top->getScreenBounds();
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(main);
    if (display == nullptr) {
        window.setTopLeftPosition(main.getX() + 40, main.getY() + 40);
        return;
    }
    const auto area = display->userArea;
    int x = main.getRight() + 16;
    int y = main.getY();
    if (x + window.getWidth() > area.getRight()) {
        x = area.getX() + juce::jmax(0, (area.getWidth() - window.getWidth()) / 2);
        y = main.getY() + 40;
    }
    if (y + window.getHeight() > area.getBottom()) {
        y = juce::jmax(area.getY(), area.getBottom() - window.getHeight());
    }
    x = juce::jlimit(area.getX(), juce::jmax(area.getX(), area.getRight() - window.getWidth()), x);
    y = juce::jlimit(area.getY(), juce::jmax(area.getY(), area.getBottom() - window.getHeight()), y);
    window.setTopLeftPosition(x, y);
}

const juce::PluginDescription* preferInstrument(const juce::OwnedArray<juce::PluginDescription>& types) {
    for (const auto* type : types) {
        if (type != nullptr && type->isInstrument) {
            return type;
        }
    }
    return types.isEmpty() ? nullptr : types.getFirst();
}

juce::MidiMessage messageFor(const talkbox::MidiEvent& event) {
    if (!event.isChannelVoice()) {
        return {};
    }
    if (event.kind() == talkbox::MidiKind::ProgramChange || event.kind() == talkbox::MidiKind::ChannelPressure) {
        return juce::MidiMessage(event.status, event.data1);
    }
    return juce::MidiMessage(event.status, event.data1, event.data2);
}

}  // namespace

InstrumentHost::InstrumentHost(InstrumentQueue& queue) : juce::Thread("VST3 scan"), queue_(queue) {
    formats_.addFormat(new juce::VST3PluginFormat());
    // Zero channels so JUCE registers WASAPI or ALSA without opening the
    // default speakers. Output stays closed until Enable.
    devices_.initialise(0, 0, nullptr, false);
    if (devices_.getCurrentAudioDevice() != nullptr) {
        devices_.closeAudioDevice();
    }
    setOpaque(false);

    editorNote_.setBorderSize({});
    editorNote_.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(editorNote_);
    editorNote_.setVisible(false);
}

void InstrumentHost::toggleEditor() {
    if (editorWindow_ != nullptr) {
        dismissEditor();
    } else {
        showEditor();
    }
}

InstrumentHost::~InstrumentHost() {
    alive_->store(false);
    signalThreadShouldExit();
    stopThread(8000);
    suspendCallback();
    destroyPlugin();
    disableOutput();
}

juce::StringArray InstrumentHost::defaultFolders() {
    juce::StringArray folders;
#if JUCE_WINDOWS
    folders.add(juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory)
                    .getChildFile("Common Files")
                    .getChildFile("VST3")
                    .getFullPathName());
    folders.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                    .getChildFile("AppData")
                    .getChildFile("Local")
                    .getChildFile("Programs")
                    .getChildFile("Common")
                    .getChildFile("VST3")
                    .getFullPathName());
#elif JUCE_LINUX
    folders.add("/usr/lib/vst3");
    folders.add("/usr/local/lib/vst3");
    folders.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".vst3").getFullPathName());
#else
    folders.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                    .getChildFile("Library")
                    .getChildFile("Audio")
                    .getChildFile("Plug-Ins")
                    .getChildFile("VST3")
                    .getFullPathName());
#endif
    return folders;
}

void InstrumentHost::scan(const juce::StringArray& folders) {
    if (isThreadRunning()) {
        return;
    }
    scanFolders_ = folders;
    scanning_.store(true);
    if (!startThread(juce::Thread::Priority::low)) {
        scanning_.store(false);
    }
}

void InstrumentHost::run() {
    std::vector<PluginChoice> found;
    const auto registered = formats_.getFormats();
    auto* format = registered.isEmpty() ? nullptr : registered.getFirst();
    if (format != nullptr) {
        juce::KnownPluginList list;
        const juce::File dead = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                    .getChildFile("Talkbox")
                                    .getChildFile("vst3-scan.txt");
        dead.getParentDirectory().createDirectory();
        juce::FileSearchPath search;
        juce::StringArray bundles;
        for (const auto& folder : scanFolders_) {
            if (folder.isEmpty()) {
                continue;
            }
            const juce::File file(folder);
            // Directory search only visits children. A selected Dexed.vst3
            // bundle is the plugin, so it has to be scanned as a file.
            if (file.hasFileExtension(".vst3")) {
                if (file.exists()) {
                    bundles.addIfNotAlreadyThere(file.getFullPathName());
                }
                continue;
            }
            search.add(file);
        }
        if (search.getNumPaths() > 0) {
            juce::PluginDirectoryScanner scanner(list, *format, search, true, dead, false);
            juce::String name;
            while (!threadShouldExit() && scanner.scanNextFile(true, name)) {
            }
        }
        for (const auto& bundle : bundles) {
            if (threadShouldExit()) {
                break;
            }
            juce::OwnedArray<juce::PluginDescription> types;
            list.scanAndAddFile(bundle, true, types, *format);
        }
        for (const auto& description : list.getTypes()) {
            PluginChoice choice;
            choice.name = description.name.isNotEmpty() ? description.name : description.descriptiveName;
            choice.description = description;
            choice.described = true;
            found.push_back(std::move(choice));
        }
    }

    auto alive = alive_;
    juce::MessageManager::callAsync([this, alive, found]() mutable {
        if (!alive->load()) {
            return;
        }
        publishScan(std::move(found));
    });
}

void InstrumentHost::publishScan(std::vector<PluginChoice> found) {
    plugins_ = std::move(found);
    scanning_.store(false);
    if (onScanFinished) {
        onScanFinished();
    }
}

bool InstrumentHost::load(const PluginChoice& choice, juce::String& error) {
    if (scanning_.load()) {
        error = "Wait for the plugin scan to finish.";
        return false;
    }
    if (choice.described && choice.description.fileOrIdentifier.isNotEmpty()) {
        return instantiate(choice.description, error);
    }
    const juce::File file(choice.description.fileOrIdentifier);
    if (!file.exists()) {
        error = "That plugin file is missing.";
        return false;
    }
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, file.getFullPathName());
    const juce::PluginDescription* description = preferInstrument(types);
    if (description == nullptr) {
        error = "That file does not contain a VST3 plugin.";
        return false;
    }
    return instantiate(*description, error);
}

bool InstrumentHost::instantiate(const juce::PluginDescription& description, juce::String& error) {
    suspendCallback();
    destroyPlugin();
    queue_.clear();

    juce::String createError;
    plugin_ = formats_.createPluginInstance(description, 48000.0, 512, createError);
    if (plugin_ == nullptr) {
        error = createError.isNotEmpty() ? createError : juce::String("Could not load that plugin.");
        resumeCallback();
        if (onEditorChanged) {
            onEditorChanged();
        }
        return false;
    }

    plugin_->enableAllBuses();
    if (plugin_->getTotalNumOutputChannels() <= 0) {
        plugin_->setPlayConfigDetails(0, 2, 48000.0, 512);
    }
    loadedName_ = description.name.isNotEmpty() ? description.name : description.descriptiveName;
    loadedPath_ = description.fileOrIdentifier;
    if (!outputOn_) {
        preparePlugin(48000.0, 512);
    }
    createEditor();
    resumeCallback();
    openEditorWindow();
    resized();
    if (onEditorChanged) {
        onEditorChanged();
    }
    return true;
}

void InstrumentHost::unload() {
    const bool held = testNoteOn_;
    const int channel = testNoteChannel_;
    releaseTestNote();
    suspendCallback();
    if (held) {
        deliverNoteOff(channel);
    }
    destroyPlugin();
    queue_.clear();
    resumeCallback();
    if (onEditorChanged) {
        onEditorChanged();
    }
}

void InstrumentHost::destroyPlugin() {
    editorClosing_ = false;
    releaseEditorView();
    editorPositionSaved_ = false;
    customEditor_ = false;
    editorAvailable_ = false;
    if (plugin_ != nullptr && prepared_) {
        plugin_->releaseResources();
    }
    prepared_ = false;
    plugin_.reset();
    loadedName_.clear();
    loadedPath_.clear();
    updateEditorChrome();
}

void InstrumentHost::createEditor() {
    editor_.reset();
    customEditor_ = false;
    if (plugin_ == nullptr) {
        editorAvailable_ = false;
        return;
    }
    if (plugin_->hasEditor()) {
        editor_.reset(plugin_->createEditor());
        customEditor_ = editor_ != nullptr;
    }
    if (editor_ == nullptr && !plugin_->getParameters().isEmpty()) {
        editor_.reset(new juce::GenericAudioProcessorEditor(*plugin_));
    }
    if (editor_ != nullptr && (editor_->getWidth() < 1 || editor_->getHeight() < 1)) {
        editor_->setSize(640, 400);
    }
    if (editor_ != nullptr && !customEditor_) {
        editor_->setResizable(true, false);
    }
    editorAvailable_ = editor_ != nullptr || plugin_->hasEditor() || !plugin_->getParameters().isEmpty();
}

void InstrumentHost::openEditorWindow() {
    if (editor_ == nullptr) {
        updateEditorChrome();
        return;
    }
    const bool resizable = !customEditor_ || editor_->isResizable();
    auto alive = alive_;
    editorWindow_.reset(new PluginEditorWindow(loadedName_, *editor_, resizable, [this, alive] {
        if (alive->load()) {
            dismissEditor();
        }
    }));
    if (editorPositionSaved_) {
        editorWindow_->setTopLeftPosition(editorPosition_);
    } else {
        placeEditorWindow(*this, *editorWindow_);
    }
    editorWindow_->setVisible(true);
    applyAppIcon(*editorWindow_);
    editorWindow_->toFront(true);
    updateEditorChrome();
}

void InstrumentHost::dismissEditor() {
    if (editorClosing_ || (editor_ == nullptr && editorWindow_ == nullptr)) {
        return;
    }
    editorClosing_ = true;
    updateEditorChrome();
    auto alive = alive_;
    juce::MessageManager::callAsync([this, alive] {
        if (!alive->load()) {
            return;
        }
        if (editor_ == nullptr && editorWindow_ == nullptr) {
            editorClosing_ = false;
            updateEditorChrome();
            return;
        }
        const bool resume = callbackAdded_;
        suspendCallback();
        releaseEditorView();
        if (resume) {
            resumeCallback();
        }
        editorClosing_ = false;
        updateEditorChrome();
        resized();
    });
}

void InstrumentHost::releaseEditorView() {
    if (editorWindow_ != nullptr) {
        editorPosition_ = editorWindow_->getPosition();
        editorPositionSaved_ = true;
        editorWindow_->clearContentComponent();
        editorWindow_.reset();
    }
    editor_.reset();
}

void InstrumentHost::showEditor() {
    if (plugin_ == nullptr || !editorAvailable_ || editorClosing_) {
        return;
    }
    if (editorWindow_ != nullptr) {
        editorWindow_->toFront(true);
        return;
    }
    const bool resume = callbackAdded_;
    suspendCallback();
    if (editor_ == nullptr) {
        createEditor();
    }
    if (resume) {
        resumeCallback();
    }
    openEditorWindow();
    resized();
}

void InstrumentHost::raiseEditor() {
    if (editorWindow_ != nullptr && editorWindow_->isVisible()) {
        editorWindow_->toFront(true);
    }
}

void InstrumentHost::updateEditorChrome() { editorNote_.setVisible(false); }

juce::MemoryBlock InstrumentHost::state() const {
    juce::MemoryBlock block;
    if (plugin_ != nullptr) {
        plugin_->getStateInformation(block);
    }
    return block;
}

void InstrumentHost::restoreState(const juce::MemoryBlock& block) {
    if (plugin_ == nullptr || block.getSize() == 0) {
        return;
    }
    const bool resume = callbackAdded_;
    suspendCallback();
    plugin_->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    if (resume) {
        resumeCallback();
    }
}

OutputChoices InstrumentHost::outputChoices(const juce::String& deviceName, bool probe) {
    OutputChoices choices;
    const double fallbackRates[] = {44100.0, 48000.0};
    for (double rate : fallbackRates) {
        choices.sampleRates.add(rate);
    }
    choices.bufferSizes = preferredBuffers({});

    for (auto* type : devices_.getAvailableDeviceTypes()) {
        type->scanForDevices();
        for (const auto& name : type->getDeviceNames(false)) {
            choices.devices.addIfNotAlreadyThere(name);
        }
        if (!probe || deviceName.isEmpty() || !type->getDeviceNames(false).contains(deviceName)) {
            continue;
        }
        std::unique_ptr<juce::AudioIODevice> device(type->createDevice(deviceName, {}));
        if (device == nullptr) {
            continue;
        }
        const int outputs = device->getOutputChannelNames().size();
        juce::BigInteger channels;
        channels.setRange(0, juce::jlimit(1, 2, outputs), true);
        const juce::String opened = device->open({}, channels, 48000.0, 256);
        juce::Array<double> rates = device->getAvailableSampleRates();
        juce::Array<int> buffers = device->getAvailableBufferSizes();
        device->close();
        if (outputs > 0) {
            choices.outputChannels = outputs;
        }
        if (!rates.isEmpty()) {
            choices.sampleRates = rates;
        }
        choices.bufferSizes = preferredBuffers(buffers);
    }

    juce::Array<double> narrowed;
    for (const auto& label : preferredRates(choices.sampleRates)) {
        narrowed.add(label.getDoubleValue());
    }
    if (!narrowed.isEmpty()) {
        choices.sampleRates = narrowed;
    }
    return choices;
}

bool InstrumentHost::enableOutput(const juce::String& deviceName,
                                  double sampleRate,
                                  int bufferSize,
                                  int firstChannel,
                                  juce::String& error) {
    if (deviceName.isEmpty()) {
        error = "Select an audio output.";
        return false;
    }
    disableOutput();
    queue_.clear();

    auto open = [&](bool stereo) {
        juce::AudioDeviceManager::AudioDeviceSetup setup;
        setup.outputDeviceName = deviceName;
        setup.inputDeviceName.clear();
        setup.sampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
        setup.bufferSize = bufferSize > 0 ? bufferSize : 256;
        setup.useDefaultInputChannels = false;
        setup.useDefaultOutputChannels = false;
        setup.inputChannels.clear();
        setup.outputChannels.clear();
        setup.outputChannels.setBit(juce::jmax(0, firstChannel));
        if (stereo) {
            setup.outputChannels.setBit(juce::jmax(0, firstChannel) + 1);
        }
        return devices_.setAudioDeviceSetup(setup, true);
    };

    juce::String result = open(true);
    if (result.isNotEmpty()) {
        result = open(false);
    }
    if (result.isNotEmpty()) {
        error = result;
        outputOn_ = false;
        outputName_.clear();
        return false;
    }

    outputName_ = deviceName;
    outputOn_ = true;
    const int block = bufferSize > 0 ? bufferSize : 256;
    renderBuffer_.setSize(8, juce::jmax(block * 4, 2048), false, false, true);
    renderCapacity_ = renderBuffer_.getNumSamples();
    midi_.ensureSize(4096);
    resumeCallback();
    return true;
}

void InstrumentHost::disableOutput() {
    const bool held = testNoteOn_;
    const int channel = testNoteChannel_;
    releaseTestNote();
    suspendCallback();
    if (held) {
        deliverNoteOff(channel);
    }
    juce::AudioDeviceManager::AudioDeviceSetup setup = devices_.getAudioDeviceSetup();
    setup.outputDeviceName.clear();
    setup.inputDeviceName.clear();
    devices_.setAudioDeviceSetup(setup, true);
    outputOn_ = false;
    outputName_.clear();
}

void InstrumentHost::suspendCallback() {
    if (!callbackAdded_) {
        return;
    }
    devices_.removeAudioCallback(this);
    callbackAdded_ = false;
}

void InstrumentHost::resumeCallback() {
    if (!outputOn_ || callbackAdded_) {
        return;
    }
    devices_.addAudioCallback(this);
    callbackAdded_ = true;
}

void InstrumentHost::preparePlugin(double sampleRate, int blockSize) {
    if (plugin_ == nullptr) {
        return;
    }
    if (prepared_) {
        plugin_->releaseResources();
    }
    plugin_->prepareToPlay(sampleRate, blockSize);
    prepared_ = true;
}

void InstrumentHost::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    if (device == nullptr) {
        return;
    }
    const int block = juce::jmax(1, device->getCurrentBufferSizeSamples());
    const int outs = juce::jmax(2, device->getActiveOutputChannels().countNumberOfSetBits());
    const int pluginOuts = plugin_ != nullptr ? juce::jmax(2, plugin_->getTotalNumOutputChannels()) : outs;
    renderBuffer_.setSize(juce::jmax(outs, pluginOuts), juce::jmax(block * 4, 2048), false, false, true);
    renderCapacity_ = renderBuffer_.getNumSamples();
    midi_.ensureSize(4096);
    preparePlugin(device->getCurrentSampleRate(), block);
}

void InstrumentHost::audioDeviceStopped() {}

void InstrumentHost::audioDeviceIOCallbackWithContext(const float* const*,
                                                       int,
                                                       float* const* outputChannelData,
                                                       int numOutputChannels,
                                                       int numSamples,
                                                       const juce::AudioIODeviceCallbackContext&) {
    for (int channel = 0; channel < numOutputChannels; ++channel) {
        if (outputChannelData != nullptr && outputChannelData[channel] != nullptr) {
            juce::FloatVectorOperations::clear(outputChannelData[channel], numSamples);
        }
    }
    if (plugin_ == nullptr || !prepared_ || outputChannelData == nullptr || numSamples <= 0) {
        return;
    }
    if (numSamples > renderCapacity_) {
        return;
    }
    render(outputChannelData, numOutputChannels, numSamples);
}

void InstrumentHost::render(float* const* output, int numOutputChannels, int numSamples) {
    midi_.clear();
    talkbox::MidiEvent pending[128];
    for (;;) {
        const std::size_t count = queue_.pop(pending, 128);
        for (std::size_t index = 0; index < count; ++index) {
            const juce::MidiMessage message = messageFor(pending[index]);
            if (message.getRawDataSize() > 0) {
                midi_.addEvent(message, 0);
            }
        }
        if (count < 128) {
            break;
        }
    }

    const int pluginOuts = juce::jmax(1, plugin_->getTotalNumOutputChannels());
    if (pluginOuts > renderBuffer_.getNumChannels()) {
        return;
    }
    auto channelPointers = renderBuffer_.getArrayOfWritePointers();
    juce::AudioBuffer<float> buffer(channelPointers, pluginOuts, numSamples);
    buffer.clear();
    plugin_->processBlock(buffer, midi_);
    const float gain = outputGain_.load();
    float peak = 0.0f;
    bool clipped = false;
    for (int channel = 0; channel < numOutputChannels; ++channel) {
        if (output[channel] == nullptr) {
            continue;
        }
        const int source = juce::jmin(channel, pluginOuts - 1);
        juce::FloatVectorOperations::copyWithMultiply(output[channel], buffer.getReadPointer(source), gain, numSamples);
        const float* samples = output[channel];
        for (int index = 0; index < numSamples; ++index) {
            const float amplitude = std::abs(samples[index]);
            peak = juce::jmax(peak, amplitude);
            if (amplitude >= 0.999f) {
                clipped = true;
            }
        }
    }
    publishOutputLevel(peak, clipped);
}

void InstrumentHost::setOutputGain(float gain) { outputGain_.store(juce::jlimit(0.0f, 1.0f, gain)); }

float InstrumentHost::takeOutputPeak() { return outputPeak_.exchange(0.0f); }

void InstrumentHost::playTestNote(int channel) {
    if (plugin_ == nullptr || !outputOn_) {
        return;
    }
    releaseTestNote();
    testNoteChannel_ = juce::jlimit(1, 16, channel);
    if (queue_.push(talkbox::MidiEvent::noteOn(testNoteChannel_, 60, 96))) {
        testNoteOn_ = true;
        testNoteOffAt_ = juce::Time::getMillisecondCounter() + 400;
    }
}

void InstrumentHost::serviceTestNote() {
    if (!testNoteOn_) {
        return;
    }
    const auto now = juce::Time::getMillisecondCounter();
    if (static_cast<juce::int32>(now - testNoteOffAt_) < 0) {
        return;
    }
    releaseTestNote();
}

void InstrumentHost::releaseTestNote() {
    if (!testNoteOn_) {
        return;
    }
    queue_.push(talkbox::MidiEvent::noteOff(testNoteChannel_, 60, 0));
    testNoteOn_ = false;
}

void InstrumentHost::deliverNoteOff(int channel) {
    if (plugin_ == nullptr || !prepared_ || callbackAdded_) {
        return;
    }
    juce::MidiBuffer notes;
    notes.addEvent(messageFor(talkbox::MidiEvent::noteOff(juce::jlimit(1, 16, channel), 60, 0)), 0);
    const int channels = juce::jmax(2, plugin_->getTotalNumOutputChannels());
    juce::AudioBuffer<float> scratch(channels, 64);
    scratch.clear();
    plugin_->processBlock(scratch, notes);
}

void InstrumentHost::publishOutputLevel(float peak, bool clipped) {
    float previous = outputPeak_.load();
    while (peak > previous && !outputPeak_.compare_exchange_weak(previous, peak)) {
    }
    if (clipped) {
        outputClipped_.store(true);
    }
}

void InstrumentHost::paint(juce::Graphics&) {}

void InstrumentHost::resized() {
    editorNote_.setBounds(getLocalBounds().reduced(4, 2));
    updateEditorChrome();
}

}  // namespace talkbox::ui
