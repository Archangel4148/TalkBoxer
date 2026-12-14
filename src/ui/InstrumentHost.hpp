#pragma once

#include "talkbox/InstrumentQueue.hpp"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace talkbox::ui {

struct PluginChoice {
    juce::String name;
    juce::PluginDescription description;
    bool described = false;
};

struct OutputChoices {
    juce::StringArray devices;
    juce::Array<double> sampleRates;
    juce::Array<int> bufferSizes;
    int outputChannels = 2;
};

// VST3 instrument and the audio device that feeds the talkbox driver.
//
// Scanning runs on a background thread. Loading, unloading, and device
// changes run on the UI thread, with the audio callback removed around the
// swap. The callback only pops the instrument queue and renders. It does not
// call MidiSession, and it does not load a plugin.
//
// The plugin editor is its own window. A plugin window paints above whatever
// window it is parented to, so it is not placed inside this card. Closing
// that window destroys the editor and leaves the instrument playing.
// Show editor opens it again.
//
// Nothing is opened in the constructor. Audio stays silent until enableOutput().
class InstrumentHost : public juce::Component,
                       private juce::Thread,
                       private juce::AudioIODeviceCallback {
public:
    explicit InstrumentHost(InstrumentQueue& queue);
    ~InstrumentHost() override;

    static juce::StringArray defaultFolders();

    void scan(const juce::StringArray& folders);
    bool scanning() const { return scanning_.load(); }
    const std::vector<PluginChoice>& plugins() const { return plugins_; }

    bool load(const PluginChoice& choice, juce::String& error);
    void unload();
    bool loaded() const { return plugin_ != nullptr; }
    juce::String loadedName() const { return loadedName_; }
    juce::String loadedPath() const { return loadedPath_; }
    // True when this plugin can show an editor or a parameter list, including
    // after that window has been closed.
    bool hasEditor() const { return editorAvailable_; }
    // False when the window built a parameter list because the plugin has no editor.
    bool hasCustomEditor() const { return customEditor_; }
    bool editorOpen() const { return editorWindow_ != nullptr; }
    void toggleEditor();
    void raiseEditor();

    juce::MemoryBlock state() const;
    void restoreState(const juce::MemoryBlock& block);

    // `probe` opens the named device long enough to read its rates and channels,
    // then closes it. Leave it false when only the device names are needed.
    OutputChoices outputChoices(const juce::String& deviceName, bool probe);
    bool enableOutput(const juce::String& deviceName, double sampleRate, int bufferSize, int firstChannel, juce::String& error);
    void disableOutput();
    bool outputEnabled() const { return outputOn_; }
    juce::String outputDeviceName() const { return outputName_; }
    void setOutputGain(float gain);
    float takeOutputPeak();
    bool outputClipped() const { return outputClipped_.load(); }
    void clearOutputClip() { outputClipped_.store(false); }
    void playTestNote(int channel);
    void serviceTestNote();

    std::function<void()> onScanFinished;
    std::function<void()> onEditorChanged;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void run() override;
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                           int numInputChannels,
                                           float* const* outputChannelData,
                                           int numOutputChannels,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    void publishScan(std::vector<PluginChoice> found);
    bool instantiate(const juce::PluginDescription& description, juce::String& error);
    void destroyPlugin();
    void createEditor();
    void openEditorWindow();
    void dismissEditor();
    void releaseEditorView();
    void showEditor();
    void updateEditorChrome();
    void preparePlugin(double sampleRate, int blockSize);
    void suspendCallback();
    void resumeCallback();
    void render(float* const* output, int numOutputChannels, int numSamples);
    void releaseTestNote();
    void deliverNoteOff(int channel);
    void publishOutputLevel(float peak, bool clipped);

    InstrumentQueue& queue_;
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
    std::atomic<bool> scanning_{false};
    juce::StringArray scanFolders_;
    std::vector<PluginChoice> plugins_;

    juce::AudioPluginFormatManager formats_;
    juce::AudioDeviceManager devices_;
    std::unique_ptr<juce::AudioPluginInstance> plugin_;
    std::unique_ptr<juce::AudioProcessorEditor> editor_;
    std::unique_ptr<juce::DocumentWindow> editorWindow_;
    juce::Label editorNote_;
    bool customEditor_ = false;
    bool editorAvailable_ = false;
    bool editorClosing_ = false;
    bool editorPositionSaved_ = false;
    juce::Point<int> editorPosition_;
    juce::String loadedName_;
    juce::String loadedPath_;
    bool prepared_ = false;
    bool callbackAdded_ = false;
    bool outputOn_ = false;
    juce::String outputName_;

    juce::AudioBuffer<float> renderBuffer_;
    juce::MidiBuffer midi_;
    int renderCapacity_ = 0;
    std::atomic<float> outputGain_{1.0f};
    std::atomic<float> outputPeak_{0.0f};
    std::atomic<bool> outputClipped_{false};
    bool testNoteOn_ = false;
    int testNoteChannel_ = 1;
    juce::uint32 testNoteOffAt_ = 0;
};

}  // namespace talkbox::ui
