// Migrations (Life Pass Filter) — editor. "Observatory" look; accessibility first:
// themes, colour-blind safe palettes, readable fonts, UI size, full keyboard control,
// screen-reader titles and descriptions, plain-language hints.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/Descriptions.h"

namespace migrui
{
class Content;

//==============================================================================
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit LookAndFeel (Settings& s) : settings (s) { refresh(); }
    void refresh();
    const Theme& theme() const { return t; }
    Settings& settings;

    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override        { return settings.body (14.0f); }
    juce::Font getLabelFont (juce::Label&) override                { return settings.body (14.0f); }
    juce::Font getPopupMenuFont() override                         { return settings.body (15.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return settings.body (13.5f, true); }

private:
    Theme t;
};

// Shared by every control: processor, settings, and where hints go.
struct Ctx
{
    MigrationsProcessor& proc;
    Settings& settings;
    LookAndFeel& lnf;
    std::function<void (const juce::String&)> hint;
    int selected = -1;                       // -1 = all sources (formation), 0..15 = one source
    std::function<void (int)> select;        // changes the selection everywhere
};

// Colours of the 16 sources: two lightness bands, and every source also shows its number.
juce::Colour sourceColour (int i, const Theme&);

//==============================================================================
// Reports hover and keyboard focus so the hint bar follows both.
template <class Base>
class Hinted : public Base
{
public:
    using Base::Base;
    std::function<void()> onHint;
    void focusGained (juce::Component::FocusChangeType c) override { Base::focusGained (c); if (onHint) onHint(); }
    void mouseEnter (const juce::MouseEvent& e) override           { Base::mouseEnter (e); if (onHint) onHint(); }
};

// Keyboard: arrows = 1 % (Shift = 0.2 %), Page Up/Down = 10 %, Home/End = min/max, Delete = default.
class ParamSlider : public Hinted<juce::Slider>
{
public:
    double defaultValue = 0.0;
    bool keyPressed (const juce::KeyPress&) override;
};

class SliderRow : public juce::Component, private juce::Timer
{
public:
    SliderRow (Ctx&, const juce::String& paramID, const juce::String& label = {});
    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void refreshText();
    ParamSlider slider;
private:
    Ctx& ctx;
    juce::String id;
    int modIndex = 0;          // the modulation destination this slider is, if any
    float modShown = 0.0f;
    void timerCallback() override;
    juce::Label name, value;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class ToggleRow : public juce::Component
{
public:
    ToggleRow (Ctx&, const juce::String& paramID, const juce::String& label = {});
    void resized() override { button.setBounds (getLocalBounds()); }
    Hinted<juce::ToggleButton> button;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class ChoiceRow : public juce::Component
{
public:
    ChoiceRow (Ctx&, const juce::String& paramID, const juce::String& label = {}, int labelWidth = 118);
    void resized() override;
    Hinted<juce::ComboBox> box;
private:
    juce::Label name;
    int labelW;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

// One source in the swarm: its colour, its share of the agents and its swarm level.
class PerSourceRow : public juce::Component
{
public:
    PerSourceRow (Ctx&, int source);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    Ctx& ctx;
    int src;
    juce::Label name, shareV, levelV;
    ParamSlider share, level;
    juce::RangedAudioParameter* shareP = nullptr, * levelP = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> shareA, levelA;
    void refresh();
};

// The Mod tab: 16 LFOs (tiles with a live trace, the selected one edited below) and a matrix
// of 16 slots: LFO -> destination -> amount (and the phase spread for "all sources").
class ModPanel : public juce::Component, private juce::Timer
{
public:
    explicit ModPanel (Ctx&);
    ~ModPanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    Ctx& ctx;
    int selected = 0;
    std::array<std::array<float, 96>, 16> trace {};
    int traceW = 0;
    std::unique_ptr<juce::Component> lfoStackHolder;
    juce::OwnedArray<juce::Component> lfoOwned;
    juce::OwnedArray<juce::Component> slots;
    juce::Rectangle<int> tilesArea, editorArea, matrixArea;
    int lfoKey = -1;
    juce::Rectangle<int> tile (int k) const;
    void rebuildEditor();
    void timerCallback() override;
};

// A row of buttons for a choice parameter (path modes).
class Segmented : public juce::Component
{
public:
    Segmented (Ctx&, const juce::String& paramID, const juce::String& groupTitle);
    void resized() override;
private:
    Ctx& ctx;
    juce::OwnedArray<Hinted<juce::TextButton>> buttons;
    std::unique_ptr<juce::ParameterAttachment> att;
    void update (float v);
};

// Vertical stack of rows with section headings.
class Stack : public juce::Component
{
public:
    explicit Stack (Ctx& c) : ctx (c) {}
    void heading (const juce::String& text, juce::Component* right = nullptr);
    void add (juce::Component& c, int height);
    void gap (int h);
    void clear();
    int totalHeight() const;
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    Ctx& ctx;
    struct Item { juce::Component* c = nullptr; int h = 0; juce::String head; juce::Component* right = nullptr; };
    std::vector<Item> items;
};

//==============================================================================
class SceneView : public juce::Component, private juce::Timer
{
public:
    SceneView (Ctx&, bool swarmView);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;
    float range = 20.0f;   // metres from the centre to the outer ring
    float effRange = 20.0f; // the range drawn (the swarm view zooms out to show a whole stadium)

    enum class View { Top, ThreeD, Front, Side };
    View view = View::Top;
    float camYaw = -0.49f, camPitch = 0.49f;       // 3D camera (radians)

    // gesture recording: armed with the Record button (or R), then hold the mouse and move
    bool recordArmed = false;
    std::function<void (int slot, const migr::Gesture&)> onGesture;
    std::function<void()> onRecordStateChanged;
    bool isCapturing() const { return capturing || waitingForPlay; }
    static int gestureSlot (const Ctx&);
private:
    Ctx& ctx;
    bool swarm;
    // 3D / front / side
    bool orbiting = false;
    juce::Point<float> orbitStart;
    float yaw0 = 0, pitch0 = 0, dragZ0 = 0, dragDepth0 = 0, dragX0 = 0, dragY0 = 0, dragParam0 = 0;
    void viewAngles (float& yaw, float& pitch) const;
    float viewScale() const;
    juce::Point<float> viewCentre() const;
    juce::Point<float> proj (float x, float y, float z) const;
    bool screenToPlane (juce::Point<float>, float z0, float& x, float& y) const;
    void screenToVertical (juce::Point<float>, float depth, float& x, float& y, float& z) const;
    void setWorld (float x, float y, float z);
    void mouseDown3 (const juce::MouseEvent&);
    void mouseDrag3 (const juce::MouseEvent&);
    void paint3 (juce::Graphics&);
    void drawGesture (juce::Graphics&, int slot, juce::Colour);
    void drawRecordBanner (juce::Graphics&);
    // capture
    bool capturing = false, waitingForPlay = false;
    std::vector<migr::GesturePoint> cap;
    double capT0 = 0, capPpq0 = 0, capSec0 = 0, capBpm = 120;
    bool capSong = false;
    int capSlot = 0;
    float capZ = 0;
    juce::Point<float> capMouse;
    void captureStart();
    void captureAdd();
    void captureFinish (bool keep);
    bool mouseToWorld (juce::Point<float>, float z, float& x, float& y) const;
    float targetZ() const;
    int dragPoint = -1, dragSource = -1;
    bool dragging = false, heightDrag = false;
    float dragStartEl = 0.0f, dragStartAngle = 0.0f, dragStartOffset = 0.0f;
    int frame = 0;
    int sourceAt (juce::Point<float>) const;
    bool follows (int i) const;
    juce::String target (const char* field) const;   // parameter the scene edits for the selection
    bool drawnEditable() const;
    juce::Point<float> toScreen (float x, float y) const;
    juce::Point<float> toWorld (juce::Point<float>) const;
    juce::Rectangle<float> plot() const;
    void setFromScreen (juce::Point<float>);
    int pointAt (juce::Point<float>) const;
    float p (const char* id) const;
    void set (const char* id, float v);
    void set (const juce::String& id, float v);
    float p (const juce::String& id) const;
    void gesture (bool start);
    void updateDescription();
    void timerCallback() override;
};

class ElevationView : public juce::Component, private juce::Timer
{
public:
    explicit ElevationView (Ctx&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
private:
    Ctx& ctx;
    void setFrom (juce::Point<float>);
    juce::String paramId() const;
    void timerCallback() override { repaint(); }
};

// ALL + the 16 sources: number, colour, input, playing / silent / muted.
class SourceStrip : public juce::Component, private juce::Timer
{
public:
    explicit SourceStrip (Ctx&);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    Ctx& ctx;
    juce::OwnedArray<Hinted<juce::TextButton>> buttons;   // 0 = ALL
    juce::TextButton inputs { "Inputs..." };
    juce::Label count;
    void timerCallback() override;
};

class Meters : public juce::Component, private juce::Timer
{
public:
    explicit Meters (Ctx&);
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
private:
    Ctx& ctx;
    std::array<float, Spatial::maxChannels> level {};
    void timerCallback() override;
};

class LayoutView : public juce::Component, private juce::Timer
{
public:
    explicit LayoutView (Ctx&);
    void paint (juce::Graphics&) override;
private:
    Ctx& ctx;
    const Spatial::Layout* shown = nullptr;
    void timerCallback() override;
};

class SpeakerTable : public juce::Component, private juce::TableListBoxModel, private juce::Timer
{
public:
    explicit SpeakerTable (Ctx&);
    void resized() override { table.setBounds (getLocalBounds()); }
private:
    Ctx& ctx;
    juce::TableListBox table;
    struct Row { int ch; juce::String name; float az, el, dist, trim; bool lfe; };
    std::vector<Row> rows;
    const Spatial::Layout* shown = nullptr;
    int getNumRows() override { return (int) rows.size(); }
    void paintRowBackground (juce::Graphics&, int, int, int, bool) override;
    void paintCell (juce::Graphics&, int, int, int, int, bool) override;
    juce::String getCellTooltip (int, int) override { return {}; }
    void timerCallback() override;
};

//==============================================================================
class Overlay : public juce::Component
{
public:
    Overlay (Ctx&, const juce::String& title);
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;
protected:
    Ctx& ctx;
    juce::Rectangle<int> body;
    juce::TextButton close { "Close" };
    juce::String title;
};

// Your own speakers: an editable table, ring / dome helpers, a 3D preview you can drag in,
// a check of the layout, and (hidden by default) manual delay and gain per speaker.
class SpeakerEditor : public Overlay, private juce::TableListBoxModel
{
public:
    explicit SpeakerEditor (Ctx&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    std::vector<Spatial::Speaker> sp;
    juce::TableListBox table;
    juce::TextButton add { "+ Add speaker" }, ring { "+ Ring..." }, dome { "+ Dome..." }, startFrom { "Start from..." },
                     importB { "Import..." }, exportB { "Export..." }, apply { "Apply to output" }, revert { "Revert" };
    juce::ToggleButton manual { "Manual delay and gain per speaker" };
    juce::Label nameLabel, check;
    juce::TextEditor name;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> previewArea;
    int dragSpeaker = -1;
    float dragAz0 = 0, dragEl0 = 0;
    bool previewShift = false;

    void load();
    void changed();
    void addRing (int n, float el);
    void setManual (bool);
    int nextChannel() const;
    juce::Point<float> previewPoint (const Spatial::Speaker&) const;
    int getNumRows() override { return (int) sp.size(); }
    void paintRowBackground (juce::Graphics&, int, int, int, bool) override;
    void paintCell (juce::Graphics&, int, int, int, int, bool) override {}
    juce::Component* refreshComponentForCell (int row, int col, bool, juce::Component*) override;
    void updateColumns();
};

class DisplayPanel : public Overlay
{
public:
    explicit DisplayPanel (Ctx&);
    void resized() override;
private:
    juce::Label lTheme, lPalette, lFont, lSize;
    juce::ComboBox theme, palette, font, size;
    juce::ToggleButton styled { "Styled headings (Space Grotesk)" }, motion { "Reduced motion" },
                       hints { "Hints bar" }, help { "Show quick start when the window opens" };
    void apply();
};

class HelpPanel : public Overlay
{
public:
    explicit HelpPanel (Ctx&);
    void paint (juce::Graphics&) override;
};

//==============================================================================
class Content : public juce::Component, private juce::Timer, private Settings::Listener
{
public:
    Content (MigrationsProcessor&, Settings&, LookAndFeel&);
    ~Content() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void showTab (int);
    void openHelp();
    void openDisplay();
    void openSpeakerEditor();
    void setTopView (bool top) { setSceneView (top ? SceneView::View::Top : SceneView::View::ThreeD, false); }
    SceneView* sceneView() { return scene.get(); }
    void selectSourcePublic (int i) { selectSource (i); }
    void closePanels();
    void hint (const juce::String&);
private:
    MigrationsProcessor& proc;
    Settings& settings;
    LookAndFeel& lnf;
    Ctx ctx;
    int tab = 0;
    juce::String hintText;
    int lastNan = 0;
    double nanShownUntil = 0.0;

    // header
    juce::OwnedArray<Hinted<juce::TextButton>> tabs;
    std::unique_ptr<ModPanel> modPanel;
    juce::TextButton presets { "Presets" }, abA { "A" }, abB { "B" }, display { "Display" }, helpButton { "Help" };
    juce::Label outChip, safeChip;
    // footer
    std::unique_ptr<Meters> meters;
    juce::Label stats;
    juce::TextButton panicButton { "PANIC" };

    // scene tab
    std::unique_ptr<SceneView> scene, swarmScene;
    std::unique_ptr<ElevationView> elevation;
    std::unique_ptr<Segmented> formationSeg;
    std::unique_ptr<SourceStrip> strip;
    juce::Viewport sceneViewport, swarmViewport;
    juce::OwnedArray<juce::Component> sceneOwned;
    void rebuildSceneRight();
    void selectSource (int);
    bool drawnPathInUse() const;
    juce::TextButton clearPath { "Clear drawn path" };
    juce::OwnedArray<Hinted<juce::TextButton>> viewButtons;     // Top / 3D / Front / Side
    void setSceneView (SceneView::View, bool byUser);
    const Spatial::Layout* viewLayoutSeen = nullptr;
    juce::TextButton recordBtn { "Record gesture" }, clearGesture { "Clear" };
    juce::Label recordHint;
    int64_t scenePanelKey = -1;
    int64_t computeScenePanelKey() const;
    void updateRecordButton();
    juce::ComboBox viewRange;
    juce::Label viewRangeLabel;
    std::unique_ptr<ToggleRow> syncT, reverseT, loopT;
    std::unique_ptr<ChoiceRow> syncDiv;
    std::unique_ptr<Stack> sceneRight;
    juce::ComboBox roomPreset;
    std::unique_ptr<ToggleRow> dopplerT, airT;

    // swarm tab
    std::unique_ptr<Stack> swarmRight;
    juce::OwnedArray<Hinted<juce::TextButton>> behaviours;
    std::unique_ptr<ToggleRow> swarmOnT, agentDopT, leadOnT;
    std::unique_ptr<ChoiceRow> sourceC, layoutC, listenerC, modeC;
    juce::OwnedArray<juce::Component> swarmOwned;
    juce::Label perSourceCaption, noSourceNote;
    int64_t swarmPanelKey = -1;
    int64_t computeSwarmPanelKey() const;
    void rebuildSwarmRight();

    // output tab
    std::unique_ptr<Stack> outLeft, outRight;
    std::unique_ptr<ChoiceRow> formatC;
    std::unique_ptr<ToggleRow> frontT, lfeT;
    juce::TextButton loadLayout { "Load layout..." }, saveLayout { "Save layout..." }, editSpeakers { "Edit speakers..." };
    juce::Label channelOrder, trackTip, status;
    std::unique_ptr<LayoutView> layoutView;
    std::unique_ptr<SpeakerTable> speakerTable;
    juce::ToggleButton nanGuard { "NaN / Inf guard (always on)" };
    std::unique_ptr<ToggleRow> softT, dcT, thinT, muteT, fadeT;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::OwnedArray<juce::Component> owned;          // rows owned here, placed in stacks
    std::unique_ptr<Overlay> overlay;

    SliderRow& row (const juce::String& id, const juce::String& label = {});
    void timerCallback() override;
    void displaySettingsChanged() override;
    void showPresetMenu();
    void updateVisibility();
    juce::Rectangle<int> header, footer, hintBar, main;
};

//==============================================================================
class MigrationsEditor : public juce::AudioProcessorEditor, private Settings::Listener
{
public:
    explicit MigrationsEditor (MigrationsProcessor&);
    ~MigrationsEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (lnf.theme().bg); }
    void showTab (int i) { content.showTab (i); }
    Content& getContent() { return content; }
    void closePanels() { content.closePanels(); }
private:
    juce::SharedResourcePointer<Settings> settings;
    LookAndFeel lnf;
    Content content;
    void displaySettingsChanged() override;
    void applyScale();
};

} // namespace migrui
