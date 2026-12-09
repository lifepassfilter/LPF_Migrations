#include "PluginEditor.h"
#include <set>

namespace migrui
{
using namespace juce;

static constexpr int kW = 1280, kH = 800;
static constexpr int kRowH = 26;

//==============================================================================
// LookAndFeel
void LookAndFeel::refresh()
{
    t = settings.makeTheme();
    setColour (Label::textColourId, t.text);
    setColour (ComboBox::backgroundColourId, t.panel2);
    setColour (ComboBox::textColourId, t.text);
    setColour (ComboBox::outlineColourId, t.line);
    setColour (ComboBox::arrowColourId, t.dim);
    setColour (ComboBox::focusedOutlineColourId, t.focus);
    setColour (PopupMenu::backgroundColourId, t.panel2);
    setColour (PopupMenu::textColourId, t.text);
    setColour (PopupMenu::headerTextColourId, t.dim);
    setColour (PopupMenu::highlightedBackgroundColourId, t.space.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, t.text);
    setColour (TextButton::textColourOffId, t.text);
    setColour (TextButton::textColourOnId, t.light ? Colours::white : t.bg);
    setColour (ToggleButton::textColourId, t.text);
    setColour (TableListBox::backgroundColourId, t.panel);
    setColour (TableListBox::outlineColourId, t.line);
    setColour (TableHeaderComponent::backgroundColourId, t.panel2);
    setColour (TableHeaderComponent::textColourId, t.dim);
    setColour (TableHeaderComponent::outlineColourId, t.line);
    setColour (ScrollBar::thumbColourId, t.line);
    setColour (TooltipWindow::backgroundColourId, t.panel2);
    setColour (TooltipWindow::textColourId, t.text);
}

static void focusRing (Graphics& g, const Component& c, const Theme& t)
{
    if (c.hasKeyboardFocus (false))
    {
        g.setColour (t.focus);
        g.drawRoundedRectangle (c.getLocalBounds().toFloat().reduced (1.0f), 4.0f, 2.0f);
    }
}

void LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    Slider::SliderStyle, Slider& s)
{
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float cy = r.getCentreY();
    auto track = Rectangle<float> (r.getX(), cy - 2.0f, r.getWidth(), 4.0f);
    g.setColour (t.line);
    g.fillRoundedRectangle (track, 2.0f);
    // bipolar ranges fill from the centre
    const float zeroPos = (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
                        ? (float) s.getPositionOfValue (0.0) : r.getX();
    g.setColour (s.isEnabled() ? t.space : t.dim);
    g.fillRoundedRectangle (Rectangle<float> (jmin (zeroPos, pos), cy - 2.0f, std::abs (pos - zeroPos), 4.0f), 2.0f);
    // thumb: a square, so the value never depends on colour alone
    g.setColour (t.text);
    g.fillRoundedRectangle (Rectangle<float> (pos - 6.0f, cy - 8.0f, 12.0f, 16.0f), 2.0f);
    if (s.hasKeyboardFocus (false))
    {
        g.setColour (t.focus);
        g.drawRoundedRectangle (Rectangle<float> (pos - 9.0f, cy - 11.0f, 18.0f, 22.0f), 3.0f, 2.0f);
    }
}

void LookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = Rectangle<float> (r.getX() + 2.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f);
    g.setColour (b.isEnabled() ? t.text : t.dim);
    g.drawRoundedRectangle (box, 2.0f, 1.5f);
    if (b.getToggleState())
    {
        g.setColour (b.isEnabled() ? t.motion : t.dim);
        g.fillRoundedRectangle (box.reduced (3.5f), 1.5f);
    }
    g.setColour (b.isEnabled() ? (over ? t.focus : t.text) : t.dim);
    g.setFont (settings.body (13.5f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (26.0f), Justification::centredLeft, true);
    if (b.hasKeyboardFocus (false)) { g.setColour (t.focus); g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 2.0f); }
}

void LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    const bool danger = b.getProperties().getWithDefault ("danger", false);
    Colour fill = on ? t.space : t.panel2;
    if (danger) fill = t.light ? Colour (0xffffe1dc) : Colour (0xff3a1414);
    if (over && ! on) fill = fill.brighter (0.08f);
    if (down) fill = fill.darker (0.1f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (danger ? Colour (0xffd0523f) : (on ? t.space : t.line));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    if (b.hasKeyboardFocus (false)) { g.setColour (t.focus); g.drawRoundedRectangle (r.reduced (1.5f), 4.0f, 2.0f); }
}

void LookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const bool danger = b.getProperties().getWithDefault ("danger", false);
    g.setColour (danger ? (t.light ? Colour (0xff8a1c10) : Colour (0xffffb4a8))
                        : (b.getToggleState() ? (t.light ? Colours::white : t.bg) : t.text));
    g.setFont (settings.body (13.5f, true));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), Justification::centred, true);
}

void LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& c)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (t.panel2);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (c.hasKeyboardFocus (true) ? t.focus : t.line);
    g.drawRoundedRectangle (r, 5.0f, c.hasKeyboardFocus (true) ? 2.0f : 1.0f);
    Path p;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    p.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (t.dim);
    g.fillPath (p);
}

void LookAndFeel::positionComboBoxText (ComboBox& c, Label& l)
{
    l.setBounds (8, 0, c.getWidth() - 30, c.getHeight());
    l.setFont (settings.body (14.0f));
}

void LookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (t.panel2);
    g.setColour (t.line);
    g.drawRect (0, 0, w, h);
}

//==============================================================================
// Rows
bool ParamSlider::keyPressed (const KeyPress& k)
{
    const auto kc = k.getKeyCode();
    const bool fine = k.getModifiers().isShiftDown();
    double d = 0.0;
    if (kc == KeyPress::rightKey || kc == KeyPress::upKey)       d = fine ? 0.002 : 0.01;
    else if (kc == KeyPress::leftKey || kc == KeyPress::downKey) d = fine ? -0.002 : -0.01;
    else if (kc == KeyPress::pageUpKey)   d = 0.1;
    else if (kc == KeyPress::pageDownKey) d = -0.1;
    else if (kc == KeyPress::homeKey) { setValue (getMinimum(), sendNotificationSync); return true; }
    else if (kc == KeyPress::endKey)  { setValue (getMaximum(), sendNotificationSync); return true; }
    else if (kc == KeyPress::deleteKey || kc == KeyPress::backspaceKey) { setValue (defaultValue, sendNotificationSync); return true; }
    else return false;
    const double pos = jlimit (0.0, 1.0, valueToProportionOfLength (getValue()) + d);
    double v = proportionOfLengthToValue (pos);
    if (std::abs (v - getValue()) < getInterval() && d != 0.0) v = getValue() + (d > 0 ? getInterval() : -getInterval());
    setValue (jlimit (getMinimum(), getMaximum(), v), sendNotificationSync);
    return true;
}

static RangedAudioParameter* paramOf (Ctx& c, const String& id) { return c.proc.apvts.getParameter (id); }

SliderRow::SliderRow (Ctx& c, const String& paramID, const String& label) : ctx (c), id (paramID)
{
    param = paramOf (c, paramID);
    name.setText (label.isNotEmpty() ? label : (param ? param->getName (40) : paramID), dontSendNotification);
    name.setFont (c.settings.body (13.5f));
    name.setInterceptsMouseClicks (false, false);
    value.setFont (c.settings.mono (12.5f));
    value.setJustificationType (Justification::centredRight);
    value.setInterceptsMouseClicks (false, false);
    slider.setSliderStyle (Slider::LinearHorizontal);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setWantsKeyboardFocus (true);
    slider.setTitle (name.getText());
    slider.setDescription (describe (paramID));
    slider.setHelpText (describe (paramID));
    slider.onHint = [this] { ctx.hint (name.getText() + ": " + describe (id)); };
    addAndMakeVisible (name);
    addAndMakeVisible (slider);
    addAndMakeVisible (value);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (c.proc.apvts, paramID, slider);
    if (param != nullptr)
    {
        slider.defaultValue = param->convertFrom0to1 (param->getDefaultValue());
        slider.setDoubleClickReturnValue (true, slider.defaultValue);
    }
    slider.onValueChange = [this] { refreshText(); };
    refreshText();
    for (int d = 1; d < migr::kModDests; ++d) if (migr::modDestParam (d) == paramID) { modIndex = d; break; }
    if (modIndex > 0) startTimerHz (20);
}

void SliderRow::timerCallback()
{
    const float v = ctx.proc.engine.viewModOffset[(size_t) modIndex].load();
    if (std::abs (v - modShown) > 1e-4f || (v == 0.0f) != (modShown == 0.0f)) { modShown = v; repaint(); }
}

// a modulated slider: a line from the set value to where the modulation takes it now
void SliderRow::paintOverChildren (Graphics& g)
{
    if (modIndex <= 0 || modShown == 0.0f || param == nullptr) return;
    const auto& r = slider.getRange();
    const double base = slider.getValue();
    const double now = jlimit (r.getStart(), r.getEnd(), base + (double) modShown);
    const float x0 = (float) slider.getX() + (float) slider.getPositionOfValue (base);
    const float x1 = (float) slider.getX() + (float) slider.getPositionOfValue (now);
    const float y = (float) slider.getBottom() - 4.0f;
    const Colour c (0xffffa24c);
    g.setColour (c.withAlpha (0.8f));
    g.drawLine (jmin (x0, x1), y, jmax (x0, x1), y, 2.0f);
    g.fillEllipse (Rectangle<float> (7, 7).withCentre ({ x1, y }));
}

void SliderRow::refreshText()
{
    if (param == nullptr) return;
    const auto t = param->getText (param->convertTo0to1 ((float) slider.getValue()), 24);
    value.setText (t, dontSendNotification);
    slider.setTextValueSuffix ({});
}

void SliderRow::resized()
{
    auto r = getLocalBounds();
    name.setBounds (r.removeFromLeft (124));
    value.setBounds (r.removeFromRight (78));
    slider.setBounds (r.reduced (4, 0));
}

void SliderRow::paint (Graphics&)
{
    const auto& t = ctx.lnf.theme();
    name.setColour (Label::textColourId, isEnabled() ? t.text : t.dim);
    value.setColour (Label::textColourId, t.text);
}

ToggleRow::ToggleRow (Ctx& c, const String& paramID, const String& label)
{
    auto* p = paramOf (c, paramID);
    button.setButtonText (label.isNotEmpty() ? label : (p ? p->getName (40) : paramID));
    button.setTitle (button.getButtonText());
    button.setDescription (describe (paramID));
    button.setWantsKeyboardFocus (true);
    const String text = button.getButtonText();
    button.onHint = [&c, text, paramID] { c.hint (text + ": " + describe (paramID)); };
    addAndMakeVisible (button);
    att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (c.proc.apvts, paramID, button);
}

ChoiceRow::ChoiceRow (Ctx& c, const String& paramID, const String& label, int lw) : labelW (lw)
{
    auto* p = paramOf (c, paramID);
    name.setText (label.isNotEmpty() ? label : (p ? p->getName (40) : paramID), dontSendNotification);
    name.setFont (c.settings.body (13.5f));
    box.setTitle (name.getText());
    box.setDescription (describe (paramID));
    box.setWantsKeyboardFocus (true);
    const String text = name.getText();
    box.onHint = [&c, text, paramID] { c.hint (text + ": " + describe (paramID)); };
    if (auto* ch = dynamic_cast<AudioParameterChoice*> (p))
    {
        // the output list gets section headings (item ids stay in parameter order)
        for (int i = 0; i < ch->choices.size(); ++i)
        {
            if (paramID == "output")
            {
                if (i == 0)  box.addSectionHeading ("Stereo and headphones");
                if (i == 2)  box.addSectionHeading ("Rings");
                if (i == 12) box.addSectionHeading ("Surround and Atmos beds");
                if (i == 17) box.addSectionHeading ("Domes and spheres");
                if (i == 20) box.addSectionHeading ("Ambisonics (AmbiX)");
                if (i == 27) box.addSectionHeading ("Your own speakers");
            }
            box.addItem (ch->choices[i], i + 1);
        }
    }
    if (labelW > 0) addAndMakeVisible (name);
    addAndMakeVisible (box);
    att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (c.proc.apvts, paramID, box);
}

void ChoiceRow::resized()
{
    auto r = getLocalBounds();
    if (labelW > 0) name.setBounds (r.removeFromLeft (labelW));
    box.setBounds (r.reduced (0, 1));
}

Segmented::Segmented (Ctx& c, const String& paramID, const String& groupTitle) : ctx (c)
{
    auto* p = dynamic_cast<AudioParameterChoice*> (paramOf (c, paramID));
    setTitle (groupTitle);
    setDescription (describe (paramID));
    if (p == nullptr) return;
    for (int i = 0; i < p->choices.size(); ++i)
    {
        auto* b = buttons.add (new Hinted<TextButton> (p->choices[i]));
        b->setClickingTogglesState (false);
        b->setRadioGroupId (4242);
        b->setTitle (groupTitle + ": " + p->choices[i]);
        b->setWantsKeyboardFocus (true);
        b->onHint = [this, paramID, t = p->choices[i]] { ctx.hint (t + " — " + describe (paramID)); };
        b->onClick = [this, i] { att->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    att = std::make_unique<ParameterAttachment> (*p, [this] (float v) { update (v); });
    att->sendInitialUpdate();
}

void Segmented::update (float v)
{
    const int i = roundToInt (v);
    for (int k = 0; k < buttons.size(); ++k) buttons[k]->setToggleState (k == i, dontSendNotification);
}

void Segmented::resized()
{
    auto r = getLocalBounds();
    const int w = buttons.isEmpty() ? 0 : r.getWidth() / buttons.size();
    for (auto* b : buttons) b->setBounds (r.removeFromLeft (w).reduced (2, 0));
}

void Stack::heading (const String& text, Component* right)
{
    items.push_back ({ nullptr, 30, text, right });
    if (right != nullptr) addAndMakeVisible (right);
}
void Stack::add (Component& c, int h) { items.push_back ({ &c, h, {}, nullptr }); addAndMakeVisible (c); }
void Stack::gap (int h) { items.push_back ({ nullptr, h, {}, nullptr }); }

void Stack::clear()
{
    for (auto& it : items)
    {
        if (it.c != nullptr) removeChildComponent (it.c);
        if (it.right != nullptr) removeChildComponent (it.right);
    }
    items.clear();
}

int Stack::totalHeight() const
{
    int h = 0;
    for (auto& it : items) h += it.h;
    return h + 8;
}

void Stack::resized()
{
    int y = 0;
    const int w = getWidth();
    for (auto& it : items)
    {
        if (it.c != nullptr) it.c->setBounds (16, y, w - 32, it.h);
        if (it.right != nullptr) it.right->setBounds (w - 16 - 190, y + 4, 190, it.h - 6);
        y += it.h;
    }
}

void Stack::paint (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    int y = 0;
    bool first = true;
    for (auto& it : items)
    {
        if (it.head.isNotEmpty())
        {
            if (! first) { g.setColour (t.line); g.drawHorizontalLine (y + 2, 0.0f, (float) getWidth()); }
            g.setColour (t.dim);
            g.setFont (ctx.settings.display (12.5f));
            g.drawText (it.head, 16, y + 6, getWidth() - 32, it.h - 8, Justification::centredLeft);
        }
        first = false;
        y += it.h;
    }
}

// Several toggles on one line.
class Flow : public Component
{
public:
    void add (Component& c) { items.push_back (&c); addAndMakeVisible (c); }
    void resized() override
    {
        auto r = getLocalBounds();
        const int w = items.empty() ? 0 : r.getWidth() / (int) items.size();
        for (auto* c : items) c->setBounds (r.removeFromLeft (w));
    }
private:
    std::vector<Component*> items;
};

//==============================================================================
// Sources: colours, and which parameter the scene edits for the current selection
Colour sourceColour (int i, const Theme& t)
{
    static const uint32 bright[8] = { 0xff5cc8ff, 0xffffa24c, 0xff8fe388, 0xffe38fd8, 0xfff2e05c, 0xff8c9bff, 0xffff7a7a, 0xff5ce6d2 };
    static const uint32 deep[8]   = { 0xff2f86b8, 0xffc0701f, 0xff4f9a49, 0xffa1569a, 0xffaa9a2c, 0xff5562c0, 0xffc04848, 0xff2f9e8e };
    i = jlimit (0, 15, i);
    Colour c (i < 8 ? bright[i] : deep[i - 8]);
    return t.light ? c.darker (0.45f) : c;
}

static String srcId (int i, const char* field) { return "s" + String (i + 1) + field; }

//==============================================================================
PerSourceRow::PerSourceRow (Ctx& c, int source) : ctx (c), src (source)
{
    auto* in = paramOf (c, srcId (src, "in"));
    name.setText (in ? in->getCurrentValueAsText() : String(), dontSendNotification);
    name.setFont (c.settings.body (13.0f));
    name.setInterceptsMouseClicks (false, false);
    name.setBorderSize ({ 0, 26, 0, 0 });
    for (auto* l : { &shareV, &levelV })
    {
        l->setFont (c.settings.mono (12.0f));
        l->setJustificationType (Justification::centredRight);
        l->setInterceptsMouseClicks (false, false);
    }
    auto setup = [this, &c] (ParamSlider& sl, const String& id, const String& title, juce::RangedAudioParameter*& p,
                             std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>& a)
    {
        p = paramOf (c, id);
        sl.setSliderStyle (Slider::LinearHorizontal);
        sl.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        sl.setWantsKeyboardFocus (true);
        sl.setTitle (title);
        sl.setDescription (describe (id));
        sl.setHelpText (describe (id));
        sl.onHint = [this, id, title] { ctx.hint (title + ": " + describe (id)); };
        a = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (c.proc.apvts, id, sl);
        if (p != nullptr) { sl.defaultValue = p->convertFrom0to1 (p->getDefaultValue()); sl.setDoubleClickReturnValue (true, sl.defaultValue); }
        sl.onValueChange = [this] { refresh(); };
        addAndMakeVisible (sl);
    };
    setup (share, srcId (src, "swShare"), "Source " + String (src + 1) + " swarm share", shareP, shareA);
    setup (level, srcId (src, "swDb"), "Source " + String (src + 1) + " swarm level", levelP, levelA);
    for (auto* l : { &name, &shareV, &levelV }) addAndMakeVisible (l);
    refresh();
}

void PerSourceRow::refresh()
{
    if (shareP) shareV.setText (shareP->getText (shareP->convertTo0to1 ((float) share.getValue()), 12), dontSendNotification);
    if (levelP) levelV.setText (levelP->getText (levelP->convertTo0to1 ((float) level.getValue()), 12), dontSendNotification);
}

void PerSourceRow::resized()
{
    auto r = getLocalBounds();
    name.setBounds (r.removeFromLeft (96));
    const int half = r.getWidth() / 2;
    auto a = r.removeFromLeft (half), b = r;
    shareV.setBounds (a.removeFromRight (44)); share.setBounds (a.reduced (4, 0));
    levelV.setBounds (b.removeFromRight (66)); level.setBounds (b.reduced (4, 0));
}

void PerSourceRow::paint (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    for (auto* l : { &name, &shareV, &levelV }) l->setColour (Label::textColourId, t.text);
    const auto badge = Rectangle<float> (18, 18).withCentre ({ 10.0f, getHeight() * 0.5f });
    g.setColour (sourceColour (src, t));
    g.fillEllipse (badge);
    g.setColour (t.light ? Colours::white : t.bg);
    g.setFont (ctx.settings.mono (11.0f).boldened());
    g.drawText (String (src + 1), badge, Justification::centred);
}

static bool sourceFollows (Ctx& c, int i)
{
    auto& a = c.proc.apvts;
    return i >= 0 && a.getRawParameterValue (srcId (i, "follow"))->load() > 0.5f
        && (int) a.getRawParameterValue ("formation")->load() != migr::FormOff;
}

// field: "az", "el" or "dist". Empty when nothing fits (the formation around you has no azimuth).
static String targetParam (Ctx& c, const char* field)
{
    const String f (field);
    const bool around = (int) c.proc.apvts.getRawParameterValue ("formCentre")->load() == 0;
    const int s = c.selected;
    if (s < 0 || sourceFollows (c, s))
    {
        if (f == "az")   return s >= 0 ? srcId (s, "off") : (around ? String() : String ("az"));
        if (f == "dist") return (s >= 0 || around) ? String ("formRadius") : String ("dist");
        return (s >= 0 || around) ? String ("formHeight") : String ("el");
    }
    return srcId (s, f.toRawUTF8());
}

//==============================================================================
// Scene view (top)
SceneView::SceneView (Ctx& c, bool swarmView) : ctx (c), swarm (swarmView)
{
    setWantsKeyboardFocus (true);
    setTitle (swarmView ? "Swarm scene" : "Scene");
    setDescription (describe ("scene"));
    startTimerHz (30);
}

float SceneView::p (const char* id) const { return ctx.proc.apvts.getRawParameterValue (id)->load(); }
float SceneView::p (const String& id) const { return ctx.proc.apvts.getRawParameterValue (id)->load(); }

void SceneView::set (const char* id, float v) { set (String (id), v); }
void SceneView::set (const String& id, float v)
{
    if (id.isEmpty()) return;
    if (auto* prm = ctx.proc.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

String SceneView::target (const char* field) const { return targetParam (ctx, field); }
bool SceneView::follows (int i) const { return sourceFollows (ctx, i); }

bool SceneView::drawnEditable() const
{
    const int s = ctx.selected;
    if (s < 0) return (int) p ("formCentre") == 1 && (int) p ("pathMode") == migr::PathDrawn;
    return ! follows (s) && (int) p (srcId (s, "path")) == migr::PathDrawn;
}

void SceneView::gesture (bool start)
{
    for (auto* f : { "az", "el", "dist" })
    {
        const auto id = target (f);
        if (id.isEmpty()) continue;
        if (auto* prm = ctx.proc.apvts.getParameter (id)) { if (start) prm->beginChangeGesture(); else prm->endChangeGesture(); }
    }
}

Rectangle<float> SceneView::plot() const
{
    auto r = getLocalBounds().toFloat().reduced (14.0f);
    r.removeFromBottom (22.0f);
    const float s = jmin (r.getWidth(), r.getHeight());
    return r.withSizeKeepingCentre (s, s);
}

Point<float> SceneView::toScreen (float x, float y) const
{
    auto r = plot();
    const float rad = r.getWidth() * 0.5f;
    return { r.getCentreX() + x / effRange * rad, r.getCentreY() - y / effRange * rad };
}

Point<float> SceneView::toWorld (Point<float> s) const
{
    auto r = plot();
    const float rad = r.getWidth() * 0.5f;
    return { (s.x - r.getCentreX()) / rad * effRange, (r.getCentreY() - s.y) / rad * effRange };
}

int SceneView::gestureSlot (const Ctx& c) { return c.selected < 0 ? 0 : c.selected + 1; }

void SceneView::viewAngles (float& yaw, float& pitch) const
{
    switch (view)
    {
        case View::Top:    yaw = 0.0f; pitch = MathConstants<float>::halfPi; break;
        case View::ThreeD: yaw = camYaw; pitch = camPitch; break;
        case View::Front:  yaw = 0.0f; pitch = 0.0f; break;
        case View::Side:   yaw = -MathConstants<float>::halfPi; pitch = 0.0f; break;
    }
}

float SceneView::viewScale() const
{
    return plot().getWidth() * 0.5f / effRange * (view == View::ThreeD ? 1.0f : 0.95f);
}

Point<float> SceneView::viewCentre() const
{
    auto r = plot();
    auto c = r.getCentre();
    if (view == View::ThreeD) c.y += r.getHeight() * 0.1f;
    return c;
}

// Orthographic projection: the top view is the plan, 3D turns and tilts it, front and side are elevations.
Point<float> SceneView::proj (float x, float y, float z) const
{
    if (view == View::Top) return toScreen (x, y);
    float yaw, pitch;
    viewAngles (yaw, pitch);
    const float k = viewScale();
    const auto c = viewCentre();
    const float xp = x * std::cos (yaw) - y * std::sin (yaw), yp = x * std::sin (yaw) + y * std::cos (yaw);
    return { c.x + k * xp, c.y - k * (z * std::cos (pitch) + yp * std::sin (pitch)) };
}

// The point of the horizontal plane at height z0 under the mouse.
bool SceneView::screenToPlane (Point<float> s, float z0, float& x, float& y) const
{
    if (view == View::Top) { auto w = toWorld (s); x = w.x; y = w.y; return true; }
    float yaw, pitch;
    viewAngles (yaw, pitch);
    if (std::sin (pitch) < 0.15f) return false;
    const float k = viewScale();
    const auto c = viewCentre();
    const float xp = (s.x - c.x) / k, yv = (c.y - s.y) / k;
    const float yp = (yv - z0 * std::cos (pitch)) / std::sin (pitch);
    x = xp * std::cos (yaw) + yp * std::sin (yaw);
    y = -xp * std::sin (yaw) + yp * std::cos (yaw);
    return true;
}

// Front and side views: the point of the vertical plane at this depth under the mouse.
void SceneView::screenToVertical (Point<float> s, float depth, float& x, float& y, float& z) const
{
    float yaw, pitch;
    viewAngles (yaw, pitch);
    const float k = viewScale();
    const auto c = viewCentre();
    const float xp = (s.x - c.x) / k;
    z = (c.y - s.y) / k;
    x = xp * std::cos (yaw) + depth * std::sin (yaw);
    y = -xp * std::sin (yaw) + depth * std::cos (yaw);
}

void SceneView::setWorld (float x, float y, float z)
{
    const int sel = ctx.selected;
    const bool around = (int) p ("formCentre") == 0;
    float az, el, d;
    Spatial::toDirection (x, y, z, az, el, d);
    d = jlimit (0.3f, 100.0f, d);
    if (sel >= 0 && ! follows (sel)) { set (srcId (sel, "az"), az); set (srcId (sel, "el"), el); set (srcId (sel, "dist"), d); }
    else if (sel < 0 && ! around)    { set ("az", az); set ("el", el); set ("dist", d); }
}

float SceneView::targetZ() const
{
    auto& e = ctx.proc.engine;
    return ctx.selected >= 0 ? e.viewSrc[(size_t) ctx.selected][2].load() : e.viewZ.load();
}

bool SceneView::mouseToWorld (Point<float> s, float z, float& x, float& y) const
{
    if (view == View::Front || view == View::Side) return false;
    if (! screenToPlane (s, z, x, y)) return false;
    x = jlimit (-200.0f, 200.0f, x); y = jlimit (-200.0f, 200.0f, y);
    return true;
}

void SceneView::captureStart()
{
    auto& e = ctx.proc.engine;
    capturing = true; waitingForPlay = false;
    capT0 = Time::getMillisecondCounterHiRes() * 0.001;
    capSong = e.viewPlaying.load();
    capPpq0 = e.viewPpq.load(); capSec0 = e.viewTime.load(); capBpm = e.viewBpm.load();
    cap.clear();
    captureAdd();
    if (onRecordStateChanged) onRecordStateChanged();
}

void SceneView::captureAdd()
{
    float x, y;
    if (! mouseToWorld (capMouse, capZ, x, y)) return;
    const float t = (float) (Time::getMillisecondCounterHiRes() * 0.001 - capT0);
    if (! cap.empty() && t - cap.back().t < 0.008f) return;
    cap.push_back ({ x, y, capZ, t });
    ctx.proc.engine.setLive (capSlot, true, x, y, capZ);
    if ((int) cap.size() >= migr::kMaxGesturePoints) captureFinish (true);
}

void SceneView::captureFinish (bool keep)
{
    ctx.proc.engine.setLive (capSlot, false);
    const bool was = capturing;
    capturing = false; waitingForPlay = false;
    if (keep && was && cap.size() >= 2 && cap.back().t >= 0.25f)
    {
        migr::Gesture g;
        g.pts = cap;
        g.durSec = cap.back().t;
        g.beats = (float) (g.durSec * capBpm / 60.0);
        g.songAligned = capSong;
        g.startPpq = capPpq0; g.startSec = capSec0;
        if (capSong && p ("gestSnap") > 0.5f)
        {
            // a snapped gesture starts on the nearest bar line
            const double bpb = jmax (1, ctx.proc.engine.viewBeatsPerBarX4.load()) / 4.0;
            g.startPpq = std::round (capPpq0 / bpb) * bpb;
        }
        recordArmed = false;
        if (onGesture) onGesture (capSlot, g);
    }
    cap.clear();
    if (onRecordStateChanged) onRecordStateChanged();
}

void SceneView::mouseDown3 (const MouseEvent& e)
{
    if (view == View::ThreeD && (e.mods.isRightButtonDown() || e.mods.isMiddleButtonDown()))
    {
        orbiting = true; orbitStart = e.position; yaw0 = camYaw; pitch0 = camPitch;
        return;
    }
    heightDrag = e.mods.isShiftDown() || e.mods.isAltDown();
    const int hit = sourceAt (e.position);
    if (hit >= 0 && ctx.selected != hit && ctx.select) ctx.select (hit);
    auto& en = ctx.proc.engine;
    const int sel = ctx.selected;
    if (sel >= 0) { dragX0 = en.viewSrc[(size_t) sel][0].load(); dragY0 = en.viewSrc[(size_t) sel][1].load(); dragZ0 = en.viewSrc[(size_t) sel][2].load(); }
    else          { dragX0 = en.viewX.load(); dragY0 = en.viewY.load(); dragZ0 = en.viewZ.load(); }
    float yaw, pitch;
    viewAngles (yaw, pitch);
    dragDepth0 = dragX0 * std::sin (yaw) + dragY0 * std::cos (yaw);
    dragParam0 = target ("el").isNotEmpty() ? p (target ("el")) : 0.0f;
    dragSource = hit;
    if (hit >= 0)
    {
        dragStartAngle = std::atan2 (dragX0 - en.viewX.load(), dragY0 - en.viewY.load()) * 57.2958f;
        dragStartOffset = p (srcId (hit, "off"));
    }
    dragging = true;
    gesture (true);
}

void SceneView::mouseDrag3 (const MouseEvent& e)
{
    if (orbiting)
    {
        camYaw = yaw0 + (e.position.x - orbitStart.x) * 0.01f;
        camPitch = jlimit (0.12f, 1.5f, pitch0 + (e.position.y - orbitStart.y) * 0.01f);
        repaint();
        return;
    }
    if (! dragging) return;
    auto& en = ctx.proc.engine;
    const int sel = ctx.selected;
    const bool around = (int) p ("formCentre") == 0;
    const bool formation = sel < 0 ? around : follows (sel);
    float yaw, pitch;
    viewAngles (yaw, pitch);
    const float mPerPx = 1.0f / (viewScale() * jmax (0.2f, std::cos (pitch)));
    const float dy = (float) e.getDistanceFromDragStartY();
    if (heightDrag)
    {
        if (formation)
        {
            // the formation's height (or the group's elevation): same as Alt-drag in the top view
            const auto id = target ("el");
            if (id == "formHeight") set (id, dragParam0 - dy * mPerPx);
            else set (id, jlimit (-90.0f, 90.0f, dragParam0 - dy * 0.5f));
        }
        else setWorld (dragX0, dragY0, dragZ0 - dy * mPerPx);
        return;
    }
    float x, y, z = dragZ0;
    if (view == View::ThreeD) { if (! screenToPlane (e.position, dragZ0, x, y)) return; }
    else screenToVertical (e.position, dragDepth0, x, y, z);
    if (! formation) { setWorld (x, y, z); return; }
    const float cx = en.viewX.load(), cy = en.viewY.load();
    set ("formRadius", jlimit (0.3f, 60.0f, std::sqrt ((x - cx) * (x - cx) + (y - cy) * (y - cy))));
    if (dragSource >= 0 && follows (dragSource) && view == View::ThreeD)
    {
        const float ang = std::atan2 (x - cx, y - cy) * 57.2958f;
        float off = dragStartOffset + (ang - dragStartAngle);
        off -= 360.0f * std::round (off / 360.0f);
        set (srcId (dragSource, "off"), off);
    }
}

int SceneView::pointAt (Point<float> s) const
{
    auto pts = ctx.proc.getPath();
    for (int i = 0; i < (int) pts.size(); ++i)
        if (toScreen (pts[(size_t) i].x, pts[(size_t) i].y).getDistanceFrom (s) < 10.0f) return i;
    return -1;
}

int SceneView::sourceAt (Point<float> s) const
{
    auto& e = ctx.proc.engine;
    int best = -1;
    float bd = 16.0f;
    for (int i = 0; i < migr::kMaxSources; ++i)
    {
        if (! e.viewSrcOn[(size_t) i].load()) continue;
        const float d = proj (e.viewSrc[(size_t) i][0].load(), e.viewSrc[(size_t) i][1].load(), e.viewSrc[(size_t) i][2].load()).getDistanceFrom (s);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void SceneView::setFromScreen (Point<float> s)
{
    auto w = toWorld (s);
    const int sel = ctx.selected;
    const bool around = (int) p ("formCentre") == 0;
    if (sel < 0 && ! around)
    {
        float az, el, d;
        Spatial::toDirection (w.x, w.y, 0.0f, az, el, d);
        set ("az", az);
        set ("dist", jlimit (0.3f, 100.0f, d / jmax (0.2f, std::cos (p ("el") * 0.0174533f))));
        return;
    }
    if (sel < 0 || follows (sel))
    {
        // the formation: the drag sets its radius around the centre
        auto& e = ctx.proc.engine;
        const float dx = w.x - e.viewX.load(), dy = w.y - e.viewY.load();
        set ("formRadius", jlimit (0.3f, 60.0f, std::sqrt (dx * dx + dy * dy)));
        return;
    }
    float az, el, d;
    Spatial::toDirection (w.x, w.y, 0.0f, az, el, d);
    set (srcId (sel, "az"), az);
    set (srcId (sel, "dist"), jlimit (0.3f, 100.0f, d / jmax (0.2f, std::cos (p (srcId (sel, "el")) * 0.0174533f))));
}

void SceneView::mouseDown (const MouseEvent& e)
{
    if (recordArmed && ! swarm && e.mods.isLeftButtonDown() && ! isCapturing())
    {
        capMouse = e.position;
        capSlot = gestureSlot (ctx);
        capZ = targetZ();
        if ((int) p ("gestStart") == 1 && ! ctx.proc.engine.viewPlaying.load())
        {
            waitingForPlay = true;
            if (onRecordStateChanged) onRecordStateChanged();
        }
        else captureStart();
        return;
    }
    if (view != View::Top) { mouseDown3 (e); return; }
    heightDrag = e.mods.isAltDown() || e.mods.isRightButtonDown();
    dragSource = -1;
    if (! heightDrag && drawnEditable())
    {
        dragPoint = pointAt (e.position);
        if (dragPoint >= 0) return;
    }
    const int hit = sourceAt (e.position);
    if (hit >= 0 && ! heightDrag)
    {
        if (ctx.selected != hit && ctx.select) ctx.select (hit);
        dragSource = hit;
        auto& en = ctx.proc.engine;
        auto w = toWorld (e.position);
        dragStartAngle = std::atan2 (w.x - en.viewX.load(), w.y - en.viewY.load()) * 57.2958f;
        dragStartOffset = p (srcId (hit, "off"));
        dragging = true;
        gesture (true);
        return;
    }
    if (! heightDrag && drawnEditable() && e.mods.isLeftButtonDown())
    {
        auto pts = ctx.proc.getPath();
        if ((int) pts.size() < migr::kMaxPathPoints)
        {
            auto w = toWorld (e.position);
            pts.push_back ({ w.x, w.y, 0.0f });
            ctx.proc.setPath (pts);
            dragPoint = (int) pts.size() - 1;
        }
        repaint();
        return;
    }
    dragging = true;
    dragStartEl = target ("el").isNotEmpty() ? p (target ("el")) : 0.0f;
    gesture (true);
    if (! heightDrag) setFromScreen (e.position);
}

void SceneView::mouseDrag (const MouseEvent& e)
{
    if (isCapturing()) { capMouse = e.position; if (capturing) captureAdd(); return; }
    if (view != View::Top) { mouseDrag3 (e); return; }
    if (dragPoint >= 0)
    {
        auto pts = ctx.proc.getPath();
        if (dragPoint < (int) pts.size())
        {
            if (e.mods.isAltDown()) pts[(size_t) dragPoint].z = jlimit (-50.0f, 50.0f, pts[(size_t) dragPoint].z - (float) e.getDistanceFromDragStartY() * 0.01f);
            else { auto w = toWorld (e.position); pts[(size_t) dragPoint].x = w.x; pts[(size_t) dragPoint].y = w.y; }
            ctx.proc.setPath (pts);
        }
        repaint();
        return;
    }
    if (! dragging) return;
    if (dragSource >= 0 && follows (dragSource))
    {
        // a source in the formation: turn its own offset, and the radius follows the mouse
        auto& en = ctx.proc.engine;
        auto w = toWorld (e.position);
        const float ang = std::atan2 (w.x - en.viewX.load(), w.y - en.viewY.load()) * 57.2958f;
        float off = dragStartOffset + (ang - dragStartAngle);
        off -= 360.0f * std::round (off / 360.0f);
        set (srcId (dragSource, "off"), off);
        setFromScreen (e.position);
        return;
    }
    if (heightDrag) set (target ("el"), jlimit (-90.0f, 90.0f, dragStartEl - (float) e.getDistanceFromDragStartY() * 0.5f));
    else setFromScreen (e.position);
}

void SceneView::mouseUp (const MouseEvent&)
{
    if (isCapturing()) { captureFinish (true); return; }
    orbiting = false;
    if (dragging) gesture (false);
    dragging = false;
    dragPoint = -1;
    dragSource = -1;
}

void SceneView::mouseDoubleClick (const MouseEvent& e)
{
    if (view == View::ThreeD && sourceAt (e.position) < 0) { camYaw = -0.49f; camPitch = 0.49f; repaint(); return; }
    if (view != View::Top) return;
    if (! drawnEditable()) return;
    const int i = pointAt (e.position);
    if (i < 0) return;
    auto pts = ctx.proc.getPath();
    pts.erase (pts.begin() + i);
    ctx.proc.setPath (pts);
    repaint();
}

void SceneView::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    const auto id = target ("dist");
    if (auto* prm = ctx.proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        set (id, jlimit (0.3f, 100.0f, p (id) * (w.deltaY > 0 ? 0.92f : 1.087f)));
        prm->endChangeGesture();
    }
}

void SceneView::mouseEnter (const MouseEvent&)
{
    if (drawnEditable())
        ctx.hint ("Drawn path: click to add a point (up to 16), drag to move it, Alt-drag for its height, double-click to delete it.");
    else
        ctx.hint (describe ("scene") + " Arrow keys also work.");
}

void SceneView::focusGained (FocusChangeType)
{
    updateDescription();
    ctx.hint (describe ("scene") + " Arrow keys: direction and distance. Page Up/Down: height. [ and ]: previous / next source.");
    repaint();
}

bool SceneView::keyPressed (const KeyPress& k)
{
    if (! swarm && (k.getKeyCode() == 'R' || k.getKeyCode() == 'r') && ! k.getModifiers().isAnyModifierKeyDown())
    {
        if (isCapturing()) captureFinish (true);
        else recordArmed = ! recordArmed;
        if (onRecordStateChanged) onRecordStateChanged();
        repaint();
        return true;
    }
    const bool fine = k.getModifiers().isShiftDown();
    const auto kc = k.getKeyCode();
    auto nudge = [this] (const String& id, float v)
    {
        if (auto* prm = ctx.proc.apvts.getParameter (id))
        {
            const auto& r = prm->getNormalisableRange();
            prm->beginChangeGesture();
            set (id, jlimit (r.start, r.end, v));
            prm->endChangeGesture();
        }
        updateDescription();
    };
    if (kc == KeyPress::leftKey || kc == KeyPress::rightKey)
    {
        const auto id = target ("az");
        if (id.isEmpty()) return false;
        float a = p (id) + (kc == KeyPress::rightKey ? 1.0f : -1.0f) * (fine ? 1.0f : 5.0f);
        a -= 360.0f * std::round (a / 360.0f);
        nudge (id, a);
        return true;
    }
    if (kc == KeyPress::upKey || kc == KeyPress::downKey)
    {
        const auto id = target ("dist");
        const float f = fine ? 1.02f : 1.12f;
        nudge (id, kc == KeyPress::upKey ? p (id) * f : p (id) / f);
        return true;
    }
    if (kc == KeyPress::pageUpKey || kc == KeyPress::pageDownKey)
    {
        const auto id = target ("el");
        nudge (id, p (id) + (kc == KeyPress::pageUpKey ? 1.0f : -1.0f) * (fine ? 1.0f : 5.0f));
        return true;
    }
    return false;
}

void SceneView::updateDescription()
{
    auto& e = ctx.proc.engine;
    const int s = ctx.selected;
    String d;
    int playing = 0;
    for (int i = 0; i < migr::kMaxSources; ++i) if (e.viewSrcOn[(size_t) i].load()) ++playing;
    if (s >= 0)
    {
        float az, el, dist;
        Spatial::toDirection (e.viewSrc[(size_t) s][0].load(), e.viewSrc[(size_t) s][1].load(), e.viewSrc[(size_t) s][2].load(), az, el, dist);
        const String side = std::abs (az) < 2.0f ? "in front" : std::abs (az) > 178.0f ? "behind"
                          : String (std::abs (roundToInt (az))) + (az > 0 ? " degrees right" : " degrees left");
        const String h = std::abs (el) < 2.0f ? "at ear level" : String (std::abs (roundToInt (el))) + (el > 0 ? " degrees up" : " degrees down");
        d << "Source " << (s + 1) << (e.viewSrcOn[(size_t) s].load() ? "" : " (silent)") << ": " << side << ", " << String (dist, 1) << " metres away, " << h << ". ";
    }
    else d << playing << " sources playing, in the formation. ";
    setDescription (d + describe ("scene"));
}

void SceneView::timerCallback()
{
    if (waitingForPlay && ctx.proc.engine.viewPlaying.load()) captureStart();
    if (capturing)
    {
        captureAdd();
        // recorded on host play: stopping the host ends the take
        if (capSong && ! ctx.proc.engine.viewPlaying.load()) captureFinish (true);
    }
    if (ctx.settings.reducedMotion && (++frame % 3) != 0) return;
    if ((++frame % 15) == 0 && hasKeyboardFocus (false)) updateDescription();
    repaint();
}

void SceneView::paint (Graphics& g)
{
    if (view != View::Top) { paint3 (g); return; }
    const auto& t = ctx.lnf.theme();
    auto& e = ctx.proc.engine;
    auto r = plot();
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;
    const int sel = ctx.selected;
    {
        const bool stadium = swarm && p ("swarmOn") > 0.5f && (int) p ("swarmLayout") == migr::LayoutStadium;
        effRange = stadium ? jmax (range, p ("stadiumSize") * 0.62f) : range;
    }
    const float range = effRange;

    // rings and axes
    g.setFont (ctx.settings.mono (11.0f));
    for (float f : { 0.25f, 0.5f, 1.0f })
    {
        g.setColour (t.line);
        g.drawEllipse (Rectangle<float> (rad * 2 * f, rad * 2 * f).withCentre (c), 1.0f);
        g.setColour (t.dim);
        g.drawText (String (range * f, range * f < 10 ? 1 : 0) + " m", (int) (c.x + 6), (int) (c.y - rad * f + 2), 60, 14, Justification::left);
    }
    g.setColour (t.line);
    g.drawLine (c.x - rad - 10, c.y, c.x + rad + 10, c.y, 1.0f);
    g.drawLine (c.x, c.y - rad - 10, c.x, c.y + rad + 10, 1.0f);
    g.setColour (t.dim);
    g.setFont (ctx.settings.display (11.0f));
    g.drawText ("FRONT", Rectangle<float> (c.x - 40, r.getY() - 14, 80, 12), Justification::centred);

    if (auto* L = ctx.proc.activeLayout())
        if (L->kind == Spatial::Kind::speakers || L->kind == Spatial::Kind::stereo)
            for (auto& s : L->speakers)
            {
                const float rr = rad * 0.96f * std::cos (s.el * 0.0174533f);
                const Point<float> q (c.x + rr * std::sin (s.az * 0.0174533f), c.y - rr * std::cos (s.az * 0.0174533f));
                auto box = Rectangle<float> (8.0f, 8.0f).withCentre (q);
                g.setColour (t.dim);
                if (s.el < -5.0f) g.fillRoundedRectangle (box, 1.5f);
                else g.drawRoundedRectangle (box, 1.5f, 1.2f);
            }

    migr::Params prm;
    ctx.proc.readParams (prm);
    auto pts = ctx.proc.getPath();
    const float dash[] = { 6.0f, 5.0f };
    auto drawPath = [&] (const migr::PathShape& S, int mode, Colour col)
    {
        Path path;
        for (int i = 0; i <= 160; ++i)
        {
            float q[3];
            migr::Engine::pathPosition (S, pts.data(), (int) pts.size(), mode, i / 160.0, q);
            auto s = toScreen (q[0], q[1]);
            if (i == 0) path.startNewSubPath (s); else path.lineTo (s);
        }
        Path dashed;
        PathStrokeType (2.0f).createDashedStroke (dashed, path, dash, 2);
        g.setColour (col);
        g.fillPath (dashed);
    };

    // formation centre and its path
    const Point<float> centre = toScreen (e.viewX.load(), e.viewY.load());
    if (! prm.formAroundYou && prm.pathMode == migr::PathGesture) drawGesture (g, 0, t.space);
    else if (! prm.formAroundYou && prm.pathMode != migr::PathFree)
        drawPath ({ prm.az, prm.el, prm.dist, prm.pathSize, prm.seed, prm.loopDrawn }, prm.pathMode, t.space.withAlpha (0.8f));
    if (prm.formation == migr::FormCircle && prm.formSpread >= 0.999f)
    {
        const float fr = prm.formRadius / range * rad;
        Path ring; ring.addEllipse (Rectangle<float> (fr * 2, fr * 2).withCentre (centre));
        Path dr; const float d2[] = { 4.0f, 6.0f };
        PathStrokeType (1.2f).createDashedStroke (dr, ring, d2, 2);
        g.setColour (t.space.withAlpha (sel < 0 ? 0.8f : 0.4f));
        g.fillPath (dr);
    }
    if (! prm.formAroundYou)
    {
        g.setColour (t.space);
        g.drawLine (centre.x - 7, centre.y, centre.x + 7, centre.y, 1.5f);
        g.drawLine (centre.x, centre.y - 7, centre.x, centre.y + 7, 1.5f);
    }
    // the selected source's own path
    if (sel >= 0 && ! follows (sel))
    {
        const auto& sp = prm.src[(size_t) sel];
        if (sp.pathMode == migr::PathGesture) drawGesture (g, sel + 1, sourceColour (sel, t));
        else if (sp.pathMode != migr::PathFree)
            drawPath ({ sp.az, sp.el, sp.dist, prm.pathSize, prm.seed + sel * 17, prm.loopDrawn }, sp.pathMode, sourceColour (sel, t).withAlpha (0.85f));
    }
    if (drawnEditable())
    {
        g.setFont (ctx.settings.mono (10.0f));
        for (int i = 0; i < (int) pts.size(); ++i)
        {
            auto s = toScreen (pts[(size_t) i].x, pts[(size_t) i].y);
            g.setColour (t.bg);
            g.fillEllipse (Rectangle<float> (14, 14).withCentre (s));
            g.setColour (t.space);
            g.drawEllipse (Rectangle<float> (14, 14).withCentre (s), 2.0f);
            g.drawText (String (i + 1), Rectangle<float> (14, 14).withCentre (s).translated (12, -10), Justification::centred);
        }
        if (pts.size() < 2)
        {
            g.setColour (t.dim);
            g.setFont (ctx.settings.body (14.0f));
            g.drawText ("Click to add points: the sound will follow them.", r.withTrimmedTop (r.getHeight() * 0.62f).withHeight (20), Justification::centred);
        }
    }

    // swarm
    if (prm.swarmOn)
    {
        // each agent in the colour of the source it copies: you see which voices follow which source
        const float alpha = prm.swarmLayout == migr::LayoutStadium ? 0.7f : 0.95f;
        const float dot = prm.swarmLayout == migr::LayoutStadium ? 3.5f : 4.5f;
        for (int k = 0; k < migr::kMaxAgents; ++k)
        {
            if (! e.viewAgentOn[(size_t) k].load()) continue;
            auto s = toScreen (e.viewAgent[(size_t) k][0].load(), e.viewAgent[(size_t) k][1].load());
            if (! r.expanded (6).contains (s)) continue;
            const int src = e.viewAgentSrc[(size_t) k].load();
            g.setColour ((src >= 0 ? sourceColour (src, t) : t.space).withAlpha (alpha));
            g.fillEllipse (Rectangle<float> (dot, dot).withCentre (s));
        }
        if (prm.swarmLayout == migr::LayoutFlock)
        {
            // the area each swarm keeps to: one ring round each source (per source), or round the
            // middle of the sources (mixed)
            const float sp = prm.spread / range * rad;
            const float d2[] = { 4.0f, 6.0f };
            auto ringAt = [&] (Point<float> ac, Colour col)
            {
                g.setColour (col.withAlpha (0.55f));
                Path ring; ring.addEllipse (Rectangle<float> (sp * 2, sp * 2).withCentre (ac));
                Path dr;
                PathStrokeType (1.0f).createDashedStroke (dr, ring, d2, 2);
                g.fillPath (dr);
            };
            bool any = false;
            if (prm.swarmMode == migr::SwarmPerSource)
                for (int i = 0; i < migr::kMaxSources; ++i)
                    if (e.viewSrcOn[(size_t) i].load())
                    {
                        any = true;
                        ringAt (toScreen (e.viewSrc[(size_t) i][0].load(), e.viewSrc[(size_t) i][1].load()), sourceColour (i, t));
                    }
            if (! any) ringAt (toScreen (e.viewAX.load(), e.viewAY.load()), t.space);
        }
    }

    // sources
    const bool hear = prm.leadOn || ! prm.swarmOn;
    for (int i = migr::kMaxSources - 1; i >= 0; --i)
    {
        if (! e.viewSrcOn[(size_t) i].load()) continue;
        const float x = e.viewSrc[(size_t) i][0].load(), y = e.viewSrc[(size_t) i][1].load(), z = e.viewSrc[(size_t) i][2].load();
        auto s = toScreen (x, y);
        if (! r.contains (s))
        {
            auto d = s - c;
            s = c + d * (rad / jmax (1.0f, d.getDistanceFromOrigin()));
        }
        const auto col = sourceColour (i, t).withMultipliedAlpha (hear ? 1.0f : 0.45f);
        const bool isSel = i == sel;
        g.setColour (col.withAlpha (isSel ? 0.25f : 0.12f));
        g.fillEllipse (Rectangle<float> (isSel ? 44.0f : 34.0f, isSel ? 44.0f : 34.0f).withCentre (s));
        const auto orb = Rectangle<float> (22, 22).withCentre (s);
        g.setColour (col);
        if (z < -0.2f) g.drawEllipse (orb.reduced (1.5f), 3.0f);       // below: hollow
        else g.fillEllipse (orb);
        g.setColour (z < -0.2f ? col : (t.light ? Colours::white : t.bg));
        g.setFont (ctx.settings.mono (12.0f).boldened());
        g.drawText (String (i + 1), orb, Justification::centred);
        if (isSel)
        {
            g.setColour (t.text);
            g.drawEllipse (orb.expanded (5.0f), 1.5f);
            float az, el, d;
            Spatial::toDirection (x, y, z, az, el, d);
            const float v = e.viewSrcSpeed[(size_t) i].load(), pitch = e.viewSrcPitch[(size_t) i].load();
            String label = String (i + 1) + "  " + String (d, 1) + " m";
            if (std::abs (el) >= 1.0f) label << "  " << (el > 0 ? "+" : "") << roundToInt (el) << String (juce::CharPointer_UTF8 ("\xc2\xb0"));
            if (v > 0.05f) label << "  " << String (v, 1) << " m/s";
            if (std::abs (pitch - 1.0f) > 0.002f) label << "  pitch " << (pitch > 1 ? "+" : "") << String ((pitch - 1.0f) * 100.0f, 1) << " %";
            g.setColour (col);
            g.setFont (ctx.settings.mono (12.0f));
            g.drawText (label, Rectangle<float> (s.x + 18, s.y + 10, 280, 16), Justification::left);
        }
    }

    // listener
    g.setColour (t.panel);
    g.fillEllipse (Rectangle<float> (26, 26).withCentre (c));
    g.setColour (t.text);
    g.drawEllipse (Rectangle<float> (26, 26).withCentre (c), 1.5f);
    Path nose; nose.startNewSubPath (c.x - 6, c.y - 12); nose.lineTo (c.x, c.y - 20); nose.lineTo (c.x + 6, c.y - 12);
    g.strokePath (nose, PathStrokeType (1.5f));

    if (e.viewActiveSources.load() == 0)
    {
        g.setColour (t.dim);
        g.setFont (ctx.settings.body (14.0f));
        g.drawText ("No source is playing yet: play audio into the track (inputs 1-16).", r.withTrimmedTop (r.getHeight() * 0.7f).withHeight (20), Justification::centred);
    }

    // legend
    g.setColour (t.dim);
    g.setFont (ctx.settings.body (12.5f));
    String legend;
    if (drawnEditable()) legend = "Click: add point  |  Drag: move  |  Alt-drag: height  |  Double-click: delete";
    else if (sel < 0) legend = "Click a source to select it  |  Drag: formation radius" + String (prm.formAroundYou ? "" : " / centre") + "  |  Alt-drag: height  |  Wheel: distance";
    else if (follows (sel)) legend = "Drag source " + String (sel + 1) + ": its place in the formation  |  Alt-drag: height  |  [ ]: other sources";
    else legend = "Drag: source " + String (sel + 1) + " direction and distance  |  Alt-drag: height  |  Wheel: distance  |  [ ]: other sources";
    if (recordArmed && ! isCapturing()) legend = "Recording armed: hold the mouse and move" + String ((int) p ("gestStart") == 1 ? " (starts when the host plays)" : "") + "  |  R: cancel";
    g.drawText (legend, getLocalBounds().removeFromBottom (24).reduced (14, 0), Justification::centredLeft);
    drawRecordBanner (g);
    focusRing (g, *this, t);
}

void SceneView::drawRecordBanner (Graphics& g)
{
    if (! recordArmed && ! isCapturing()) return;
    const auto& t = ctx.lnf.theme();
    auto& e = ctx.proc.engine;
    String line1, line2;
    if (capturing)
    {
        const float sec = cap.empty() ? 0.0f : cap.back().t;
        const double bpb = jmax (1, e.viewBeatsPerBarX4.load()) / 4.0;
        line1 = "Recording  " + String (sec, 1) + " s";
        line2 = String (sec * capBpm / 60.0 / bpb, 1) + " bars at " + String (roundToInt (capBpm)) + " BPM, release to stop";
    }
    else if (waitingForPlay) { line1 = "Waiting for the host to play"; line2 = "keep the mouse button down, press play"; }
    else
    {
        line1 = "Record armed";
        line2 = (view == View::Front || view == View::Side) ? String ("switch to Top or 3D to record") : String ("hold the mouse and move the source");
    }
    auto box = Rectangle<float> (14, 10, 300, 52);
    g.setColour (t.panel.withAlpha (0.95f));
    g.fillRoundedRectangle (box, 8.0f);
    g.setColour (t.line);
    g.drawRoundedRectangle (box, 8.0f, 1.0f);
    const bool blink = capturing && ((Time::getMillisecondCounter() / 400) % 2 == 0);
    g.setColour (Colour (0xffff6b5e).withAlpha (capturing ? (blink ? 1.0f : 0.5f) : 1.0f));
    g.fillEllipse (Rectangle<float> (12, 12).withCentre ({ box.getX() + 18, box.getY() + 18 }));
    g.setColour (t.text);
    g.setFont (ctx.settings.body (13.0f).boldened());
    g.drawText (line1, box.withTrimmedLeft (32).withHeight (28).translated (0, 4), Justification::centredLeft);
    g.setColour (t.dim);
    g.setFont (ctx.settings.mono (11.0f));
    g.drawText (line2, box.withTrimmedLeft (32).withTrimmedTop (28), Justification::centredLeft);
}

// A recorded gesture: its trace, a dot on each beat (they bunch up where you moved slowly) and the bars.
void SceneView::drawGesture (Graphics& g, int slot, Colour col)
{
    const auto& G = ctx.proc.gestureRef (slot);
    const auto& t = ctx.lnf.theme();
    if (G.pts.size() < 2)
    {
        if (recordArmed || isCapturing()) return;
        g.setColour (t.dim);
        g.setFont (ctx.settings.body (14.0f));
        g.drawText ("No gesture yet: press Record (or R), then hold the mouse and move.", plot().withTrimmedTop (plot().getHeight() * 0.62f).withHeight (20), Justification::centred);
        return;
    }
    Path path;
    for (size_t i = 0; i < G.pts.size(); ++i)
    {
        const auto s = proj (G.pts[i].x, G.pts[i].y, G.pts[i].z);
        if (i == 0) path.startNewSubPath (s); else path.lineTo (s);
    }
    g.setColour (col.withAlpha (0.8f));
    g.strokePath (path, PathStrokeType (2.0f));
    const double bpb = jmax (1, ctx.proc.engine.viewBeatsPerBarX4.load()) / 4.0;
    double beats = G.beats > 0.0f ? G.beats : G.durSec * 2.0;
    beats = p ("gestSnap") > 0.5f ? jmax (1.0, std::round (beats / bpb)) * bpb : jmax (1.0, std::round (beats));
    const int nb = jmin (256, (int) beats);
    g.setFont (ctx.settings.mono (11.0f));
    for (int k = 0; k < nb; ++k)
    {
        const float tt = (float) k / (float) nb * G.durSec;
        size_t lo = 0;
        while (lo + 1 < G.pts.size() && G.pts[lo + 1].t <= tt) ++lo;
        const auto& a = G.pts[lo];
        const auto& b = G.pts[jmin (lo + 1, G.pts.size() - 1)];
        const float f = b.t > a.t ? (tt - a.t) / (b.t - a.t) : 0.0f;
        const auto s = proj (a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f);
        const bool bar = std::fmod ((double) k, bpb) < 0.01;
        const float d = bar ? 10.0f : 6.0f;
        g.setColour (bar ? col : t.bg);
        g.fillEllipse (Rectangle<float> (d, d).withCentre (s));
        g.setColour (col);
        g.drawEllipse (Rectangle<float> (d, d).withCentre (s), 1.5f);
        if (bar) g.drawText ("bar " + String ((int) (k / bpb) + 1), Rectangle<float> (s.x + 8, s.y - 18, 60, 14), Justification::left);
    }
}

// 3D, front and side views: same scene, projected; drag moves on the floor (3D) or in the
// vertical plane (front / side), Shift-drag sets the height, right-drag turns the 3D view.
void SceneView::paint3 (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    auto& e = ctx.proc.engine;
    auto r = plot();
    const int sel = ctx.selected;
    {
        const bool stadium = swarm && p ("swarmOn") > 0.5f && (int) p ("swarmLayout") == migr::LayoutStadium;
        effRange = stadium ? jmax (range, p ("stadiumSize") * 0.62f) : range;
    }
    const float R = effRange;
    auto circle = [&] (float rad, float el, Colour col, float w)
    {
        Path pth;
        for (int i = 0; i <= 96; ++i)
        {
            const float a = MathConstants<float>::twoPi * (float) i / 96.0f;
            const float rr = rad * std::cos (el * 0.0174533f);
            const auto s = proj (rr * std::sin (a), rr * std::cos (a), rad * std::sin (el * 0.0174533f));
            if (i == 0) pth.startNewSubPath (s); else pth.lineTo (s);
        }
        g.setColour (col);
        g.strokePath (pth, PathStrokeType (w));
    };
    // floor
    g.setFont (ctx.settings.mono (11.0f));
    for (float f : { 0.25f, 0.5f, 1.0f })
    {
        circle (R * f, 0.0f, t.line, f == 1.0f ? 1.5f : 1.0f);
        const auto s = proj (0.0f, -R * f, 0.0f);
        g.setColour (t.dim);
        g.drawText (String (R * f, R * f < 10 ? 1 : 0) + " m", Rectangle<float> (s.x + 4, s.y, 60, 14), Justification::left);
    }
    g.setColour (t.line);
    { auto a = proj (-R, 0, 0), b = proj (R, 0, 0); g.drawLine ({ a, b }, 1.0f); }
    { auto a = proj (0, -R, 0), b = proj (0, R, 0); g.drawLine ({ a, b }, 1.0f); }
    if (view != View::ThreeD)
    {
        // front / side: a height scale on the vertical axis
        auto a = proj (0, 0, -R * 0.5f), b = proj (0, 0, R * 0.9f);
        g.drawLine ({ a, b }, 1.0f);
        g.setColour (t.dim);
        for (float h : { -R * 0.25f, R * 0.25f, R * 0.5f, R * 0.75f })
        {
            auto s = proj (0, 0, h);
            g.drawLine (s.x - 4, s.y, s.x + 4, s.y, 1.0f);
            g.drawText ((h > 0 ? "+" : "") + String (h, h < 10 ? 1 : 0) + " m", Rectangle<float> (s.x + 6, s.y - 7, 60, 14), Justification::left);
        }
    }
    {
        const auto s = view == View::Side ? proj (0, R * 1.02f, 0) : proj (0, R * 1.06f, 0);
        g.setColour (t.dim);
        g.setFont (ctx.settings.display (11.0f));
        g.drawText (view == View::Front ? "FRONT (seen from behind)" : "FRONT", Rectangle<float> (s.x - 90, s.y - 16, 180, 14), Justification::centred);
    }
    // speakers on a sphere, and a dome when the output has height
    if (auto* L = ctx.proc.activeLayout())
    {
        bool height = L->kind == Spatial::Kind::ambisonics || L->kind == Spatial::Kind::binaural || ! L->flat;
        if (height && view == View::ThreeD)
        {
            const Colour dome = t.space.withAlpha (0.16f);
            circle (R * 0.96f, 30.0f, dome, 1.0f);
            circle (R * 0.96f, 60.0f, dome, 1.0f);
            for (int k = 0; k < 8; ++k)
            {
                Path m;
                const float a = MathConstants<float>::twoPi * (float) k / 8.0f;
                for (int i = 0; i <= 18; ++i)
                {
                    const float el = (float) i * 5.0f * 0.0174533f, rr = R * 0.96f * std::cos (el);
                    const auto s = proj (rr * std::sin (a), rr * std::cos (a), R * 0.96f * std::sin (el));
                    if (i == 0) m.startNewSubPath (s); else m.lineTo (s);
                }
                g.setColour (dome);
                g.strokePath (m, PathStrokeType (1.0f));
            }
        }
        if (L->kind == Spatial::Kind::speakers || L->kind == Spatial::Kind::stereo)
            for (auto& s : L->speakers)
            {
                const float rr = R * 0.96f * std::cos (s.el * 0.0174533f);
                const auto q = proj (rr * std::sin (s.az * 0.0174533f), rr * std::cos (s.az * 0.0174533f), R * 0.96f * std::sin (s.el * 0.0174533f));
                auto box = Rectangle<float> (10.0f, 10.0f).withCentre (q);
                const Colour col = s.el > 5.0f ? Colour (0xffc9b6ff) : t.dim;
                g.setColour (t.panel); g.fillRoundedRectangle (box, 2.0f);
                g.setColour (col); g.drawRoundedRectangle (box, 2.0f, 1.3f);
            }
    }

    migr::Params prm;
    ctx.proc.readParams (prm);
    auto pts = ctx.proc.getPath();
    auto drawPath = [&] (const migr::PathShape& S, int mode, Colour col)
    {
        Path path;
        for (int i = 0; i <= 160; ++i)
        {
            float q[3];
            migr::Engine::pathPosition (S, pts.data(), (int) pts.size(), mode, i / 160.0, q);
            const auto s = proj (q[0], q[1], q[2]);
            if (i == 0) path.startNewSubPath (s); else path.lineTo (s);
        }
        Path dashed; const float dash[] = { 6.0f, 5.0f };
        PathStrokeType (2.0f).createDashedStroke (dashed, path, dash, 2);
        g.setColour (col);
        g.fillPath (dashed);
    };
    if (! prm.formAroundYou && prm.pathMode == migr::PathGesture) drawGesture (g, 0, t.space);
    else if (! prm.formAroundYou && prm.pathMode != migr::PathFree)
        drawPath ({ prm.az, prm.el, prm.dist, prm.pathSize, prm.seed, prm.loopDrawn }, prm.pathMode, t.space.withAlpha (0.8f));
    if (sel >= 0 && ! follows (sel))
    {
        const auto& sp = prm.src[(size_t) sel];
        if (sp.pathMode == migr::PathGesture) drawGesture (g, sel + 1, sourceColour (sel, t));
        else if (sp.pathMode != migr::PathFree)
            drawPath ({ sp.az, sp.el, sp.dist, prm.pathSize, prm.seed + sel * 17, prm.loopDrawn }, sp.pathMode, sourceColour (sel, t).withAlpha (0.85f));
    }

    // swarm
    if (prm.swarmOn)
        for (int k = 0; k < migr::kMaxAgents; ++k)
        {
            if (! e.viewAgentOn[(size_t) k].load()) continue;
            const auto s = proj (e.viewAgent[(size_t) k][0].load(), e.viewAgent[(size_t) k][1].load(), e.viewAgent[(size_t) k][2].load());
            if (! getLocalBounds().toFloat().contains (s)) continue;
            const int src = e.viewAgentSrc[(size_t) k].load();
            g.setColour ((src >= 0 ? sourceColour (src, t) : t.space).withAlpha (0.85f));
            g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre (s));
        }

    // listener
    {
        const auto c = proj (0, 0, 0), nose = proj (0, R * 0.06f, 0);
        g.setColour (t.panel);
        g.fillEllipse (Rectangle<float> (24, view == View::ThreeD ? 15.0f : 24.0f).withCentre (c));
        g.setColour (t.text);
        g.drawEllipse (Rectangle<float> (24, view == View::ThreeD ? 15.0f : 24.0f).withCentre (c), 1.5f);
        g.drawLine ({ c, nose }, 1.5f);
    }

    // sources: far ones first, each with a stem down to its shadow on the floor
    const bool hear = prm.leadOn || ! prm.swarmOn;
    float yaw, pitch;
    viewAngles (yaw, pitch);
    std::vector<std::pair<float, int>> order;
    for (int i = 0; i < migr::kMaxSources; ++i)
        if (e.viewSrcOn[(size_t) i].load())
        {
            const float x = e.viewSrc[(size_t) i][0].load(), y = e.viewSrc[(size_t) i][1].load(), z = e.viewSrc[(size_t) i][2].load();
            const float depth = (x * std::sin (yaw) + y * std::cos (yaw)) * std::cos (pitch) - z * std::sin (pitch);
            order.push_back ({ depth, i });
        }
    std::sort (order.begin(), order.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    for (auto& [depth, i] : order)
    {
        const float x = e.viewSrc[(size_t) i][0].load(), y = e.viewSrc[(size_t) i][1].load(), z = e.viewSrc[(size_t) i][2].load();
        const auto col = sourceColour (i, t).withMultipliedAlpha (hear ? 1.0f : 0.45f);
        const auto s = proj (x, y, z), floor = proj (x, y, 0.0f);
        const bool isSel = i == sel;
        if (view == View::ThreeD)
        {
            g.setColour (col.withAlpha (0.25f));
            g.fillEllipse (Rectangle<float> (20, 9).withCentre (floor));
        }
        Path stem; stem.startNewSubPath (floor); stem.lineTo (s);
        Path dashed; const float d2[] = { 3.0f, 3.0f };
        PathStrokeType (1.2f).createDashedStroke (dashed, stem, d2, 2);
        g.setColour (col.withAlpha (0.8f));
        g.fillPath (dashed);
        float az, el, d;
        Spatial::toDirection (x, y, z, az, el, d);
        if (isSel && view == View::ThreeD && std::abs (el) > 1.0f)
        {
            // the elevation: an arc from the floor up to the source, at its distance
            Path arc;
            const int steps = 24;
            for (int k = 0; k <= steps; ++k)
            {
                const float ee = el * (float) k / (float) steps * 0.0174533f;
                float px, py, pz;
                Spatial::toXYZ (az, ee * 57.2958f, d, px, py, pz);
                const auto q = proj (px, py, pz);
                if (k == 0) arc.startNewSubPath (q); else arc.lineTo (q);
            }
            g.setColour (col);
            g.strokePath (arc, PathStrokeType (2.0f));
        }
        g.setColour (col.withAlpha (isSel ? 0.25f : 0.12f));
        g.fillEllipse (Rectangle<float> (isSel ? 40.0f : 30.0f, isSel ? 40.0f : 30.0f).withCentre (s));
        const auto orb = Rectangle<float> (22, 22).withCentre (s);
        g.setColour (col);
        g.fillEllipse (orb);
        g.setColour (t.light ? Colours::white : t.bg);
        g.setFont (ctx.settings.mono (12.0f).boldened());
        g.drawText (String (i + 1), orb, Justification::centred);
        if (isSel)
        {
            g.setColour (t.text);
            g.drawEllipse (orb.expanded (5.0f), 1.5f);
            const String deg (CharPointer_UTF8 ("\xc2\xb0"));
            g.setColour (col);
            g.setFont (ctx.settings.mono (12.0f));
            g.drawText ("az " + String (roundToInt (az)) + deg + "  el " + String (roundToInt (el)) + deg + "  " + String (d, 1) + " m",
                        Rectangle<float> (s.x + 18, s.y - 22, 260, 16), Justification::left);
        }
    }

    g.setColour (t.dim);
    g.setFont (ctx.settings.body (12.5f));
    String legend;
    if (view == View::ThreeD) legend = "Drag: move on the floor  |  Shift-drag: height  |  Right-drag: turn the view  |  Double-click: reset view  |  Wheel: distance";
    else legend = "Drag: move sideways and up/down  |  Shift-drag: height  |  Wheel: distance";
    if (recordArmed && ! isCapturing()) legend = "Recording armed: hold the mouse and move  |  R: cancel";
    g.drawText (legend, getLocalBounds().removeFromBottom (24).reduced (14, 0), Justification::centredLeft);
    drawRecordBanner (g);
    focusRing (g, *this, t);
}

//==============================================================================
ElevationView::ElevationView (Ctx& c) : ctx (c)
{
    setWantsKeyboardFocus (true);
    setTitle ("Elevation");
    setDescription (describe ("elevation"));
    startTimerHz (15);
}

String ElevationView::paramId() const { return targetParam (ctx, "el"); }

void ElevationView::paint (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    auto r = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    const float cx = r.getCentreX(), base = r.getCentreY() + r.getHeight() * 0.1f;
    const float rad = r.getHeight() * 0.55f;
    g.setColour (t.line);
    g.drawLine (r.getX(), base, r.getRight(), base, 1.0f);
    Path arc;
    arc.addCentredArc (cx, base, rad * 2.2f, rad, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
    g.strokePath (arc, PathStrokeType (1.0f));
    g.setColour (t.text);
    g.drawEllipse (Rectangle<float> (14, 14).withCentre ({ cx, base }), 1.5f);
    const auto id = paramId();
    const float el = ctx.proc.apvts.getRawParameterValue (id)->load();
    const float a = el * 0.0174533f;
    const Point<float> s (cx + rad * 2.2f * std::cos (a), base - rad * std::sin (a));
    const auto col = ctx.selected >= 0 ? sourceColour (ctx.selected, t) : t.motion;
    g.setColour (col);
    g.fillEllipse (Rectangle<float> (12, 12).withCentre (s));
    g.setColour (t.dim);
    g.setFont (ctx.settings.display (11.0f));
    const String what = ctx.selected < 0 ? (id == "el" ? "PATH HEIGHT" : "FORMATION HEIGHT")
                      : (id == "formHeight" ? "FORMATION HEIGHT (SOURCE " + String (ctx.selected + 1) + " FOLLOWS IT)" : "SOURCE " + String (ctx.selected + 1) + " HEIGHT");
    g.drawText ("SIDE VIEW  -  " + what, r.removeFromTop (14), Justification::left);
    g.setFont (ctx.settings.mono (12.0f));
    g.setColour (col);
    g.drawText ((el > 0 ? "+" : "") + String (roundToInt (el)) + String (juce::CharPointer_UTF8 ("\xc2\xb0")),
                Rectangle<float> (s.x + 10, s.y - 18, 60, 14), Justification::left);
    focusRing (g, *this, t);
}

void ElevationView::setFrom (Point<float> pos)
{
    auto r = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    const float base = r.getCentreY() + r.getHeight() * 0.1f, rad = r.getHeight() * 0.55f;
    const float el = std::asin (jlimit (-1.0f, 1.0f, (base - pos.y) / rad)) * 57.2958f;
    if (auto* prm = ctx.proc.apvts.getParameter (paramId())) prm->setValueNotifyingHost (prm->convertTo0to1 (el));
}

void ElevationView::mouseDown (const MouseEvent& e) { if (auto* p = ctx.proc.apvts.getParameter (paramId())) p->beginChangeGesture(); setFrom (e.position); }
void ElevationView::mouseDrag (const MouseEvent& e) { setFrom (e.position); }
void ElevationView::mouseUp (const MouseEvent&)     { if (auto* p = ctx.proc.apvts.getParameter (paramId())) p->endChangeGesture(); }
void ElevationView::mouseEnter (const MouseEvent&)  { ctx.hint (describe ("elevation")); }

bool ElevationView::keyPressed (const KeyPress& k)
{
    float d = 0.0f;
    if (k.getKeyCode() == KeyPress::upKey) d = 5.0f;
    else if (k.getKeyCode() == KeyPress::downKey) d = -5.0f;
    else return false;
    if (k.getModifiers().isShiftDown()) d *= 0.2f;
    if (auto* p = ctx.proc.apvts.getParameter (paramId()))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (p->convertFrom0to1 (p->getValue()) + d));
        p->endChangeGesture();
    }
    return true;
}

//==============================================================================
// The source strip
class SourceButton : public Hinted<TextButton>
{
public:
    SourceButton (Ctx& c, int index) : ctx (c), i (index)
    {
        setWantsKeyboardFocus (true);
        setTitle (i < 0 ? "All sources (formation)" : "Source " + String (i + 1));
    }
    void paintButton (Graphics& g, bool over, bool) override
    {
        const auto& t = ctx.lnf.theme();
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool sel = ctx.selected == i;
        if (i < 0)
        {
            g.setColour (sel ? t.space : t.panel2);
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (sel ? (t.light ? Colours::white : t.bg) : t.text);
            g.setFont (ctx.settings.body (13.0f, true));
            g.drawText ("ALL", r, Justification::centred);
            if (hasKeyboardFocus (false)) { g.setColour (t.focus); g.drawRoundedRectangle (r, 5.0f, 2.0f); }
            return;
        }
        auto& a = ctx.proc.apvts;
        const int in = (int) a.getRawParameterValue (srcId (i, "in"))->load();
        const bool muted = a.getRawParameterValue (srcId (i, "mute"))->load() > 0.5f;
        const bool solo = a.getRawParameterValue (srcId (i, "solo"))->load() > 0.5f;
        const bool playing = ctx.proc.engine.viewSrcOn[(size_t) i].load();
        g.setColour (over ? t.panel2.brighter (0.06f) : t.panel2);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (sel ? t.text : t.line);
        g.drawRoundedRectangle (r, 5.0f, sel ? 2.0f : 1.0f);
        const float alpha = (in == 0 || ! playing) ? 0.4f : 1.0f;
        auto top = r.removeFromTop (r.getHeight() * 0.55f);
        g.setColour (sourceColour (i, t).withMultipliedAlpha (alpha));
        g.fillEllipse (Rectangle<float> (9, 9).withCentre ({ top.getCentreX() - 9.0f, top.getCentreY() + 2.0f }));
        g.setColour (t.text.withMultipliedAlpha (alpha));
        g.setFont (ctx.settings.mono (12.5f).boldened());
        g.drawText (String (i + 1), top.withTrimmedLeft (top.getWidth() * 0.5f - 2.0f).translated (0, 2), Justification::centredLeft);
        String sub = in == 0 ? "off" : migr::sourceInputNames()[in].replace ("In ", "").replace ("All inputs (mix)", "mix");
        if (muted) sub = "M";
        if (solo) sub = "S " + sub;
        g.setColour (muted ? t.warn : t.dim);
        g.setFont (ctx.settings.body (10.5f));
        g.drawText (sub, r, Justification::centredTop);
        if (hasKeyboardFocus (false)) { g.setColour (t.focus); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 5.0f, 2.0f); }
    }
private:
    Ctx& ctx;
    int i;
};

SourceStrip::SourceStrip (Ctx& c) : ctx (c)
{
    setTitle ("Sources");
    for (int i = -1; i < migr::kMaxSources; ++i)
    {
        auto* b = new SourceButton (ctx, i);
        buttons.add (b);
        b->onClick = [this, i] { if (ctx.select) ctx.select (i); };
        b->onHint = [this, i]
        {
            if (i < 0) ctx.hint ("All sources: the formation they move in, its centre and path, and the shared sound settings.");
            else ctx.hint ("Source " + String (i + 1) + ": its input, level, place in the formation or its own path. Dimmed = no signal yet or input off.");
        };
        addAndMakeVisible (b);
    }
    inputs.setTitle ("Input mapping");
    inputs.onClick = [this]
    {
        PopupMenu m;
        m.addItem ("One source per input (1 to 16)", [this] { ctx.proc.applyInputMap (0); });
        m.addItem ("One source per stereo pair (1-2, 3-4...)", [this] { ctx.proc.applyInputMap (1); });
        m.addItem ("All inputs in source 1", [this] { ctx.proc.applyInputMap (2); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (inputs));
    };
    addAndMakeVisible (inputs);
    count.setJustificationType (Justification::centredRight);
    addAndMakeVisible (count);
    startTimerHz (6);
}

void SourceStrip::timerCallback()
{
    auto& e = ctx.proc.engine;
    count.setFont (ctx.settings.body (12.5f));
    count.setColour (Label::textColourId, ctx.lnf.theme().dim);
    count.setText (String (e.viewActiveSources.load()) + " playing  |  " + String (e.viewHostInputs.load()) + " inputs", dontSendNotification);
    for (int k = 1; k < buttons.size(); ++k)
        buttons[k]->setDescription (e.viewSrcOn[(size_t) k - 1].load() ? "playing" : "silent or off");
    repaint();
}

void SourceStrip::resized()
{
    auto r = getLocalBounds().reduced (12, 7);
    count.setBounds (r.removeFromRight (150));
    inputs.setBounds (r.removeFromRight (90).reduced (2, 6));
    r.removeFromRight (8);
    buttons[0]->setBounds (r.removeFromLeft (48).reduced (2, 0));
    r.removeFromLeft (4);
    const int w = r.getWidth() / migr::kMaxSources;
    for (int k = 1; k < buttons.size(); ++k) buttons[k]->setBounds (r.removeFromLeft (w).reduced (2, 0));
}

void SourceStrip::paint (Graphics&) {}

//==============================================================================
Meters::Meters (Ctx& c) : ctx (c)
{
    setTitle ("Output meters");
    setDescription (describe ("meters"));
    startTimerHz (30);
}

void Meters::timerCallback()
{
    auto& e = ctx.proc.engine;
    for (int ch = 0; ch < Spatial::maxChannels; ++ch)
        level[(size_t) ch] = jmax (e.meters[(size_t) ch].load(), level[(size_t) ch] * 0.85f);
    repaint();
}

void Meters::mouseEnter (const MouseEvent&) { ctx.hint (describe ("meters")); }

void Meters::paint (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    auto& e = ctx.proc.engine;
    const int n = jlimit (1, Spatial::maxChannels, jmin (e.viewOutChannels.load(), e.viewHostChannels.load()));
    auto r = getLocalBounds().toFloat();
    g.setColour (t.dim);
    g.setFont (ctx.settings.display (10.5f));
    g.drawText ("OUTPUT  " + String (n) + " CH", r.removeFromTop (14), Justification::left);
    const float bw = jmin (12.0f, r.getWidth() / (float) n);
    for (int ch = 0; ch < n; ++ch)
    {
        const float db = Decibels::gainToDecibels (level[(size_t) ch], -60.0f);
        const float hgt = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * r.getHeight();
        auto bar = Rectangle<float> (r.getX() + bw * (float) ch, r.getBottom() - hgt, bw - 2.0f, hgt);
        g.setColour (db > -3.0f ? t.motion : t.space);
        g.fillRect (bar);
        g.setColour (t.line);
        g.drawRect (Rectangle<float> (r.getX() + bw * (float) ch, r.getY(), bw - 2.0f, r.getHeight()), 0.5f);
    }
}

//==============================================================================
LayoutView::LayoutView (Ctx& c) : ctx (c) { startTimerHz (4); setTitle ("Speaker layout"); }

void LayoutView::timerCallback()
{
    if (ctx.proc.activeLayout() != shown) { shown = ctx.proc.activeLayout(); repaint(); }
}

void LayoutView::paint (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    auto* L = ctx.proc.activeLayout();
    auto r = getLocalBounds().toFloat().reduced (10.0f);
    g.setColour (t.dim);
    g.setFont (ctx.settings.display (12.5f));
    g.drawText (L ? String (L->name).toUpperCase() : String(), r.removeFromTop (20), Justification::left);
    if (L == nullptr) return;
    const float s = jmin (r.getWidth(), r.getHeight());
    auto sq = r.withSizeKeepingCentre (s, s);
    const auto c = sq.getCentre();
    const float rad = s * 0.45f;
    g.setColour (t.line);
    for (float f : { 0.5f, 1.0f }) g.drawEllipse (Rectangle<float> (rad * 2 * f, rad * 2 * f).withCentre (c), 1.0f);
    g.setColour (t.text);
    g.drawEllipse (Rectangle<float> (18, 18).withCentre (c), 1.5f);

    if (L->kind == Spatial::Kind::ambisonics)
    {
        g.setColour (t.text);
        g.setFont (ctx.settings.body (14.0f));
        g.drawFittedText ("Ambisonics: " + String (L->outChannels) + " channels, AmbiX (ACN, SN3D).\n"
                          "No speakers here: add a decoder after Migrations\n(binaural, or your speaker layout).",
                          sq.reduced (20).toNearestInt(), Justification::centred, 4);
        return;
    }
    g.setFont (ctx.settings.mono (10.5f));
    for (size_t i = 0; i < L->speakers.size(); ++i)
    {
        const auto& sp = L->speakers[i];
        const float rr = rad * std::cos (sp.el * 0.0174533f);
        const Point<float> q (c.x + rr * std::sin (sp.az * 0.0174533f), c.y - rr * std::cos (sp.az * 0.0174533f));
        auto box = Rectangle<float> (16, 16).withCentre (q);
        g.setColour (L->kind == Spatial::Kind::binaural ? t.dim : t.space);
        if (sp.el < -5.0f) g.fillRoundedRectangle (box, 2.0f); else g.drawRoundedRectangle (box, 2.0f, 1.5f);
        if (L->kind != Spatial::Kind::binaural && L->speakers.size() <= 64)
        {
            g.setColour (t.text);
            g.drawText (String (L->busChannel[i] + 1), box.translated (0, -14), Justification::centred);
        }
    }
    if (L->kind == Spatial::Kind::binaural)
    {
        g.setColour (t.text);
        g.setFont (ctx.settings.body (13.0f));
        g.drawText ("32 virtual speakers rendered to your headphones", sq.removeFromBottom (24), Justification::centred);
    }
}

//==============================================================================
SpeakerTable::SpeakerTable (Ctx& c) : ctx (c)
{
    table.setModel (this);
    auto& h = table.getHeader();
    int id = 1;
    for (auto [name, w] : { std::pair<const char*, int> { "CH", 50 }, { "NAME", 70 }, { "AZ", 70 }, { "EL", 60 }, { "DIST", 70 }, { "TRIM", 70 } })
        h.addColumn (name, id++, w, 40, 120, TableHeaderComponent::notSortable);
    table.setRowHeight (22);
    table.setTitle ("Speakers");
    addAndMakeVisible (table);
    startTimerHz (4);
}

void SpeakerTable::timerCallback()
{
    auto* L = ctx.proc.activeLayout();
    if (L == shown) return;
    shown = L;
    rows.clear();
    if (L != nullptr && (L->kind == Spatial::Kind::speakers || L->kind == Spatial::Kind::stereo))
    {
        std::map<int, Spatial::Speaker> custom;
        for (auto& s : ctx.proc.customSpeakers()) custom[s.channel] = s;
        for (size_t i = 0; i < L->speakers.size(); ++i)
        {
            const auto& s = L->speakers[i];
            const int ch = L->busChannel[i];
            float dist = 0.0f, trim = 0.0f;
            if (L->name == ctx.proc.customName().toStdString() && custom.count (ch)) { dist = custom[ch].distance; trim = custom[ch].trimDb; }
            rows.push_back ({ ch + 1, String (s.name), s.az, s.el, dist, trim, false });
        }
        if (L->lfeChannel >= 0) rows.push_back ({ L->lfeChannel + 1, "LFE", 0, 0, 0, 0, true });
        std::sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.ch < b.ch; });
    }
    table.updateContent();
    table.repaint();
}

void SpeakerTable::paintRowBackground (Graphics& g, int row, int, int, bool selected)
{
    const auto& t = ctx.lnf.theme();
    g.fillAll (selected ? t.space.withAlpha (0.2f) : (row % 2 ? t.panel : t.panel2));
}

void SpeakerTable::paintCell (Graphics& g, int row, int col, int w, int h, bool)
{
    if (row >= (int) rows.size()) return;
    const auto& t = ctx.lnf.theme();
    const auto& r = rows[(size_t) row];
    String s;
    const auto deg = String (juce::CharPointer_UTF8 ("\xc2\xb0"));
    switch (col)
    {
        case 1: s = String (r.ch); break;
        case 2: s = r.name; break;
        case 3: s = r.lfe ? "-" : String (r.az, 1) + deg; break;
        case 4: s = r.lfe ? "-" : String (r.el, 1) + deg; break;
        case 5: s = r.dist > 0 ? String (r.dist, 2) + " m" : "-"; break;
        case 6: s = r.dist > 0 ? String (r.trim, 1) + " dB" : "-"; break;
        default: break;
    }
    g.setColour (t.text);
    g.setFont (ctx.settings.mono (12.0f));
    g.drawText (s, 6, 0, w - 8, h, Justification::centredLeft);
}

//==============================================================================
Overlay::Overlay (Ctx& c, const String& t) : ctx (c), title (t)
{
    setWantsKeyboardFocus (true);
    setTitle (t);
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
}

void Overlay::paint (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    g.fillAll (Colours::black.withAlpha (0.6f));
    g.setColour (t.panel);
    g.fillRoundedRectangle (body.toFloat(), 8.0f);
    g.setColour (t.line);
    g.drawRoundedRectangle (body.toFloat(), 8.0f, 1.0f);
    g.setColour (t.text);
    g.setFont (ctx.settings.display (20.0f));
    g.drawText (title, body.reduced (24, 18).removeFromTop (28), Justification::left);
}

void Overlay::resized()
{
    body = getLocalBounds().withSizeKeepingCentre (700, 520);
    close.setBounds (body.getRight() - 110, body.getY() + 16, 90, 32);
}

//==============================================================================
namespace
{
    // A table cell you can type in: numbers are checked and clamped, names kept short.
    class CellEditor : public Label
    {
    public:
        CellEditor() { setEditable (true, true, false); setJustificationType (Justification::centredRight); }
        std::function<void (const String&)> onCommit;
        void textWasEdited() override { if (onCommit) onCommit (getText()); }
    };
    class CellButton : public TextButton
    {
    public:
        using TextButton::TextButton;
    };
    class CellToggle : public ToggleButton {};

    enum SpkCol { cOut = 1, cName, cAz, cEl, cDist, cDelay, cGain, cLfe, cPing, cDel };
}

SpeakerEditor::SpeakerEditor (Ctx& c) : Overlay (c, "Your speakers")
{
    auto& h = table.getHeader();
    h.addColumn ("Out", cOut, 50);
    h.addColumn ("Name", cName, 120);
    h.addColumn ("Azimuth", cAz, 76);
    h.addColumn ("Elevation", cEl, 76);
    h.addColumn ("Distance m", cDist, 84);
    h.addColumn ("Delay ms", cDelay, 76);
    h.addColumn ("Trim dB", cGain, 70);
    h.addColumn ("LFE", cLfe, 44);
    h.addColumn ("", cPing, 56);
    h.addColumn ("", cDel, 40);
    table.setModel (this);
    table.setRowHeight (28);
    table.setTitle ("Speakers");
    table.setColour (ListBox::backgroundColourId, ctx.lnf.theme().bg);
    addAndMakeVisible (table);

    for (auto* b : { &add, &ring, &dome, &startFrom, &importB, &exportB, &apply, &revert })
        addAndMakeVisible (b);
    addAndMakeVisible (manual);
    nameLabel.setText ("Name", dontSendNotification);
    addAndMakeVisible (nameLabel);
    name.setTitle ("Layout name");
    addAndMakeVisible (name);
    check.setJustificationType (Justification::topLeft);
    check.setFont (ctx.settings.body (13.0f));
    addAndMakeVisible (check);
    manual.setTooltip ("Off: delays and gains are set from the distances (all speakers aligned to the farthest). On: you set them.");

    add.onClick = [this]
    {
        if (sp.size() >= 64) return;
        Spatial::Speaker s; s.channel = nextChannel(); s.az = 0; s.el = 0; s.distance = sp.empty() ? 2.0f : sp.back().distance;
        if (manual.getToggleState()) s.delayMs = 0.0f;
        sp.push_back (s); changed();
    };
    ring.onClick = [this]
    {
        PopupMenu m;
        for (int n : { 4, 5, 6, 8, 10, 12, 16, 24 }) m.addItem (n, String (n) + " speakers at ear level");
        m.addSeparator();
        for (int n : { 4, 6, 8 }) m.addItem (100 + n, String (n) + " speakers at +45 degrees");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&ring), [this] (int r)
        {
            if (r > 0 && r < 100) addRing (r, 0.0f);
            else if (r > 100) addRing (r - 100, 45.0f);
        });
    };
    dome.onClick = [this]
    {
        PopupMenu m;
        m.addItem (1, "8 + 4 (ring and 4 above)");
        m.addItem (2, "12 + 6 + 1 (two rings and the top)");
        m.addItem (3, "16 + 8 + 1");
        m.addItem (4, "8 + 8 + 4 + 1 (one ring below ear level)");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&dome), [this] (int r)
        {
            if (r == 1) { addRing (8, 0); addRing (4, 45); }
            if (r == 2) { addRing (12, 0); addRing (6, 45); addRing (1, 90); }
            if (r == 3) { addRing (16, 0); addRing (8, 45); addRing (1, 90); }
            if (r == 4) { addRing (8, -30); addRing (8, 0); addRing (4, 45); addRing (1, 90); }
        });
    };
    startFrom.onClick = [this]
    {
        PopupMenu m;
        m.addItem (1, "The current output layout");
        m.addItem (2, "Empty");
        for (int i = 2; i < Spatial::outputCustom; ++i)
            if (auto L = Spatial::build (i, false); L != nullptr && L->kind == Spatial::Kind::speakers)
                m.addItem (10 + i, Spatial::outputNames[i]);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&startFrom), [this] (int r)
        {
            if (r == 0) return;
            const Spatial::Layout* L = nullptr;
            std::shared_ptr<const Spatial::Layout> keep;
            if (r == 1) L = ctx.proc.activeLayout();
            if (r >= 10) { keep = Spatial::build (r - 10, false); L = keep.get(); name.setText (Spatial::outputNames[r - 10]); }
            sp.clear();
            if (L != nullptr && (L->kind == Spatial::Kind::speakers || L->kind == Spatial::Kind::stereo))
            {
                for (auto s : L->speakers) { if (s.distance <= 0.0f) s.distance = 2.0f; sp.push_back (s); }
                if (L->lfeChannel >= 0) { Spatial::Speaker l; l.lfe = true; l.channel = L->lfeChannel; l.name = "LFE"; sp.push_back (l); }
            }
            std::sort (sp.begin(), sp.end(), [] (auto& a, auto& b) { return a.channel < b.channel; });
            setManual (false);
            changed();
        });
    };
    importB.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Import a speaker layout (Migrations or IEM JSON)", File(), "*.json");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (! f.existsAsFile() || f.getSize() > 1000000) return;
            std::vector<Spatial::Speaker> in; std::string nm, err;
            if (! Spatial::parseLayoutJson (f.loadFileAsString().toStdString(), in, nm, err)) { check.setText ("Could not import: " + String (err), dontSendNotification); return; }
            sp = in;
            name.setText (nm.empty() ? f.getFileNameWithoutExtension() : String (nm));
            bool man = false; for (auto& s : sp) if (s.delayMs >= 0.0f) man = true;
            manual.setToggleState (man, dontSendNotification);
            changed();
        });
    };
    exportB.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Export the speaker layout", File(), "*.json");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == File()) return;
            f.withFileExtension ("json").replaceWithText (Spatial::layoutToJson (sp, name.getText().toStdString()));
        });
    };
    apply.onClick = [this]
    {
        String err;
        if (ctx.proc.setCustomLayout (sp, name.getText(), err)) { ctx.hint ("Speakers applied: the output now uses " + name.getText() + "."); changed(); }
        else check.setText ("Not applied: " + err, dontSendNotification);
    };
    revert.onClick = [this] { load(); };
    manual.onClick = [this] { setManual (manual.getToggleState()); };
    load();
}

void SpeakerEditor::load()
{
    sp = ctx.proc.customSpeakers();
    name.setText (ctx.proc.customName().isEmpty() ? String ("My speakers") : ctx.proc.customName());
    if (sp.empty())
        if (auto* L = ctx.proc.activeLayout(); L != nullptr && (L->kind == Spatial::Kind::speakers || L->kind == Spatial::Kind::stereo))
        {
            // nothing of your own yet: start from the speakers in use
            for (auto s : L->speakers) { if (s.distance <= 0.0f) s.distance = 2.0f; sp.push_back (s); }
            if (L->lfeChannel >= 0) { Spatial::Speaker l; l.lfe = true; l.channel = L->lfeChannel; l.name = "LFE"; sp.push_back (l); }
            std::sort (sp.begin(), sp.end(), [] (auto& a, auto& b) { return a.channel < b.channel; });
            name.setText (String (L->name));
        }
    bool man = false;
    for (auto& s : sp) if (s.delayMs >= 0.0f && ! s.lfe) man = true;
    manual.setToggleState (man, dontSendNotification);
    changed();
}

int SpeakerEditor::nextChannel() const
{
    std::set<int> used;
    for (auto& s : sp) used.insert (s.channel);
    for (int c = 0; c < Spatial::maxChannels; ++c) if (used.count (c) == 0) return c;
    return 0;
}

void SpeakerEditor::addRing (int n, float el)
{
    const float d = sp.empty() ? 2.0f : sp.back().distance;
    for (int i = 0; i < n && sp.size() < 64; ++i)
    {
        Spatial::Speaker s;
        s.channel = nextChannel();
        s.el = el;
        s.az = n == 1 ? 0.0f : std::fmod (360.0f * (float) i / (float) n + (n % 2 == 0 ? 180.0f / (float) n : 0.0f) + 180.0f, 360.0f) - 180.0f;
        s.distance = d;
        if (manual.getToggleState()) s.delayMs = 0.0f;
        sp.push_back (s);
    }
    changed();
}

void SpeakerEditor::setManual (bool on)
{
    manual.setToggleState (on, dontSendNotification);
    float far = 0.0f;
    for (auto& s : sp) if (! s.lfe) far = jmax (far, s.distance);
    for (auto& s : sp)
    {
        if (s.lfe) { s.delayMs = -1.0f; continue; }
        // start from what the automatic mode would do, so switching changes nothing until you edit
        if (on) { s.delayMs = (far - s.distance) / 343.0f * 1000.0f; s.trimDb += 20.0f * std::log10 (jmax (0.01f, s.distance / jmax (0.01f, far))); }
        else    { s.trimDb = 0.0f; s.delayMs = -1.0f; }
    }
    changed();
}

void SpeakerEditor::updateColumns()
{
    auto& h = table.getHeader();
    h.setColumnVisible (cDelay, manual.getToggleState());
    h.setColumnVisible (cGain, manual.getToggleState());
}

// After any edit: refresh the table and the check.
void SpeakerEditor::changed()
{
    updateColumns();
    table.updateContent();
    table.repaint();
    std::string err;
    auto test = Spatial::buildCustom (sp, name.getText().toStdString(), err);
    String c;
    int real = 0, above = 0, below = 0, lfe = 0;
    float dmin = 1e9f, dmax = 0.0f;
    for (auto& s : sp)
    {
        if (s.lfe) { ++lfe; continue; }
        if (s.imaginary) continue;
        ++real;
        if (s.el > 5.0f) ++above;
        if (s.el < -5.0f) ++below;
        dmin = jmin (dmin, s.distance); dmax = jmax (dmax, s.distance);
    }
    if (test == nullptr) c << "X  " << String (err) << "\n";
    else c << "OK  " << real << " speakers" << (lfe ? " + LFE" : "") << ", outputs 1 to " << test->outChannels << "\n";
    if (real > 0)
    {
        if (above == 0) c << "Flat: sounds above or below are folded onto the ring.\n";
        else c << "Height: " << above << " speaker" << (above > 1 ? "s" : "") << " above ear level" << (below ? ", " + String (below) + " below." : ". Nothing below: sounds under 0 degrees are folded up.") << "\n";
    }
    if (real > 0 && dmax - dmin > 0.05f)
        c << (manual.getToggleState() ? "Delays and gains: manual." : "Distances differ: delays and gains are aligned to the farthest speaker (" + String (dmax, 2) + " m).") << "\n";
    if (ctx.proc.customSpeakers().empty() || ctx.proc.customName() != name.getText()) c << "Not applied yet.";
    check.setText (c, dontSendNotification);
    repaint();
}

void SpeakerEditor::paintRowBackground (Graphics& g, int row, int, int, bool)
{
    const auto& t = ctx.lnf.theme();
    g.fillAll (row == dragSpeaker ? t.space.withAlpha (0.18f) : (row % 2 ? t.bg : t.panel.interpolatedWith (t.bg, 0.5f)));
}

Component* SpeakerEditor::refreshComponentForCell (int row, int col, bool, Component* existing)
{
    delete existing;
    if (row < 0 || row >= (int) sp.size()) return nullptr;
    SafePointer<SpeakerEditor> self (this);
    auto& s = sp[(size_t) row];
    const auto& t = ctx.lnf.theme();
    auto num = [&] (float v, int dec, std::function<void (float)> set) -> Component*
    {
        auto* e = new CellEditor();
        e->setText (String (v, dec), dontSendNotification);
        e->setFont (ctx.settings.mono (12.5f));
        e->setColour (Label::textColourId, t.text);
        e->setColour (Label::outlineColourId, t.line);
        e->onCommit = [self, set] (const String& txt)
        {
            const float v = txt.retainCharacters ("-0123456789.").getFloatValue();
            if (std::isfinite (v)) set (v);
            MessageManager::callAsync ([self] { if (self != nullptr) self->changed(); });
        };
        return e;
    };
    switch (col)
    {
        case cOut:  return num ((float) s.channel + 1.0f, 0, [this, row] (float v) { sp[(size_t) row].channel = jlimit (0, Spatial::maxChannels - 1, (int) v - 1); });
        case cName:
        {
            auto* e = new CellEditor();
            e->setJustificationType (Justification::centredLeft);
            e->setText (String (s.name), dontSendNotification);
            e->setColour (Label::textColourId, t.text);
            e->setColour (Label::outlineColourId, t.line);
            e->onCommit = [this, row] (const String& txt) { sp[(size_t) row].name = txt.substring (0, 20).toStdString(); };
            return e;
        }
        case cAz:    if (s.lfe) return nullptr; return num (s.az, 1, [this, row] (float v) { sp[(size_t) row].az = std::fmod (v + 540.0f, 360.0f) - 180.0f; });
        case cEl:    if (s.lfe) return nullptr; return num (s.el, 1, [this, row] (float v) { sp[(size_t) row].el = jlimit (-90.0f, 90.0f, v); });
        case cDist:  if (s.lfe) return nullptr; return num (s.distance, 2, [this, row] (float v) { sp[(size_t) row].distance = jlimit (0.1f, 100.0f, v); });
        case cDelay: if (s.lfe) return nullptr; return num (jmax (0.0f, s.delayMs), 2, [this, row] (float v) { sp[(size_t) row].delayMs = jlimit (0.0f, 300.0f, v); });
        case cGain:  return num (s.trimDb, 1, [this, row] (float v) { sp[(size_t) row].trimDb = jlimit (-24.0f, 12.0f, v); });
        case cLfe:
        {
            auto* b = new CellToggle();
            b->setToggleState (s.lfe, dontSendNotification);
            b->setTitle ("LFE");
            b->onClick = [self, row, b]
            {
                if (self == nullptr || row >= (int) self->sp.size()) return;
                self->sp[(size_t) row].lfe = b->getToggleState();
                MessageManager::callAsync ([self] { if (self != nullptr) self->changed(); });
            };
            return b;
        }
        case cPing:
        {
            auto* b = new CellButton ("Ping");
            b->setTitle ("Play a test noise on output " + String (s.channel + 1));
            b->onClick = [this, row] { ctx.proc.engine.ping (sp[(size_t) row].channel); };
            return b;
        }
        case cDel:
        {
            auto* b = new CellButton ("X");
            b->setTitle ("Remove this speaker");
            b->onClick = [self, row]
            {
                MessageManager::callAsync ([self, row]
                {
                    if (self == nullptr || row >= (int) self->sp.size()) return;
                    self->sp.erase (self->sp.begin() + row);
                    self->changed();
                });
            };
            return b;
        }
        default: return nullptr;
    }
}

Point<float> SpeakerEditor::previewPoint (const Spatial::Speaker& s) const
{
    const auto r = previewArea.toFloat().reduced (20);
    const float k = jmin (r.getWidth(), r.getHeight()) * 0.42f;
    const float yaw = -0.25f, pitch = 0.77f;       // from behind and above, slightly turned: no speakers hide each other
    const float a = s.az * 0.0174533f, e = s.el * 0.0174533f;
    const float x = std::sin (a) * std::cos (e), y = std::cos (a) * std::cos (e), z = std::sin (e);
    const float xp = x * std::cos (yaw) - y * std::sin (yaw), yp = x * std::sin (yaw) + y * std::cos (yaw);
    return { r.getCentreX() + k * xp, r.getCentreY() + k * 0.25f - k * (z * std::cos (pitch) + yp * std::sin (pitch)) };
}

void SpeakerEditor::paint (Graphics& g)
{
    Overlay::paint (g);
    const auto& t = ctx.lnf.theme();
    g.setColour (t.bg);
    g.fillRoundedRectangle (previewArea.toFloat(), 6.0f);
    Spatial::Speaker probe;
    // floor ring and the +45 degree ring
    for (float el : { 0.0f, 45.0f })
    {
        Path ring;
        for (int i = 0; i <= 72; ++i)
        {
            probe.az = (float) i * 5.0f; probe.el = el;
            const auto q = previewPoint (probe);
            if (i == 0) ring.startNewSubPath (q); else ring.lineTo (q);
        }
        g.setColour (el == 0.0f ? t.line : t.space.withAlpha (0.2f));
        g.strokePath (ring, PathStrokeType (1.0f));
    }
    probe.az = 0; probe.el = 0;
    const auto front = previewPoint (probe);
    g.setColour (t.dim);
    g.setFont (ctx.settings.display (10.0f));
    g.drawText ("FRONT", Rectangle<float> (front.x - 30, front.y - 22, 60, 12), Justification::centred);
    probe.az = 0; probe.el = -90.0f;
    // listener
    {
        Spatial::Speaker c; c.el = 0; c.az = 0;
        const auto r = previewArea.toFloat().reduced (20);
        const float k = jmin (r.getWidth(), r.getHeight()) * 0.42f;
        const Point<float> o (r.getCentreX(), r.getCentreY() + k * 0.25f);
        g.setColour (t.text);
        g.drawEllipse (Rectangle<float> (16, 10).withCentre (o), 1.2f);
    }
    g.setFont (ctx.settings.mono (10.0f));
    for (int i = 0; i < (int) sp.size(); ++i)
    {
        const auto& s = sp[(size_t) i];
        if (s.lfe) continue;
        const auto q = previewPoint (s);
        const Colour col = i == dragSpeaker ? t.space : (s.el > 5.0f ? Colour (0xffc9b6ff) : t.text);
        auto box = Rectangle<float> (11, 11).withCentre (q);
        g.setColour (s.imaginary ? t.bg : t.panel);
        g.fillRoundedRectangle (box, 2.0f);
        g.setColour (col);
        g.drawRoundedRectangle (box, 2.0f, 1.4f);
        g.drawText (String (s.channel + 1), Rectangle<float> (q.x - 20, q.y - 20, 40, 12), Justification::centred);
    }
    g.setColour (t.dim);
    g.setFont (ctx.settings.body (12.0f));
    g.drawText ("Drag a speaker: left / right turns it, up / down raises it", previewArea.toFloat().removeFromBottom (18), Justification::centred);
}

void SpeakerEditor::mouseDown (const MouseEvent& e)
{
    dragSpeaker = -1;
    if (! previewArea.contains (e.getPosition())) return;
    float best = 12.0f;
    for (int i = 0; i < (int) sp.size(); ++i)
    {
        if (sp[(size_t) i].lfe) continue;
        const float d = previewPoint (sp[(size_t) i]).getDistanceFrom (e.position);
        if (d < best) { best = d; dragSpeaker = i; }
    }
    if (dragSpeaker >= 0) { dragAz0 = sp[(size_t) dragSpeaker].az; dragEl0 = sp[(size_t) dragSpeaker].el; }
    repaint();
}

void SpeakerEditor::mouseDrag (const MouseEvent& e)
{
    if (dragSpeaker < 0) return;
    auto& s = sp[(size_t) dragSpeaker];
    float az = dragAz0 + (float) e.getDistanceFromDragStartX() * 0.6f;
    az = std::fmod (az + 540.0f, 360.0f) - 180.0f;
    s.az = std::round (az);
    s.el = std::round (jlimit (-90.0f, 90.0f, dragEl0 - (float) e.getDistanceFromDragStartY() * 0.5f));
    table.updateContent();
    table.repaintRow (dragSpeaker);
    repaint (previewArea);
}

void SpeakerEditor::mouseUp (const MouseEvent&)
{
    if (dragSpeaker >= 0) { dragSpeaker = -1; changed(); }
}

void SpeakerEditor::resized()
{
    Overlay::resized();
    body = getLocalBounds().reduced (30, 24);
    close.setBounds (body.getRight() - 110, body.getY() + 16, 90, 32);
    auto r = body.reduced (24, 18);
    r.removeFromTop (44);
    auto right = r.removeFromRight (360);
    r.removeFromRight (16);
    auto tools = r.removeFromTop (34);
    for (auto* b : { &add, &ring, &dome, &startFrom })
        b->setBounds (tools.removeFromLeft (b == &add ? 120 : 96).reduced (3, 0));
    exportB.setBounds (tools.removeFromRight (90).reduced (3, 0));
    importB.setBounds (tools.removeFromRight (90).reduced (3, 0));
    r.removeFromTop (8);
    auto nm = r.removeFromTop (30);
    nameLabel.setBounds (nm.removeFromLeft (50));
    name.setBounds (nm.removeFromLeft (260));
    r.removeFromTop (8);
    auto bottom = r.removeFromBottom (30);
    manual.setBounds (bottom.removeFromLeft (320));
    table.setBounds (r);
    previewArea = right.removeFromTop (jmin (320, right.getHeight() / 2 + 40));
    right.removeFromTop (10);
    auto act = right.removeFromBottom (34);
    apply.setBounds (act.removeFromLeft (170).reduced (3, 0));
    revert.setBounds (act.removeFromLeft (100).reduced (3, 0));
    check.setBounds (right.reduced (2, 4));
}

//==============================================================================
namespace
{
    // One slot of the matrix: on / LFO, destination (menu), amount, phase spread, live output.
    class SlotRow : public Component
    {
    public:
        SlotRow (Ctx& c, int n) : ctx (c), slot (n)
        {
            const String id = "mod" + String (n + 1);
            auto* lp = dynamic_cast<AudioParameterChoice*> (paramOf (c, id + "lfo"));
            if (lp) for (int i = 0; i < lp->choices.size(); ++i) lfo.addItem (lp->choices[i], i + 1);
            lfo.setTitle ("Slot " + String (n + 1) + " source");
            lfoAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (c.proc.apvts, id + "lfo", lfo);
            destP = paramOf (c, id + "dest");
            dest.setTitle ("Slot " + String (n + 1) + " destination");
            dest.onClick = [this] { showMenu(); };
            for (auto* sl : { &amount, &spread })
            {
                sl->setSliderStyle (Slider::LinearHorizontal);
                sl->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
            }
            amount.setTitle ("Slot " + String (n + 1) + " amount");
            spread.setTitle ("Slot " + String (n + 1) + " phase spread");
            amount.setDoubleClickReturnValue (true, 0.0);
            spread.setDoubleClickReturnValue (true, 1.0);
            amountAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (c.proc.apvts, id + "amt", amount);
            spreadAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (c.proc.apvts, id + "spread", spread);
            amount.onValueChange = [this] { repaint(); };
            for (auto* comp : std::initializer_list<Component*> { &lfo, &dest, &amount, &spread }) addAndMakeVisible (comp);
            refresh();
        }
        void refresh()
        {
            const int d = destP ? roundToInt (destP->convertFrom0to1 (destP->getValue())) : 0;
            if (d != shownDest)
            {
                shownDest = d;
                dest.setButtonText (d == 0 ? String ("Choose a destination...") : migr::modDestName (d));
                spread.setEnabled (d >= migr::kModAllBase && d < migr::kModSrcBase);
                spread.setAlpha (spread.isEnabled() ? 1.0f : 0.3f);
            }
            const float v = ctx.proc.engine.viewSlot[(size_t) slot].load();
            if (std::abs (v - live) > 1e-3f) { live = v; repaint (meter); }
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (0, 2);
            r.removeFromLeft (26);
            lfo.setBounds (r.removeFromLeft (92));
            r.removeFromLeft (6);
            dest.setBounds (r.removeFromLeft (220));
            r.removeFromLeft (6);
            meter = r.removeFromRight (46).reduced (4, 6);
            spread.setBounds (r.removeFromRight (84));
            amountLabel = r.removeFromRight (50);
            amount.setBounds (r);
        }
        void paint (Graphics& g) override
        {
            const auto& t = ctx.lnf.theme();
            g.setColour (t.dim);
            g.setFont (ctx.settings.mono (12.0f));
            g.drawText (String (slot + 1), Rectangle<int> (0, 0, 24, getHeight()), Justification::centred);
            g.setColour (t.text);
            g.drawText (String (roundToInt (amount.getValue() * 100.0)) + " %", amountLabel, Justification::centredRight);
            g.setColour (t.bg);
            g.fillRoundedRectangle (meter.toFloat(), 3.0f);
            const float mid = (float) meter.getCentreX();
            const float x = mid + live * (float) meter.getWidth() * 0.5f;
            g.setColour (Colour (0xffffa24c));
            g.fillRect (Rectangle<float> (jmin (mid, x), (float) meter.getY(), std::abs (x - mid) + 1.0f, (float) meter.getHeight()));
        }
    private:
        Ctx& ctx;
        int slot;
        ComboBox lfo;
        TextButton dest;
        Slider amount, spread;
        RangedAudioParameter* destP = nullptr;
        std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> lfoAtt;
        std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> amountAtt, spreadAtt;
        Rectangle<int> meter, amountLabel;
        int shownDest = -1;
        float live = 0.0f;
        void setDest (int d)
        {
            if (destP == nullptr) return;
            destP->beginChangeGesture();
            destP->setValueNotifyingHost (destP->convertTo0to1 ((float) d));
            destP->endChangeGesture();
            refresh();
        }
        void showMenu()
        {
            PopupMenu m;
            m.addItem (1000, "None");
            String group; PopupMenu sub;
            auto flush = [&] { if (group.isNotEmpty()) m.addSubMenu (group, sub); sub = PopupMenu(); };
            for (int g = 0; g < migr::numModGlobal; ++g)
            {
                const auto info = migr::modGlobalInfo (g);
                if (group != info.group) { flush(); group = info.group; }
                sub.addItem (1 + g, info.name, true, shownDest == 1 + g);
            }
            flush(); group = {};
            PopupMenu all;
            for (int f = 0; f < migr::numModSrcFields; ++f) all.addItem (migr::kModAllBase + f, migr::modSrcInfo (f).name, true, shownDest == migr::kModAllBase + f);
            m.addSubMenu ("All sources (phase spread)", all);
            PopupMenu srcs;
            for (int i = 0; i < migr::kMaxSources; ++i)
            {
                PopupMenu one;
                for (int f = 0; f < migr::numModSrcFields; ++f)
                {
                    const int d = migr::kModSrcBase + i * migr::numModSrcFields + f;
                    one.addItem (d, migr::modSrcInfo (f).name, true, shownDest == d);
                }
                srcs.addSubMenu ("Source " + String (i + 1), one);
            }
            m.addSubMenu ("One source", srcs);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (&dest), [sp = SafePointer<SlotRow> (this)] (int r)
            {
                if (sp == nullptr || r == 0) return;
                sp->setDest (r == 1000 ? 0 : r);
            });
        }
    };
}

ModPanel::ModPanel (Ctx& c) : ctx (c)
{
    setTitle ("Modulation");
    for (int n = 0; n < migr::kModSlots; ++n) addAndMakeVisible (slots.add (new SlotRow (c, n)));
    rebuildEditor();
    startTimerHz (30);
}

ModPanel::~ModPanel() { stopTimer(); }

Rectangle<int> ModPanel::tile (int k) const
{
    const int w = tilesArea.getWidth() / 4, h = tilesArea.getHeight() / 4;
    return { tilesArea.getX() + (k % 4) * w, tilesArea.getY() + (k / 4) * h, w, h };
}

void ModPanel::rebuildEditor()
{
    lfoKey = selected * 2 + (ctx.proc.apvts.getRawParameterValue ("lfo" + String (selected + 1) + "sync")->load() > 0.5f ? 1 : 0);
    lfoStackHolder.reset();
    lfoOwned.clear();
    auto st = std::make_unique<Stack> (ctx);
    const String id = "lfo" + String (selected + 1);
    auto R = [this] (const String& pid, const String& label) -> SliderRow& { return *static_cast<SliderRow*> (lfoOwned.add (new SliderRow (ctx, pid, label))); };
    auto C = [this] (const String& pid, const String& label) -> ChoiceRow& { return *static_cast<ChoiceRow*> (lfoOwned.add (new ChoiceRow (ctx, pid, label))); };
    auto T = [this] (const String& pid, const String& label) -> ToggleRow& { return *static_cast<ToggleRow*> (lfoOwned.add (new ToggleRow (ctx, pid, label))); };
    st->heading ("LFO " + String (selected + 1));
    st->add (C (id + "shape", "Shape"), kRowH);
    auto* flow = new Flow(); lfoOwned.add (flow);
    flow->add (T (id + "sync", "Sync to tempo")); flow->add (T (id + "bi", "Bipolar")); flow->add (T (id + "retrig", "Restart on play"));
    st->add (*flow, kRowH);
    if (ctx.proc.apvts.getRawParameterValue (id + "sync")->load() > 0.5f) st->add (C (id + "div", "Length"), kRowH);
    else st->add (R (id + "rate", "Rate"), kRowH);
    st->add (R (id + "phase", "Phase"), kRowH);
    st->add (R (id + "smooth", "Smooth"), kRowH);
    st->add (R (id + "rand", "Random"), kRowH);
    addAndMakeVisible (*st);
    st->setBounds (editorArea);
    st->resized();
    lfoStackHolder = std::move (st);
}

void ModPanel::timerCallback()
{
    auto& e = ctx.proc.engine;
    traceW = (traceW + 1) % 96;
    for (int k = 0; k < 16; ++k) trace[(size_t) k][(size_t) traceW] = e.viewLfo[(size_t) k].load();
    repaint (tilesArea);
    for (auto* s : slots) static_cast<SlotRow*> (s)->refresh();
    const int key = selected * 2 + (ctx.proc.apvts.getRawParameterValue ("lfo" + String (selected + 1) + "sync")->load() > 0.5f ? 1 : 0);
    if (key != lfoKey) rebuildEditor();
}

void ModPanel::mouseDown (const MouseEvent& e)
{
    for (int k = 0; k < 16; ++k)
        if (tile (k).contains (e.getPosition()))
        {
            selected = k;
            rebuildEditor();
            ctx.hint ("LFO " + String (k + 1) + ": assign it in the matrix on the right (source, destination, amount).");
            repaint();
            return;
        }
}

void ModPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    auto left = r.removeFromLeft (500);
    r.removeFromLeft (16);
    left.removeFromTop (26);
    tilesArea = left.removeFromTop (4 * 58);
    left.removeFromTop (8);
    editorArea = left;
    if (lfoStackHolder) { lfoStackHolder->setBounds (editorArea); lfoStackHolder->resized(); }
    matrixArea = r;
    auto m = r;
    m.removeFromTop (48);
    const int h = jmin (32, m.getHeight() / migr::kModSlots);
    for (auto* s : slots) s->setBounds (m.removeFromTop (h));
}

void ModPanel::paint (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    auto& e = ctx.proc.engine;
    g.setColour (t.dim);
    g.setFont (ctx.settings.display (12.0f));
    g.drawText (String::fromUTF8 ("LFOS  \xc2\xb7  click one to edit it"), getLocalBounds().reduced (12, 8).removeFromTop (20), Justification::left);
    auto head = matrixArea.removeFromTop (0);
    g.drawText (String::fromUTF8 ("MATRIX  \xc2\xb7  16 slots: LFO  >  destination  >  amount"), matrixArea.withHeight (20), Justification::left);
    {
        auto cap = matrixArea.withTrimmedTop (24).withHeight (20);
        g.setFont (ctx.settings.body (12.0f));
        cap.removeFromLeft (26);
        g.drawText ("Source", cap.removeFromLeft (98), Justification::left);
        g.drawText ("Destination", cap.removeFromLeft (226), Justification::left);
        g.drawText ("Now", cap.removeFromRight (46), Justification::centred);
        g.drawText ("Phase spread", cap.removeFromRight (84), Justification::centred);
        g.drawText ("Amount", cap, Justification::left);
    }
    // which LFOs are used
    bool used[16] {};
    for (int n = 0; n < migr::kModSlots; ++n)
    {
        const int l = roundToInt (ctx.proc.apvts.getRawParameterValue ("mod" + String (n + 1) + "lfo")->load());
        const float a = ctx.proc.apvts.getRawParameterValue ("mod" + String (n + 1) + "amt")->load();
        const int d = roundToInt (ctx.proc.apvts.getRawParameterValue ("mod" + String (n + 1) + "dest")->load());
        if (l > 0 && d > 0 && a != 0.0f) used[l - 1] = true;
    }
    for (int k = 0; k < 16; ++k)
    {
        auto r = tile (k).reduced (3).toFloat();
        g.setColour (k == selected ? t.space.withAlpha (0.18f) : t.panel);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (k == selected ? t.space : t.line);
        g.drawRoundedRectangle (r, 5.0f, k == selected ? 1.6f : 1.0f);
        const int shape = roundToInt (ctx.proc.apvts.getRawParameterValue ("lfo" + String (k + 1) + "shape")->load());
        g.setColour (used[k] ? t.text : t.dim);
        g.setFont (ctx.settings.mono (11.0f));
        g.drawText (String (k + 1) + "  " + migr::lfoShapeNames()[shape], r.reduced (6, 3).removeFromTop (14), Justification::left);
        auto plotR = r.reduced (6, 4).withTrimmedTop (16);
        Path p;
        for (int i = 0; i < 96; ++i)
        {
            const float v = trace[(size_t) k][(size_t) ((traceW + 1 + i) % 96)];
            const float x = plotR.getX() + plotR.getWidth() * (float) i / 95.0f;
            const float y = plotR.getCentreY() - v * plotR.getHeight() * 0.45f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour ((used[k] ? Colour (0xffffa24c) : t.dim).withAlpha (used[k] ? 1.0f : 0.5f));
        g.strokePath (p, PathStrokeType (1.4f));
        ignoreUnused (e, head);
    }
}

DisplayPanel::DisplayPanel (Ctx& c) : Overlay (c, "Display")
{
    auto setup = [this] (Label& l, ComboBox& b, const String& name, const StringArray& items, int sel)
    {
        l.setText (name, dontSendNotification);
        l.setFont (ctx.settings.body (15.0f));
        b.addItemList (items, 1);
        b.setSelectedItemIndex (sel, dontSendNotification);
        b.setTitle (name);
        b.onChange = [this] { apply(); };
        addAndMakeVisible (l);
        addAndMakeVisible (b);
    };
    setup (lTheme, theme, "Theme", themeNames(), c.settings.theme);
    setup (lPalette, palette, "Colours", paletteNames(), c.settings.palette);
    setup (lFont, font, "Font", fontNames(), c.settings.font);
    setup (lSize, size, "Size", scaleNames(), c.settings.scaleIndex);
    styled.setToggleState (c.settings.styled, dontSendNotification);
    motion.setToggleState (c.settings.reducedMotion, dontSendNotification);
    hints.setToggleState (c.settings.hints, dontSendNotification);
    help.setToggleState (c.settings.showHelpOnStart, dontSendNotification);
    for (auto* b : { &styled, &motion, &hints, &help })
    {
        b->onClick = [this] { apply(); };
        addAndMakeVisible (b);
    }
}

void DisplayPanel::apply()
{
    auto& s = ctx.settings;
    s.theme = theme.getSelectedItemIndex(); s.palette = palette.getSelectedItemIndex();
    s.font = font.getSelectedItemIndex();   s.scaleIndex = size.getSelectedItemIndex();
    s.styled = styled.getToggleState();     s.reducedMotion = motion.getToggleState();
    s.hints = hints.getToggleState();       s.showHelpOnStart = help.getToggleState();
    s.changed();
}

void DisplayPanel::resized()
{
    Overlay::resized();
    auto r = body.reduced (28).withTrimmedTop (56);
    for (auto [l, b] : { std::pair<Label*, ComboBox*> { &lTheme, &theme }, { &lPalette, &palette }, { &lFont, &font }, { &lSize, &size } })
    {
        auto row = r.removeFromTop (38);
        l->setBounds (row.removeFromLeft (140));
        b->setBounds (row.removeFromLeft (360).reduced (0, 3));
        r.removeFromTop (8);
    }
    r.removeFromTop (8);
    for (auto* b : { &styled, &motion, &hints, &help }) b->setBounds (r.removeFromTop (34));
}

HelpPanel::HelpPanel (Ctx& c) : Overlay (c, "Quick start") {}

void HelpPanel::paint (Graphics& g)
{
    Overlay::paint (g);
    const auto& t = ctx.lnf.theme();
    auto r = body.reduced (28).withTrimmedTop (52);
    g.setColour (t.text);
    g.setFont (ctx.settings.body (15.0f));
    const String text =
        "1. Choose your output in Output & Safety (stereo, headphones, rings, domes, 5.1 to 9.1.6, Ambisonics up to 64 channels). "
        "In Reaper, set the track to the channels you need (Route > Track channels): up to 16 inputs, up to 64 outputs.\n\n"
        "2. In Scene, each input becomes a numbered source (Inputs... to use stereo pairs or one mix). They move together in a "
        "formation (circle, line, grid, random swarm) around you or along a path; select a source to send it on its own path. "
        "Doppler, distance and air follow.\n\n"
        "3. In Swarm, pick a behaviour (Murmuration, Crowd, Stadium, Insects, Rain, Choir): up to 256 copies of your sources, "
        "plus a mass layer for crowds of thousands.\n\n"
        "Shortcuts: 1, 2, 3 = views  |  [ and ] = previous / next source  |  H or F1 = this help  |  D = display  |  Esc = close  |  "
        "Tab = next control  |  arrows = adjust (Shift = fine)  |  in the scene: arrows = direction and distance, Page Up/Down = height.\n\n"
        "Safety: the output never goes above the ceiling; numbers that go wrong are caught and the sound restarts cleanly; "
        "PANIC fades everything out and clears the room and the swarm.\n\n"
        "Reaper tip: for keyboard shortcuts, enable \"Send all keyboard input to plug-in\" in the FX window's + menu.";
    g.drawFittedText (text, r, Justification::topLeft, 30, 1.0f);
}

//==============================================================================
Content::Content (MigrationsProcessor& p, Settings& s, LookAndFeel& l)
    : proc (p), settings (s), lnf (l), ctx { p, s, l, [this] (const String& h) { hint (h); }, -1, {} }
{
    ctx.select = [this] (int i) { selectSource (i); };
    setWantsKeyboardFocus (true);
    settings.addListener (this);

    // ---- header
    int ti = 0;
    for (auto name : { "Scene", "Swarm", "Output & Safety", "Mod" })
    {
        auto* b = tabs.add (new Hinted<TextButton> (name));
        b->setRadioGroupId (77);
        b->setWantsKeyboardFocus (true);
        b->setTitle (String ("View: ") + name);
        b->onClick = [this, ti] { showTab (ti); };
        b->onHint = [this, ti] { hint ("Shows the " + String (ti == 0 ? "scene: placement, paths, Doppler and room" : ti == 1 ? "swarm: crowds, flocks and insects" : ti == 2 ? "output format and the safety settings" : "modulation: 16 LFOs and the matrix") + ". Shortcut: " + String (ti + 1) + "."); };
        addAndMakeVisible (b);
        ++ti;
    }
    presets.onClick = [this] { showPresetMenu(); };
    abA.setClickingTogglesState (false); abB.setClickingTogglesState (false);
    abA.setTitle ("Compare: setting A"); abB.setTitle ("Compare: setting B");
    abA.onClick = [this] { proc.switchAB (0); };
    abB.onClick = [this] { proc.switchAB (1); };
    display.onClick = [this] { openDisplay(); };
    helpButton.onClick = [this] { openHelp(); };
    for (auto* b : { &presets, &abA, &abB, &display, &helpButton }) addAndMakeVisible (b);
    for (auto* l2 : { &outChip, &safeChip }) { l2->setJustificationType (Justification::centred); addAndMakeVisible (l2); }

    // ---- footer
    meters = std::make_unique<Meters> (ctx);
    addAndMakeVisible (*meters);
    stats.setJustificationType (Justification::centredRight);
    addAndMakeVisible (stats);
    panicButton.getProperties().set ("danger", true);
    panicButton.setTitle ("Panic");
    panicButton.setDescription (describe ("panic"));
    panicButton.onClick = [this] { proc.panic(); hint ("Panic: everything faded out and restarted."); };
    addAndMakeVisible (panicButton);

    // ---- scene tab
    scene = std::make_unique<SceneView> (ctx, false);
    elevation = std::make_unique<ElevationView> (ctx);
    strip = std::make_unique<SourceStrip> (ctx);
    formationSeg = std::make_unique<Segmented> (ctx, "formation", "Formation");
    viewRange.addItemList ({ "5 m", "10 m", "20 m", "50 m", "100 m", "250 m" }, 1);
    viewRange.setSelectedId (3, dontSendNotification);
    viewRange.setTitle ("View range");
    viewRange.onChange = [this]
    {
        static const float rr[] = { 5, 10, 20, 50, 100, 250 };
        const float v = rr[jlimit (0, 5, viewRange.getSelectedItemIndex())];
        scene->range = v; swarmScene->range = v;
    };
    viewRangeLabel.setText ("Range", dontSendNotification);
    {
        const char* names[] = { "Top", "3D", "Front", "Side" };
        const char* hints[] = { "Top view: the plan, easiest to move on the horizontal.",
                                "3D view: height drawn directly. Drag on the floor, Shift-drag for height, right-drag to turn.",
                                "Front view: seen from behind the listener. Drag sideways and up / down.",
                                "Side view: seen from the right. Drag forwards / back and up / down." };
        for (int i = 0; i < 4; ++i)
        {
            auto* b = viewButtons.add (new Hinted<TextButton> (names[i]));
            b->setClickingTogglesState (false);
            b->setTitle (String ("View: ") + names[i]);
            b->setDescription (hints[i]);
            b->onHint = [this, h = String (hints[i])] { hint (h); };
            b->onClick = [this, i] { setSceneView ((SceneView::View) i, true); };
            addAndMakeVisible (b);
        }
    }
    recordBtn.setTitle ("Record a gesture");
    recordBtn.setDescription ("Arm, then hold the mouse in the scene and move the source. Shortcut: R in the scene.");
    recordBtn.onClick = [this]
    {
        if (scene->isCapturing()) return;
        scene->recordArmed = ! scene->recordArmed;
        updateRecordButton();
        scene->repaint();
        if (scene->recordArmed) scene->grabKeyboardFocus();
    };
    clearGesture.setTitle ("Clear the gesture");
    clearGesture.onClick = [this] { proc.setGesture (SceneView::gestureSlot (ctx), {}); scene->repaint(); };
    scene->onRecordStateChanged = [this] { updateRecordButton(); };
    scene->onGesture = [this] (int slot, const migr::Gesture& g)
    {
        proc.setGesture (slot, g);
        if (slot == 0) { proc.setParam ("formCentre", 1.0f); proc.setParam ("pathMode", (float) migr::PathGesture); }
        else { proc.setParam (srcId (slot - 1, "follow"), 0.0f); proc.setParam (srcId (slot - 1, "path"), (float) migr::PathGesture); }
        const double bpb = jmax (1, proc.engine.viewBeatsPerBarX4.load()) / 4.0;
        hint ("Gesture recorded: " + String (g.durSec, 1) + " s, " + String (g.beats / bpb, 1) + " bars"
              + (g.songAligned ? String (" (tied to the song position).") : String (".")));
    };
    clearPath.onClick = [this] { proc.setPath ({}); };
    for (auto* c : std::initializer_list<Component*> { scene.get(), elevation.get(), strip.get(), formationSeg.get(), &viewRange, &viewRangeLabel, &clearPath })
        addAndMakeVisible (c);

    // shared rows of the scene panel (the source rows are rebuilt when the selection changes)
    dopplerT = std::make_unique<ToggleRow> (ctx, "doppler", "Doppler on");
    airT = std::make_unique<ToggleRow> (ctx, "airAbs", "Air absorption");
    reverseT = std::make_unique<ToggleRow> (ctx, "reverse", "Reverse");
    syncT = std::make_unique<ToggleRow> (ctx, "sync", "Speed in bars");
    loopT = std::make_unique<ToggleRow> (ctx, "loopDrawn", "Loop drawn");
    syncDiv = std::make_unique<ChoiceRow> (ctx, "syncDiv", "Sync cycle");
    roomPreset.addItemList (MigrationsProcessor::roomPresetNames(), 1);
    roomPreset.setTextWhenNothingSelected ("Room preset...");
    roomPreset.setTitle ("Room preset");
    roomPreset.onChange = [this]
    {
        if (roomPreset.getSelectedItemIndex() >= 0) proc.applyRoomPreset (roomPreset.getSelectedItemIndex());
    };
    sceneRight = std::make_unique<Stack> (ctx);
    sceneViewport.setViewedComponent (sceneRight.get(), false);
    sceneViewport.setScrollBarsShown (true, false);
    sceneViewport.setScrollBarThickness (8);
    addAndMakeVisible (sceneViewport);
    rebuildSceneRight();

    // ---- swarm tab
    swarmScene = std::make_unique<SceneView> (ctx, true);
    addAndMakeVisible (*swarmScene);
    int bi = 0;
    for (auto& name : MigrationsProcessor::swarmPresetNames())
    {
        auto* b = behaviours.add (new Hinted<TextButton> (name));
        b->setTitle ("Swarm behaviour: " + name);
        b->onClick = [this, bi] { proc.applySwarmPreset (bi); };
        b->onHint = [this, name] { hint ("Behaviour " + name + ": sets the swarm controls to a starting point (and turns the swarm on). Adjust from there."); };
        addAndMakeVisible (b);
        ++bi;
    }
    swarmRight = std::make_unique<Stack> (ctx);
    swarmOnT = std::make_unique<ToggleRow> (ctx, "swarmOn", "Swarm on");
    layoutC = std::make_unique<ChoiceRow> (ctx, "swarmLayout", "Layout");
    modeC = std::make_unique<ChoiceRow> (ctx, "swarmMode", "Swarm");
    leadOnT = std::make_unique<ToggleRow> (ctx, "leadOn", "Hear the sources");
    agentDopT = std::make_unique<ToggleRow> (ctx, "agentDoppler", "Per-agent Doppler");
    listenerC = std::make_unique<ChoiceRow> (ctx, "listenerPos", "Listener");
    sourceC = std::make_unique<ChoiceRow> (ctx, "swarmSource", "Voices read");
    perSourceCaption.setText ("voices          level", dontSendNotification);
    perSourceCaption.setJustificationType (Justification::centredRight);
    perSourceCaption.setFont (settings.body (12.0f));
    noSourceNote.setText ("No source is playing yet: the swarm reads the mix of the inputs.", dontSendNotification);
    noSourceNote.setFont (settings.body (12.5f));
    rebuildSwarmRight();
    swarmViewport.setViewedComponent (swarmRight.get(), false);
    swarmViewport.setScrollBarsShown (true, false);
    swarmViewport.setScrollBarThickness (8);
    addAndMakeVisible (swarmViewport);

    // ---- mod tab
    modPanel = std::make_unique<ModPanel> (ctx);
    addChildComponent (*modPanel);

    // ---- output tab
    outLeft = std::make_unique<Stack> (ctx);
    formatC = std::make_unique<ChoiceRow> (ctx, "output", "Format", 0);
    outLeft->heading ("OUTPUT FORMAT");
    outLeft->add (*formatC, 32);
    frontT = std::make_unique<ToggleRow> (ctx, "frontCentre", "Channel 1 at front centre");
    lfeT = std::make_unique<ToggleRow> (ctx, "lfe", "Feed LFE (surround)");
    outLeft->add (*frontT, kRowH); outLeft->add (*lfeT, kRowH);
    {
        auto* flow = new Flow(); owned.add (flow);
        flow->add (loadLayout); flow->add (saveLayout);
        outLeft->gap (6);
        outLeft->add (*flow, 32);
        flow = new Flow(); owned.add (flow);
        flow->add (editSpeakers);
        outLeft->gap (6);
        outLeft->add (*flow, 32);
    }
    editSpeakers.setTitle ("Edit your own speakers");
    editSpeakers.setDescription ("A table of your speakers: add, move, ring and dome helpers, test noise, delay and gain.");
    editSpeakers.onClick = [this] { openSpeakerEditor(); };
    loadLayout.setTitle ("Load a speaker layout file");
    loadLayout.setDescription ("Migrations JSON or IEM AllRADecoder JSON, up to 64 speakers.");
    loadLayout.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Load a speaker layout (Migrations or IEM JSON)", File(), "*.json");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == File()) return;
            String err;
            if (proc.loadCustomLayout (f, err)) hint ("Loaded layout " + f.getFileName() + ".");
            else hint ("Could not load " + f.getFileName() + ": " + err);
        });
    };
    saveLayout.setTitle ("Save the current speaker layout as a file");
    saveLayout.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Save the speaker layout", File(), "*.json");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == File()) return;
            hint (proc.saveCustomLayout (f.withFileExtension ("json")) ? "Layout saved." : "Could not save the layout.");
        });
    };
    outLeft->heading ("CHANNEL ORDER");
    channelOrder.setJustificationType (Justification::topLeft);
    channelOrder.setFont (settings.mono (11.5f));
    outLeft->add (channelOrder, 150);
    trackTip.setJustificationType (Justification::topLeft);
    trackTip.setFont (settings.body (13.0f));
    outLeft->add (trackTip, 90);
    addAndMakeVisible (*outLeft);

    layoutView = std::make_unique<LayoutView> (ctx);
    speakerTable = std::make_unique<SpeakerTable> (ctx);
    addAndMakeVisible (*layoutView);
    addAndMakeVisible (*speakerTable);

    outRight = std::make_unique<Stack> (ctx);
    outRight->heading ("SAFETY");
    outRight->add (row ("ceiling"), kRowH); outRight->add (row ("outDb"), kRowH); outRight->add (row ("cpuGuard"), kRowH);
    outRight->gap (6);
    softT = std::make_unique<ToggleRow> (ctx, "softClip", "Soft clipper");
    dcT = std::make_unique<ToggleRow> (ctx, "dcBlock", "DC blocker");
    thinT = std::make_unique<ToggleRow> (ctx, "autoThin", "Thin the swarm when CPU is high");
    muteT = std::make_unique<ToggleRow> (ctx, "muteMismatch", "Mute when the track is too narrow");
    fadeT = std::make_unique<ToggleRow> (ctx, "fadeIn", "Fade in on load and after panic");
    nanGuard.setToggleState (true, dontSendNotification);
    nanGuard.setEnabled (false);
    nanGuard.setDescription ("Always on: if a number goes wrong, the output is silenced and everything restarts cleanly.");
    for (Component* c : std::initializer_list<Component*> { softT.get(), dcT.get(), &nanGuard, thinT.get(), muteT.get(), fadeT.get() })
        outRight->add (*c, kRowH);
    outRight->heading ("STATUS");
    status.setJustificationType (Justification::topLeft);
    status.setFont (settings.body (13.5f));
    outRight->add (status, 150);
    addAndMakeVisible (*outRight);

    displaySettingsChanged();
    showTab (0);
    startTimerHz (8);
    if (settings.showHelpOnStart) MessageManager::callAsync ([sp = SafePointer<Content> (this)] { if (sp) sp->openHelp(); });
}

Content::~Content()
{
    settings.removeListener (this);
}

SliderRow& Content::row (const String& id, const String& label)
{
    return *static_cast<SliderRow*> (owned.add (new SliderRow (ctx, id, label)));
}

bool Content::drawnPathInUse() const
{
    auto& a = proc.apvts;
    if ((int) a.getRawParameterValue ("formCentre")->load() == 1 && (int) a.getRawParameterValue ("pathMode")->load() == migr::PathDrawn) return true;
    for (int i = 0; i < migr::kMaxSources; ++i)
        if ((int) a.getRawParameterValue ("s" + String (i + 1) + "path")->load() == migr::PathDrawn) return true;
    return false;
}

void Content::setSceneView (SceneView::View v, bool byUser)
{
    scene->view = v; swarmScene->view = v;
    for (int i = 0; i < viewButtons.size(); ++i) viewButtons[i]->setToggleState (i == (int) v, dontSendNotification);
    proc.apvts.state.setProperty ("sceneView", (int) v, nullptr);
    if (byUser) hint (viewButtons[(int) v]->getDescription());
    updateVisibility();
    resized();
    scene->repaint(); swarmScene->repaint();
}

void Content::updateRecordButton()
{
    if (scene->isCapturing()) recordBtn.setButtonText ("Recording...");
    else recordBtn.setButtonText (scene->recordArmed ? "Armed (R: cancel)" : "Record gesture");
    recordBtn.setColour (TextButton::buttonColourId, scene->recordArmed || scene->isCapturing() ? Colour (0xff7a2a22) : lnf.theme().panel);
}

int64_t Content::computeScenePanelKey() const
{
    auto v = [this] (const String& id) { return (int64_t) roundToInt (proc.apvts.getRawParameterValue (id)->load()); };
    const int s = ctx.selected;
    int64_t key = (int64_t) (s + 1) + 32 * v ("sync") + 64 * v ("formCentre");
    key += 1024 * (s < 0 ? v ("pathMode") : v (srcId (s, "path")) + 16 * v (srcId (s, "follow")));
    return key;
}

void Content::selectSource (int i)
{
    ctx.selected = jlimit (-1, migr::kMaxSources - 1, i);
    rebuildSceneRight();
    strip->repaint();
    scene->repaint();
    elevation->repaint();
    hint (i < 0 ? String ("All sources selected: formation, centre and shared settings.")
                : "Source " + String (i + 1) + " selected.");
}

void Content::rebuildSceneRight()
{
    auto& st = *sceneRight;
    st.clear();
    sceneOwned.clear();
    auto R = [this] (const String& id, const String& label = {}) -> SliderRow&
    {
        return *static_cast<SliderRow*> (sceneOwned.add (new SliderRow (ctx, id, label)));
    };
    auto T = [this] (const String& id, const String& label) -> ToggleRow&
    {
        return *static_cast<ToggleRow*> (sceneOwned.add (new ToggleRow (ctx, id, label)));
    };
    auto C = [this] (const String& id, const String& label, int lw = 118) -> ChoiceRow&
    {
        return *static_cast<ChoiceRow*> (sceneOwned.add (new ChoiceRow (ctx, id, label, lw)));
    };
    auto F = [this] () -> Flow& { return *static_cast<Flow*> (sceneOwned.add (new Flow())); };

    scenePanelKey = computeScenePanelKey();
    const int s = ctx.selected;
    const bool sync = proc.apvts.getRawParameterValue ("sync")->load() > 0.5f;
    auto gestureRows = [&]
    {
        auto& fr = F(); fr.add (recordBtn); fr.add (clearGesture);
        st.add (fr, kRowH + 4);
        st.add (C ("gestStart", "Starts"), kRowH);
        auto& fg = F(); fg.add (T ("gestLoop", "Loop")); fg.add (T ("gestSnap", "Snap to bars")); fg.add (T ("gestPingPong", "Ping-pong"));
        st.add (fg, kRowH);
        st.add (R ("gestSmooth", "Smooth"), kRowH);
        st.add (C ("gestRate", "Playback rate"), kRowH);
        updateRecordButton();
    };
    auto timingRows = [&] (bool group, bool gest)
    {
        // a gesture keeps its own timing (Snap and Rate above); the others follow the bars here
        st.heading ("TIMING");
        auto& f = F(); f.add (*syncT); f.add (*reverseT);
        if (! gest) f.add (*loopT);
        st.add (f, kRowH);
        if (sync)
        {
            if (! gest) st.add (*syncDiv, kRowH);
            if (group) st.add (C ("formTurnBars", "Formation turn"), kRowH);
        }
    };
    if (s < 0)
    {
        const bool gest = (int) proc.apvts.getRawParameterValue ("pathMode")->load() == migr::PathGesture;
        st.heading ("FORMATION", &C ("formCentre", "Centre", 0));
        st.add (R ("formRadius", "Radius"), kRowH);
        if (! sync) st.add (R ("formRotate", "Rotation"), kRowH);
        st.add (R ("formSpread", "Spread"), kRowH); st.add (R ("formHeight", "Height"), kRowH);
        st.add (R ("formWobble", "Wobble"), kRowH); st.add (R ("leadDb", "Sources level"), kRowH);
        st.heading ("CENTRE PATH  (centre: on the path)", &C ("pathMode", "Path", 0));
        if (gest) gestureRows();
        else
        {
            st.add (R ("az"), kRowH); st.add (R ("el"), kRowH); st.add (R ("dist"), kRowH);
            if (! sync) st.add (R ("speed"), kRowH);
            st.add (R ("pathSize"), kRowH);
        }
        timingRows (true, gest);
    }
    else
    {
        const String n (s + 1), id = "s" + n;
        st.heading ("SOURCE " + n, &C (id + "in", "Input", 0));
        st.add (R (id + "lvl", "Level"), kRowH); st.add (R (id + "width", "Width"), kRowH);
        st.add (R (id + "off", "Offset"), kRowH);
        auto& f = F();
        f.add (T (id + "follow", "Follows formation")); f.add (T (id + "mute", "Mute")); f.add (T (id + "solo", "Solo"));
        st.add (f, kRowH);
        st.heading ("OWN PATH  (when it does not follow)", &C (id + "path", "Path", 0));
        const bool gest = (int) proc.apvts.getRawParameterValue (id + "path")->load() == migr::PathGesture;
        if (gest) gestureRows();
        else
        {
            st.add (R (id + "az", "Azimuth"), kRowH); st.add (R (id + "el", "Elevation"), kRowH); st.add (R (id + "dist", "Distance"), kRowH);
            if (! sync) st.add (R (id + "speed", "Speed"), kRowH);
            st.add (R ("pathSize"), kRowH);
        }
        timingRows (false, gest);
    }
    st.heading ("SOUND", dopplerT.get());
    st.add (R ("dopplerAmount", "Doppler amount"), kRowH); st.add (C ("dopplerRange", "Doppler range"), kRowH);
    st.add (R ("smoothing"), kRowH);
    st.add (R ("distLaw"), kRowH); st.add (R ("occlusion"), kRowH);
    st.add (R ("focus"), kRowH); st.add (R ("nearField", "Near-field"), kRowH);
    st.add (*airT, kRowH);
    st.heading ("ROOM", &roomPreset);
    st.add (R ("roomSize", "Size"), kRowH); st.add (R ("roomDecay"), kRowH); st.add (R ("roomDamp"), kRowH);
    st.add (R ("reflDb"), kRowH); st.add (R ("revDb"), kRowH);
    st.setSize (jmax (100, sceneViewport.getWidth() - 10), st.totalHeight());
    st.resized();
    st.repaint();
}

int64_t Content::computeSwarmPanelKey() const
{
    auto& a = proc.apvts;
    int64_t key = (int64_t) a.getRawParameterValue ("swarmLayout")->load() * 2 + (int64_t) a.getRawParameterValue ("swarmMode")->load();
    for (int i = 0; i < migr::kMaxSources; ++i)
        if (proc.engine.viewSrcOn[(size_t) i].load()) key |= (int64_t) 1 << (8 + i);
    return key;
}

// The swarm panel shows only what applies: flocking for a flock, stands and crowd for a stadium,
// and one row per playing source.
void Content::rebuildSwarmRight()
{
    swarmPanelKey = computeSwarmPanelKey();
    auto& st = *swarmRight;
    st.clear();
    swarmOwned.clear();
    auto R = [this] (const String& id, const String& label = {}) -> SliderRow&
    {
        return *static_cast<SliderRow*> (swarmOwned.add (new SliderRow (ctx, id, label)));
    };
    const bool stadium = (int) proc.apvts.getRawParameterValue ("swarmLayout")->load() == migr::LayoutStadium;

    st.heading ("SWARM", swarmOnT.get());
    st.add (*layoutC, kRowH); st.add (*modeC, kRowH);
    st.add (R ("agents", "Count"), kRowH); st.add (R ("swarmDb", "Swarm level"), kRowH);
    {
        auto* flow = new Flow(); swarmOwned.add (flow);
        flow->add (*leadOnT); flow->add (*agentDopT);
        st.add (*flow, kRowH);
    }
    st.add (R ("leadDb", "Sources level"), kRowH);

    st.heading (stadium ? "PER SOURCE  (sector of the stands)" : "PER SOURCE", &perSourceCaption);
    int shown = 0;
    for (int i = 0; i < migr::kMaxSources; ++i)
        if (proc.engine.viewSrcOn[(size_t) i].load())
        {
            st.add (*swarmOwned.add (new PerSourceRow (ctx, i)), kRowH);
            ++shown;
        }
    if (shown == 0) st.add (noSourceNote, kRowH);

    if (stadium)
    {
        st.heading ("STADIUM");
        st.add (R ("stadiumSize", "Size"), kRowH); st.add (R ("tiers"), kRowH);
        st.add (*listenerC, kRowH);
        st.heading ("CROWD");
        for (auto id : { "mass", "swell", "swellSec", "wave", "chant" }) st.add (R (id), kRowH);
        st.heading ("VARIATION");
        for (auto id : { "pitchJitter", "timeSpread", "levelSpread", "density", "grainMs" }) st.add (R (id), kRowH);
    }
    else
    {
        st.heading ("FLOCKING");
        st.add (R ("spread"), kRowH); st.add (R ("swarmSpeed", "Speed"), kRowH);
        for (auto id : { "cohesion", "separation", "alignment", "wander", "attract", "height" }) st.add (R (id), kRowH);
        st.heading ("VARIATION");
        for (auto id : { "mass", "swell", "swellSec", "pitchJitter", "timeSpread", "levelSpread", "density", "grainMs" }) st.add (R (id), kRowH);
    }
    st.heading ("READING");
    st.add (*sourceC, kRowH);
    st.add (R ("seed"), kRowH);
    if (swarmViewport.getWidth() > 0) st.setSize (swarmViewport.getWidth() - 10, st.totalHeight());
    st.resized();
    st.repaint();
}

void Content::hint (const String& h)
{
    if (! settings.hints) return;
    hintText = h;
    repaint (hintBar);
}

void Content::displaySettingsChanged()
{
    lnf.refresh();
    for (auto* l2 : { &outChip, &safeChip }) l2->setFont (settings.mono (12.5f));
    stats.setFont (settings.mono (12.5f));
    channelOrder.setFont (settings.mono (11.5f));
    trackTip.setFont (settings.body (13.0f));
    status.setFont (settings.body (13.5f));
    resized();
    repaint();
    sendLookAndFeelChange();
}

void Content::showTab (int i)
{
    tab = jlimit (0, 3, i);
    for (int k = 0; k < tabs.size(); ++k) tabs[k]->setToggleState (k == tab, dontSendNotification);
    updateVisibility();
    resized();
    repaint();
}

void Content::updateVisibility()
{
    const bool s0 = tab == 0, s1 = tab == 1, s2 = tab == 2, s3 = tab == 3;
    if (modPanel) modPanel->setVisible (s3);
    for (Component* c : std::initializer_list<Component*> { scene.get(), elevation.get(), strip.get(), formationSeg.get(), &viewRange, &viewRangeLabel, &sceneViewport })
        c->setVisible (s0);
    elevation->setVisible (s0 && scene->view == SceneView::View::Top);
    for (auto* b : viewButtons) b->setVisible (s0);
    clearPath.setVisible (s0 && drawnPathInUse());
    swarmScene->setVisible (s1);
    swarmViewport.setVisible (s1);
    for (auto* b : behaviours) b->setVisible (s1);
    outLeft->setVisible (s2); outRight->setVisible (s2); layoutView->setVisible (s2); speakerTable->setVisible (s2);
}

void Content::openHelp()
{
    auto o = std::make_unique<HelpPanel> (ctx);
    o->onClose = [this] { closePanels(); };
    overlay = std::move (o);
    addAndMakeVisible (*overlay);
    overlay->setBounds (getLocalBounds());
    overlay->grabKeyboardFocus();
}

void Content::openDisplay()
{
    auto o = std::make_unique<DisplayPanel> (ctx);
    o->onClose = [this] { closePanels(); };
    overlay = std::move (o);
    addAndMakeVisible (*overlay);
    overlay->setBounds (getLocalBounds());
    overlay->grabKeyboardFocus();
}

void Content::openSpeakerEditor()
{
    auto o = std::make_unique<SpeakerEditor> (ctx);
    o->onClose = [this] { closePanels(); };
    overlay = std::move (o);
    addAndMakeVisible (*overlay);
    overlay->setBounds (getLocalBounds());
    overlay->grabKeyboardFocus();
}

void Content::closePanels()
{
    if (overlay == nullptr) return;
    MessageManager::callAsync ([sp = SafePointer<Content> (this)] { if (sp) { sp->overlay.reset(); sp->grabKeyboardFocus(); } });
}

bool Content::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { closePanels(); return true; }
    const auto ch = CharacterFunctions::toLowerCase (k.getTextCharacter());
    if (ch == 'h' || k.getKeyCode() == KeyPress::F1Key) { openHelp(); return true; }
    if (ch == 'd') { openDisplay(); return true; }
    if (ch == '1' || ch == '2' || ch == '3' || ch == '4') { showTab (ch - '1'); return true; }
    if (ch == '[' || ch == ']')
    {
        int i = ctx.selected + (ch == ']' ? 1 : -1);
        if (i < -1) i = migr::kMaxSources - 1;
        if (i >= migr::kMaxSources) i = -1;
        selectSource (i);
        return true;
    }
    return false;
}

void Content::showPresetMenu()
{
    PopupMenu swarmM, roomM, m;
    auto names = MigrationsProcessor::swarmPresetNames();
    for (int i = 0; i < names.size(); ++i) swarmM.addItem (names[i], [this, i] { proc.applySwarmPreset (i); });
    auto rooms = MigrationsProcessor::roomPresetNames();
    for (int i = 0; i < rooms.size(); ++i) roomM.addItem (rooms[i], [this, i] { proc.applyRoomPreset (i); });
    m.addSubMenu ("Swarm behaviour", swarmM);
    m.addSubMenu ("Room", roomM);
    m.addSeparator();
    m.addItem ("Reset everything to defaults", [this]
    {
        for (auto* prm : proc.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            {
                r->beginChangeGesture(); r->setValueNotifyingHost (r->getDefaultValue()); r->endChangeGesture();
            }
    });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (presets));
}

void Content::timerCallback()
{
    auto& e = proc.engine;
    auto* L = proc.activeLayout();
    const int outCh = e.viewOutChannels.load(), host = e.viewHostChannels.load();
    const auto& t = lnf.theme();
    outChip.setText (L ? "IN " + String (e.viewHostInputs.load()) + "  |  " + String (L->name) + "  |  " + String (outCh) + " ch" : String(), dontSendNotification);
    outChip.setColour (Label::textColourId, t.space);

    const int nan = e.nanEvents.load();
    if (nan != lastNan) { lastNan = nan; nanShownUntil = Time::getMillisecondCounterHiRes() + 4000.0; }
    const float gr = e.viewLimiterDb.load();
    String safe;
    Colour sc = t.good;
    if (Time::getMillisecondCounterHiRes() < nanShownUntil) { safe = "NUMBERS RESET"; sc = t.warn; }
    else if (e.viewMismatch.load()) { safe = "HOST GIVES " + String (host) + " CH, NEEDS " + String (outCh); sc = t.warn; }
    else if (gr < -0.5f) { safe = "LIMITING " + String (gr, 1) + " dB"; sc = t.warn; }
    else safe = "SAFE  " + String (proc.apvts.getRawParameterValue ("ceiling")->load(), 1) + " dB";
    safeChip.setText (safe, dontSendNotification);
    safeChip.setColour (Label::textColourId, sc);

    const bool swarmOn = proc.apvts.getRawParameterValue ("swarmOn")->load() > 0.5f;
    stats.setText ("VOICES " + String (swarmOn ? e.viewActiveAgents.load() : 0) + "/" + String (migr::kMaxAgents)
                   + "   CPU " + String (roundToInt (proc.cpuLoad.load() * 100.0f)) + " %"
                   + "   LIMITER " + String (gr, 1) + " dB", dontSendNotification);
    stats.setColour (Label::textColourId, t.text);

    abA.setToggleState (proc.abSlot() == 0, dontSendNotification);
    abB.setToggleState (proc.abSlot() == 1, dontSendNotification);

    if (tab == 0) clearPath.setVisible (drawnPathInUse());
    if (computeScenePanelKey() != scenePanelKey) rebuildSceneRight();
    if (L != viewLayoutSeen)
    {
        // a new output: 3D when it can place sounds in height, top view otherwise (the
        // first time, keep the view saved with the session)
        const bool first = viewLayoutSeen == nullptr;
        viewLayoutSeen = L;
        if (L != nullptr && first && proc.apvts.state.hasProperty ("sceneView"))
            setSceneView ((SceneView::View) jlimit (0, 3, (int) proc.apvts.state.getProperty ("sceneView")), false);
        else if (L != nullptr)
        {
            const bool height = L->kind == Spatial::Kind::ambisonics || L->kind == Spatial::Kind::binaural || ! L->flat;
            if (height != (scene->view != SceneView::View::Top)) setSceneView (height ? SceneView::View::ThreeD : SceneView::View::Top, false);
        }
    }
    if (computeSwarmPanelKey() != swarmPanelKey) rebuildSwarmRight();

    if (tab == 2 && L != nullptr)
    {
        channelOrder.setText (String (L->channelOrder()), dontSendNotification);
        String tip;
        if (L->kind == Spatial::Kind::ambisonics) tip = "Set the track to " + String (outCh) + " channels and add an Ambisonics decoder after Migrations (AmbiX, ACN / SN3D).";
        else if (L->kind == Spatial::Kind::binaural) tip = "For headphones. Keep the track stereo. Room and distance help the sound feel outside your head.";
        else tip = "Set the track to " + String (outCh) + " channels (Reaper: Route > Track channels). Outputs 1 to " + String (outCh) + " go straight to track channels 1 to " + String (outCh) + "; the other outputs stay silent.";
        trackTip.setText (tip, dontSendNotification);
        String st;
        st << "Plugin outputs: " << host << "   Format uses: " << outCh << "\n";
        if (e.viewMismatch.load())
            st << (proc.apvts.getRawParameterValue ("muteMismatch")->load() > 0.5f ? "Muted: widen the track." : "Only channels 1 to " + String (host) + " play: widen the track.")
               << (L->kind == Spatial::Kind::ambisonics ? " (Ambisonics still works at a lower order.)" : "") << "\n";
        st << "Swarm members allowed by the CPU guard: " << proc.agentLimit.load() << "\n";
        st << "Numeric resets since loading: " << nan << "\n";
        st << "Latency: " << migr::kLookahead << " samples (safety look-ahead).";
        status.setText (st, dontSendNotification);
    }
}

void Content::resized()
{
    auto r = Rectangle<int> (0, 0, kW, kH);
    header = r.removeFromTop (60);
    footer = r.removeFromBottom (64);
    hintBar = r.removeFromBottom (28);
    main = r;

    // header
    auto h = header.reduced (20, 12);
    h.removeFromLeft (200);
    for (auto* b : tabs) b->setBounds (h.removeFromLeft (b->getButtonText().length() > 6 ? 150 : 96).reduced (3, 0));
    helpButton.setBounds (h.removeFromRight (70).reduced (3, 0));
    display.setBounds (h.removeFromRight (86).reduced (3, 0));
    safeChip.setBounds (h.removeFromRight (230).reduced (4, 0));
    outChip.setBounds (h.removeFromRight (250).reduced (4, 0));
    abB.setBounds (h.removeFromRight (38).reduced (2, 0));
    abA.setBounds (h.removeFromRight (38).reduced (2, 0));
    presets.setBounds (h.removeFromRight (100).reduced (3, 0));

    // footer
    auto f = footer.reduced (20, 8);
    panicButton.setBounds (f.removeFromRight (110).reduced (0, 4));
    f.removeFromRight (16);
    stats.setBounds (f.removeFromRight (380));
    meters->setBounds (f.removeFromLeft (jmin (f.getWidth(), 800)));

    // scene
    auto m = main;
    strip->setBounds (m.removeFromTop (58));
    auto right = m.removeFromRight (470);
    sceneViewport.setBounds (right.withTrimmedTop (2));
    sceneRight->setSize (right.getWidth() - 10, sceneRight->totalHeight());
    auto left = m;
    auto tool = left.removeFromTop (44).reduced (12, 6);
    viewRange.setBounds (tool.removeFromRight (80));
    viewRangeLabel.setBounds (tool.removeFromRight (50));
    for (int i = viewButtons.size(); --i >= 0;) viewButtons[i]->setBounds (tool.removeFromRight (i == 0 ? 54 : 50).reduced (2, 0));
    tool.removeFromRight (6);
    clearPath.setBounds (tool.removeFromRight (130).reduced (4, 0));
    formationSeg->setBounds (tool);
    if (scene->view == SceneView::View::Top) elevation->setBounds (left.removeFromBottom (90));
    scene->setBounds (left);

    auto m2 = main;
    auto right2 = m2.removeFromRight (470);
    swarmViewport.setBounds (right2.withTrimmedTop (2));
    swarmRight->setSize (right2.getWidth() - 10, swarmRight->totalHeight());
    auto sl = m2;
    auto btool = sl.removeFromTop (48).reduced (12, 8);
    const int bw = btool.getWidth() / jmax (1, behaviours.size());
    for (auto* b : behaviours) b->setBounds (btool.removeFromLeft (bw).reduced (3, 0));
    swarmScene->setBounds (sl);

    // output
    auto o = main;
    outLeft->setBounds (o.removeFromLeft (360).withTrimmedTop (4));
    outRight->setBounds (o.removeFromRight (420).withTrimmedTop (4));
    layoutView->setBounds (o.removeFromTop (o.getHeight() / 2 + 40).reduced (12));
    speakerTable->setBounds (o.reduced (12, 6));
    if (modPanel) modPanel->setBounds (main);

    if (overlay != nullptr) overlay->setBounds (getLocalBounds());
}

void Content::paint (Graphics& g)
{
    const auto& t = lnf.theme();
    g.fillAll (t.bg);
    g.setColour (t.line);
    g.drawHorizontalLine (header.getBottom(), 0.0f, (float) kW);
    g.drawHorizontalLine (footer.getY(), 0.0f, (float) kW);
    g.drawHorizontalLine (hintBar.getY(), 0.0f, (float) kW);
    // title
    g.setColour (t.text);
    g.setFont (settings.display (19.0f));
    g.drawText ("MIGRATIONS", 20, 10, 200, 24, Justification::left);
    g.setColour (t.dim);
    g.setFont (settings.body (11.5f));
    g.drawText ("Life Pass Filter", 20, 34, 200, 14, Justification::left);
    // panels
    g.setColour (t.panel);
    if (tab == 1) g.fillRect (main.withTrimmedLeft (main.getWidth() - 470));
    if (tab == 0) { g.fillRect (main.withHeight (58)); g.fillRect (main.withTrimmedTop (58).withTrimmedLeft (main.getWidth() - 470)); }
    if (tab == 2) { g.fillRect (main.withWidth (360)); g.fillRect (main.withTrimmedLeft (main.getWidth() - 420)); }
    g.setColour (t.line);
    if (tab == 1)
    {
        g.drawVerticalLine (main.getRight() - 470, (float) main.getY(), (float) main.getBottom());
        g.drawHorizontalLine (main.getY() + 48, 0.0f, (float) (main.getRight() - 470));
    }
    if (tab == 0)
    {
        g.drawHorizontalLine (main.getY() + 58, 0.0f, (float) kW);
        g.drawVerticalLine (main.getRight() - 470, (float) main.getY() + 58, (float) main.getBottom());
        g.drawHorizontalLine (main.getY() + 58 + 44, 0.0f, (float) (main.getRight() - 470));
        g.drawHorizontalLine (main.getBottom() - 90, 0.0f, (float) (main.getRight() - 470));
    }
    if (tab == 2)
    {
        g.drawVerticalLine (360, (float) main.getY(), (float) main.getBottom());
        g.drawVerticalLine (main.getRight() - 420, (float) main.getY(), (float) main.getBottom());
    }
    // hints
    if (settings.hints)
    {
        g.setColour (t.dim);
        g.setFont (settings.body (13.0f));
        g.drawText (hintText.isNotEmpty() ? hintText : String ("Hover or tab to a control to see what it does. H = help, D = display."),
                    hintBar.reduced (20, 0), Justification::centredLeft, true);
    }
}

//==============================================================================
MigrationsEditor::MigrationsEditor (MigrationsProcessor& p)
    : AudioProcessorEditor (p), lnf (*settings), content (p, *settings, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    settings->addListener (this);
    setTitle ("Migrations (Life Pass Filter)");
    applyScale();
}

MigrationsEditor::~MigrationsEditor()
{
    settings->removeListener (this);
    setLookAndFeel (nullptr);
}

void MigrationsEditor::applyScale()
{
    const float s = settings->scale();
    content.setBounds (0, 0, kW, kH);
    content.setTransform (AffineTransform::scale (s));
    setSize (roundToInt (kW * s), roundToInt (kH * s));
}

void MigrationsEditor::displaySettingsChanged()
{
    applyScale();
    repaint();
}

void MigrationsEditor::resized() {}

} // namespace migrui
