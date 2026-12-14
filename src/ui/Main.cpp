#include "AppIcon.hpp"
#include "MainComponent.hpp"

#include <juce_gui_basics/juce_gui_basics.h>

namespace {

class TalkboxWindow : public juce::DocumentWindow {
public:
    // No native title bar and no system caption buttons. Those draw a light
    // strip on Windows. The content header is the caption instead.
    TalkboxWindow() : juce::DocumentWindow("TalkBoxer", juce::Colour(0xff101114), 0) {
        setUsingNativeTitleBar(false);
        setTitleBarHeight(0);
        setDropShadowEnabled(true);
        setContentOwned(new talkbox::ui::MainComponent(), true);
        setResizable(true, false);
        if (auto* limits = getConstrainer()) {
            limits->setMinimumSize(960, 700);
            limits->setMaximumSize(1800, 1400);
        }
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
        talkbox::ui::applyAppIcon(*this);
    }

    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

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

        if (auto* content = getContentComponent()) {
            if (auto* main = dynamic_cast<talkbox::ui::MainComponent*>(content)) {
                if (main->wantsWindowDrag(content->getLocalPoint(this, point))) {
                    return juce::Component::WindowControlKind::caption;
                }
            }
        }
        return juce::Component::WindowControlKind::client;
    }
};

class TalkboxApplication : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "TalkBoxer"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String&) override { window_ = std::make_unique<TalkboxWindow>(); }

    void shutdown() override { window_ = nullptr; }

private:
    std::unique_ptr<TalkboxWindow> window_;
};

}  // namespace

START_JUCE_APPLICATION(TalkboxApplication)
