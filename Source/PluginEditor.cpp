#include "PluginEditor.h"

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
// Scene view (top)
SceneView::SceneView (Ctx& c, bool swarmView) : ctx (c), swarm (swarmView)
{
    setWantsKeyboardFocus (true);
    setTitle (swarmView ? "Swarm scene" : "Scene");
    setDescription (describe ("scene"));
    startTimerHz (30);
}

float SceneView::p (const char* id) const { return ctx.proc.apvts.getRawParameterValue (id)->load(); }

void SceneView::set (const char* id, float v)
{
    if (auto* prm = ctx.proc.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

void SceneView::gesture (bool start)
{
    for (auto* id : { "az", "el", "dist" })
        if (auto* prm = ctx.proc.apvts.getParameter (id)) { if (start) prm->beginChangeGesture(); else prm->endChangeGesture(); }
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
    return { r.getCentreX() + x / range * rad, r.getCentreY() - y / range * rad };
}

Point<float> SceneView::toWorld (Point<float> s) const
{
    auto r = plot();
    const float rad = r.getWidth() * 0.5f;
    return { (s.x - r.getCentreX()) / rad * range, (r.getCentreY() - s.y) / rad * range };
}

int SceneView::pointAt (Point<float> s) const
{
    auto pts = ctx.proc.getPath();
    for (int i = 0; i < (int) pts.size(); ++i)
        if (toScreen (pts[(size_t) i].x, pts[(size_t) i].y).getDistanceFrom (s) < 10.0f) return i;
    return -1;
}

void SceneView::setFromScreen (Point<float> s)
{
    auto w = toWorld (s);
    float az, el, d;
    const float elNow = p ("el");
    Spatial::toDirection (w.x, w.y, 0.0f, az, el, d);
    // keep the height angle; the drag sets direction and distance on the ground
    set ("az", az);
    set ("dist", jlimit (0.3f, 100.0f, d / jmax (0.2f, std::cos (elNow * 0.0174533f))));
}

void SceneView::mouseDown (const MouseEvent& e)
{
    const bool drawn = (int) p ("pathMode") == migr::PathDrawn;
    heightDrag = e.mods.isAltDown() || e.mods.isRightButtonDown();
    if (drawn && ! heightDrag)
    {
        dragPoint = pointAt (e.position);
        if (dragPoint < 0 && e.mods.isLeftButtonDown())
        {
            auto pts = ctx.proc.getPath();
            if ((int) pts.size() < migr::kMaxPathPoints)
            {
                auto w = toWorld (e.position);
                pts.push_back ({ w.x, w.y, 0.0f });
                ctx.proc.setPath (pts);
                dragPoint = (int) pts.size() - 1;
            }
        }
        repaint();
        return;
    }
    dragging = true;
    dragStartEl = p ("el");
    gesture (true);
    if (! heightDrag) setFromScreen (e.position);
}

void SceneView::mouseDrag (const MouseEvent& e)
{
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
    if (heightDrag) set ("el", jlimit (-90.0f, 90.0f, dragStartEl - (float) e.getDistanceFromDragStartY() * 0.5f));
    else setFromScreen (e.position);
}

void SceneView::mouseUp (const MouseEvent&)
{
    if (dragging) gesture (false);
    dragging = false;
    dragPoint = -1;
}

void SceneView::mouseDoubleClick (const MouseEvent& e)
{
    if ((int) p ("pathMode") != migr::PathDrawn) return;
    const int i = pointAt (e.position);
    if (i < 0) return;
    auto pts = ctx.proc.getPath();
    pts.erase (pts.begin() + i);
    ctx.proc.setPath (pts);
    repaint();
}

void SceneView::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    if (auto* prm = ctx.proc.apvts.getParameter ("dist"))
    {
        prm->beginChangeGesture();
        set ("dist", jlimit (0.3f, 100.0f, p ("dist") * (w.deltaY > 0 ? 0.92f : 1.087f)));
        prm->endChangeGesture();
    }
}

void SceneView::mouseEnter (const MouseEvent&)
{
    if ((int) p ("pathMode") == migr::PathDrawn)
        ctx.hint ("Drawn path: click to add a point (up to 16), drag to move it, Alt-drag for its height, double-click to delete it.");
    else
        ctx.hint (describe ("scene") + " Arrow keys also work.");
}

void SceneView::focusGained (FocusChangeType)
{
    updateDescription();
    ctx.hint (describe ("scene") + " Arrow keys: direction and distance. Page Up/Down: height.");
    repaint();
}

bool SceneView::keyPressed (const KeyPress& k)
{
    const bool fine = k.getModifiers().isShiftDown();
    const auto kc = k.getKeyCode();
    auto nudge = [this] (const char* id, float v, float lo, float hi)
    {
        if (auto* prm = ctx.proc.apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            set (id, jlimit (lo, hi, v));
            prm->endChangeGesture();
        }
        updateDescription();
    };
    if (kc == KeyPress::leftKey)  { float a = p ("az") - (fine ? 1.0f : 5.0f); if (a < -180.0f) a += 360.0f; nudge ("az", a, -180, 180); return true; }
    if (kc == KeyPress::rightKey) { float a = p ("az") + (fine ? 1.0f : 5.0f); if (a > 180.0f) a -= 360.0f;  nudge ("az", a, -180, 180); return true; }
    if (kc == KeyPress::upKey)    { nudge ("dist", p ("dist") * (fine ? 1.02f : 1.12f), 0.3f, 100.0f); return true; }
    if (kc == KeyPress::downKey)  { nudge ("dist", p ("dist") / (fine ? 1.02f : 1.12f), 0.3f, 100.0f); return true; }
    if (kc == KeyPress::pageUpKey)   { nudge ("el", p ("el") + (fine ? 1.0f : 5.0f), -90, 90); return true; }
    if (kc == KeyPress::pageDownKey) { nudge ("el", p ("el") - (fine ? 1.0f : 5.0f), -90, 90); return true; }
    return false;
}

void SceneView::updateDescription()
{
    const float az = p ("az"), el = p ("el"), d = p ("dist");
    String side = std::abs (az) < 2.0f ? "in front" : std::abs (az) > 178.0f ? "behind"
                : String (std::abs (roundToInt (az))) + (az > 0 ? " degrees right" : " degrees left");
    String h = std::abs (el) < 2.0f ? "at ear level" : String (std::abs (roundToInt (el))) + (el > 0 ? " degrees up" : " degrees down");
    setDescription ("Sound " + side + ", " + String (d, 1) + " metres away, " + h + ". " + describe ("scene"));
}

void SceneView::timerCallback()
{
    static int n = 0;
    if (ctx.settings.reducedMotion && (++n % 3) != 0) return;
    repaint();
}

void SceneView::paint (Graphics& g)
{
    const auto& t = ctx.lnf.theme();
    auto& e = ctx.proc.engine;
    auto r = plot();
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;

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

    // speakers of the current layout, on the outer ring (height rings drawn inside)
    if (auto* L = ctx.proc.activeLayout())
    {
        if (L->kind == Spatial::Kind::speakers || L->kind == Spatial::Kind::stereo)
            for (auto& s : L->speakers)
            {
                const float rr = rad * 0.96f * std::cos (s.el * 0.0174533f);
                const Point<float> q (c.x + rr * std::sin (s.az * 0.0174533f), c.y - rr * std::cos (s.az * 0.0174533f));
                auto box = Rectangle<float> (8.0f, 8.0f).withCentre (q);
                g.setColour (t.dim);
                if (s.el < -5.0f) g.fillRoundedRectangle (box, 1.5f);       // below: filled
                else g.drawRoundedRectangle (box, 1.5f, 1.2f);               // ear level or above: outline
            }
    }

    // path preview
    migr::Params prm;
    ctx.proc.readParams (prm);
    auto pts = ctx.proc.getPath();
    if (prm.pathMode != migr::PathFree)
    {
        Path path;
        for (int i = 0; i <= 160; ++i)
        {
            float q[3];
            migr::Engine::pathPosition (prm, pts.data(), (int) pts.size(), prm.pathMode, i / 160.0, q);
            auto s = toScreen (q[0], q[1]);
            if (i == 0) path.startNewSubPath (s); else path.lineTo (s);
        }
        Path dashed;
        const float dash[] = { 6.0f, 5.0f };
        PathStrokeType (2.0f).createDashedStroke (dashed, path, dash, 2);
        g.setColour (t.space.withAlpha (0.85f));
        g.fillPath (dashed);
    }
    if (prm.pathMode == migr::PathDrawn)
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
    else
    {
        // where the knobs put the sound (the anchor of the path)
        float x, y, z;
        Spatial::toXYZ (prm.az, prm.el, prm.dist, x, y, z);
        auto s = toScreen (x, y);
        g.setColour (t.motion.withAlpha (0.7f));
        g.drawEllipse (Rectangle<float> (18, 18).withCentre (s), 1.5f);
    }

    // swarm
    if (prm.swarmOn)
    {
        g.setColour (t.space);
        for (int k = 0; k < migr::kMaxAgents; ++k)
        {
            if (! e.viewAgentOn[(size_t) k].load()) continue;
            auto s = toScreen (e.viewAgent[(size_t) k][0].load(), e.viewAgent[(size_t) k][1].load());
            if (! r.expanded (6).contains (s)) continue;
            g.fillEllipse (Rectangle<float> (4.5f, 4.5f).withCentre (s));
        }
        auto ac = toScreen (e.viewAX.load(), e.viewAY.load());
        g.setColour (t.space.withAlpha (0.6f));
        const float sp = prm.spread / range * rad;
        Path ring; ring.addEllipse (Rectangle<float> (sp * 2, sp * 2).withCentre (ac));
        Path dr; const float dash[] = { 4.0f, 6.0f };
        PathStrokeType (1.0f).createDashedStroke (dr, ring, dash, 2);
        g.fillPath (dr);
    }

    // the lead
    {
        const float x = e.viewX.load(), y = e.viewY.load(), z = e.viewZ.load();
        auto s = toScreen (x, y);
        const bool outside = ! r.contains (s);
        if (outside)
        {
            auto d = s - c;
            s = c + d * (rad / jmax (1.0f, d.getDistanceFromOrigin()));
        }
        const bool audible = prm.leadOn || ! prm.swarmOn;
        g.setColour (t.motion.withAlpha (audible ? 0.15f : 0.06f));
        g.fillEllipse (Rectangle<float> (40, 40).withCentre (s));
        g.setColour (audible ? t.motion : t.motion.withAlpha (0.5f));
        if (z < -0.2f) g.drawEllipse (Rectangle<float> (20, 20).withCentre (s), 3.0f);   // below: hollow
        else g.fillEllipse (Rectangle<float> (20, 20).withCentre (s));
        float az, el, d;
        Spatial::toDirection (x, y, z, az, el, d);
        const float v = e.viewSpeed.load(), pitch = e.viewPitch.load();
        String label = String (d, 1) + " m";
        if (std::abs (el) >= 1.0f) label << "  " << (el > 0 ? "+" : "") << roundToInt (el) << String (juce::CharPointer_UTF8 ("\xc2\xb0"));
        if (v > 0.05f) label << "  " << String (v, 1) << " m/s";
        if (std::abs (pitch - 1.0f) > 0.002f) label << "  pitch " << (pitch > 1 ? "+" : "") << String ((pitch - 1.0f) * 100.0f, 1) << " %";
        g.setFont (ctx.settings.mono (12.0f));
        g.drawText (label, Rectangle<float> (s.x + 16, s.y + 10, 260, 16), Justification::left);
    }

    // listener
    g.setColour (t.panel);
    g.fillEllipse (Rectangle<float> (26, 26).withCentre (c));
    g.setColour (t.text);
    g.drawEllipse (Rectangle<float> (26, 26).withCentre (c), 1.5f);
    Path nose; nose.startNewSubPath (c.x - 6, c.y - 12); nose.lineTo (c.x, c.y - 20); nose.lineTo (c.x + 6, c.y - 12);
    g.strokePath (nose, PathStrokeType (1.5f));

    // legend
    g.setColour (t.dim);
    g.setFont (ctx.settings.body (12.5f));
    const String legend = prm.pathMode == migr::PathDrawn
        ? "Click: add point  |  Drag: move  |  Alt-drag: height  |  Double-click: delete"
        : "Drag: direction and distance  |  Alt or right-drag: height  |  Wheel: distance  |  Arrows, Page Up/Down";
    g.drawText (legend, getLocalBounds().removeFromBottom (24).reduced (14, 0), Justification::centredLeft);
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
    const float el = ctx.proc.apvts.getRawParameterValue ("el")->load();
    const float a = el * 0.0174533f;
    const Point<float> s (cx + rad * 2.2f * std::cos (a), base - rad * std::sin (a));
    g.setColour (t.motion);
    g.fillEllipse (Rectangle<float> (12, 12).withCentre (s));
    g.setColour (t.dim);
    g.setFont (ctx.settings.display (11.0f));
    g.drawText ("SIDE VIEW  -90 to +90", r.removeFromTop (14), Justification::left);
    g.setFont (ctx.settings.mono (12.0f));
    g.setColour (t.motion);
    g.drawText ((el > 0 ? "+" : "") + String (roundToInt (el)) + String (juce::CharPointer_UTF8 ("\xc2\xb0")),
                Rectangle<float> (s.x + 10, s.y - 18, 60, 14), Justification::left);
    focusRing (g, *this, t);
}

void ElevationView::setFrom (Point<float> pos)
{
    auto r = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    const float base = r.getCentreY() + r.getHeight() * 0.1f, rad = r.getHeight() * 0.55f;
    const float el = std::asin (jlimit (-1.0f, 1.0f, (base - pos.y) / rad)) * 57.2958f;
    if (auto* prm = ctx.proc.apvts.getParameter ("el")) prm->setValueNotifyingHost (prm->convertTo0to1 (el));
}

void ElevationView::mouseDown (const MouseEvent& e) { if (auto* p = ctx.proc.apvts.getParameter ("el")) p->beginChangeGesture(); setFrom (e.position); }
void ElevationView::mouseDrag (const MouseEvent& e) { setFrom (e.position); }
void ElevationView::mouseUp (const MouseEvent&)     { if (auto* p = ctx.proc.apvts.getParameter ("el")) p->endChangeGesture(); }
void ElevationView::mouseEnter (const MouseEvent&)  { ctx.hint (describe ("elevation")); }

bool ElevationView::keyPressed (const KeyPress& k)
{
    float d = 0.0f;
    if (k.getKeyCode() == KeyPress::upKey) d = 5.0f;
    else if (k.getKeyCode() == KeyPress::downKey) d = -5.0f;
    else return false;
    if (k.getModifiers().isShiftDown()) d *= 0.2f;
    if (auto* p = ctx.proc.apvts.getParameter ("el"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (jlimit (-90.0f, 90.0f, p->convertFrom0to1 (p->getValue()) + d)));
        p->endChangeGesture();
    }
    return true;
}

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
        "In Reaper, set the track to the number of channels shown (Route > Track channels).\n\n"
        "2. In Scene, drag the orange sound around you, or pick a path (Orbit, Pass-by, Figure 8, Random walk, or Drawn) and set its Speed: "
        "Doppler, distance and air follow.\n\n"
        "3. In Swarm, pick a behaviour (Murmuration, Crowd, Insects, Rain, Choir) and turn it into a flock of up to 256 copies of your sound.\n\n"
        "Shortcuts: 1, 2, 3 = views  |  H or F1 = this help  |  D = display  |  Esc = close  |  Tab = next control  |  "
        "arrows = adjust (Shift = fine)  |  in the scene: arrows = direction and distance, Page Up/Down = height.\n\n"
        "Safety: the output never goes above the ceiling; numbers that go wrong are caught and the sound restarts cleanly; "
        "PANIC fades everything out and clears the room and the swarm.\n\n"
        "Reaper tip: for keyboard shortcuts, enable \"Send all keyboard input to plug-in\" in the FX window's + menu.";
    g.drawFittedText (text, r, Justification::topLeft, 30, 1.0f);
}

//==============================================================================
Content::Content (MigrationsProcessor& p, Settings& s, LookAndFeel& l)
    : proc (p), settings (s), lnf (l), ctx { p, s, l, [this] (const String& h) { hint (h); } }
{
    setWantsKeyboardFocus (true);
    settings.addListener (this);

    // ---- header
    int ti = 0;
    for (auto name : { "Scene", "Swarm", "Output & Safety" })
    {
        auto* b = tabs.add (new Hinted<TextButton> (name));
        b->setRadioGroupId (77);
        b->setWantsKeyboardFocus (true);
        b->setTitle (String ("View: ") + name);
        b->onClick = [this, ti] { showTab (ti); };
        b->onHint = [this, ti] { hint ("Shows the " + String (ti == 0 ? "scene: placement, paths, Doppler and room" : ti == 1 ? "swarm: crowds, flocks and insects" : "output format and the safety settings") + ". Shortcut: " + String (ti + 1) + "."); };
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
    pathModes = std::make_unique<Segmented> (ctx, "pathMode", "Path");
    viewRange.addItemList ({ "5 m", "10 m", "20 m", "50 m", "100 m" }, 1);
    viewRange.setSelectedId (3, dontSendNotification);
    viewRange.setTitle ("View range");
    viewRange.onChange = [this]
    {
        static const float rr[] = { 5, 10, 20, 50, 100 };
        const float v = rr[jlimit (0, 4, viewRange.getSelectedItemIndex())];
        scene->range = v; swarmScene->range = v;
    };
    viewRangeLabel.setText ("View", dontSendNotification);
    clearPath.onClick = [this] { proc.setPath ({}); };
    for (auto* c : std::initializer_list<Component*> { scene.get(), elevation.get(), pathModes.get(), &viewRange, &viewRangeLabel, &clearPath })
        addAndMakeVisible (c);

    sceneRight = std::make_unique<Stack> (ctx);
    sceneRight->heading ("POSITION");
    sceneRight->add (row ("az"), kRowH); sceneRight->add (row ("el"), kRowH); sceneRight->add (row ("dist"), kRowH);
    sceneRight->heading ("SHAPE");
    sceneRight->add (row ("width"), kRowH); sceneRight->add (row ("focus"), kRowH); sceneRight->add (row ("nearField", "Near-field"), kRowH);
    dopplerT = std::make_unique<ToggleRow> (ctx, "doppler", "Doppler on");
    sceneRight->heading ("MOTION  /  DOPPLER", dopplerT.get());
    sceneRight->add (row ("speed"), kRowH); sceneRight->add (row ("pathSize"), kRowH); sceneRight->add (row ("smoothing"), kRowH);
    sceneRight->add (row ("dopplerAmount", "Doppler amount"), kRowH); sceneRight->add (row ("distLaw"), kRowH); sceneRight->add (row ("occlusion"), kRowH);
    {
        auto* flow = new Flow(); owned.add (flow);
        airT = std::make_unique<ToggleRow> (ctx, "airAbs", "Air");
        reverseT = std::make_unique<ToggleRow> (ctx, "reverse", "Reverse");
        syncT = std::make_unique<ToggleRow> (ctx, "sync", "Sync");
        loopT = std::make_unique<ToggleRow> (ctx, "loopDrawn", "Loop drawn");
        flow->add (*airT); flow->add (*reverseT); flow->add (*syncT); flow->add (*loopT);
        sceneRight->add (*flow, kRowH);
        syncDiv = std::make_unique<ChoiceRow> (ctx, "syncDiv", "Sync cycle");
        sceneRight->add (*syncDiv, kRowH);
    }
    roomPreset.addItemList (MigrationsProcessor::roomPresetNames(), 1);
    roomPreset.setTextWhenNothingSelected ("Room preset...");
    roomPreset.setTitle ("Room preset");
    roomPreset.onChange = [this]
    {
        if (roomPreset.getSelectedItemIndex() >= 0) proc.applyRoomPreset (roomPreset.getSelectedItemIndex());
    };
    sceneRight->heading ("ROOM", &roomPreset);
    sceneRight->add (row ("roomSize", "Size"), kRowH); sceneRight->add (row ("roomDecay"), kRowH); sceneRight->add (row ("roomDamp"), kRowH);
    sceneRight->add (row ("reflDb"), kRowH); sceneRight->add (row ("revDb"), kRowH);
    addAndMakeVisible (*sceneRight);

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
    swarmRight->heading ("AGENTS", swarmOnT.get());
    swarmRight->add (row ("agents", "Count"), kRowH); swarmRight->add (row ("spread"), kRowH); swarmRight->add (row ("swarmSpeed", "Speed"), kRowH);
    swarmRight->heading ("FLOCKING");
    for (auto id : { "cohesion", "separation", "alignment", "wander", "attract", "height" }) swarmRight->add (row (id), kRowH);
    swarmRight->heading ("VARIATION");
    for (auto id : { "pitchJitter", "timeSpread", "levelSpread", "density", "grainMs" }) swarmRight->add (row (id), kRowH);
    swarmRight->heading ("SOURCE");
    sourceC = std::make_unique<ChoiceRow> (ctx, "swarmSource", "Source");
    swarmRight->add (*sourceC, kRowH);
    swarmRight->add (row ("seed"), kRowH); swarmRight->add (row ("swarmDb", "Swarm level"), kRowH);
    {
        auto* flow = new Flow(); owned.add (flow);
        agentDopT = std::make_unique<ToggleRow> (ctx, "agentDoppler", "Per-agent Doppler");
        leadOnT = std::make_unique<ToggleRow> (ctx, "leadOn", "Keep lead source");
        flow->add (*agentDopT); flow->add (*leadOnT);
        swarmRight->add (*flow, kRowH);
    }
    swarmRight->add (row ("leadDb", "Lead level"), kRowH);
    addAndMakeVisible (*swarmRight);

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
    }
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
    tab = jlimit (0, 2, i);
    for (int k = 0; k < tabs.size(); ++k) tabs[k]->setToggleState (k == tab, dontSendNotification);
    updateVisibility();
    resized();
    repaint();
}

void Content::updateVisibility()
{
    const bool s0 = tab == 0, s1 = tab == 1, s2 = tab == 2;
    for (Component* c : std::initializer_list<Component*> { scene.get(), elevation.get(), pathModes.get(), &viewRange, &viewRangeLabel, sceneRight.get() })
        c->setVisible (s0);
    clearPath.setVisible (s0 && (int) proc.apvts.getRawParameterValue ("pathMode")->load() == migr::PathDrawn);
    swarmScene->setVisible (s1);
    swarmRight->setVisible (s1);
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
    if (ch == '1' || ch == '2' || ch == '3') { showTab (ch - '1'); return true; }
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
    outChip.setText (L ? String (L->name) + "  |  " + String (outCh) + " ch" : String(), dontSendNotification);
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

    if (tab == 0) clearPath.setVisible ((int) proc.apvts.getRawParameterValue ("pathMode")->load() == migr::PathDrawn);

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
    auto right = m.removeFromRight (470);
    sceneRight->setBounds (right.withTrimmedTop (4));
    swarmRight->setBounds (right.withTrimmedTop (4));
    auto left = m;
    auto tool = left.removeFromTop (48).reduced (12, 8);
    viewRange.setBounds (tool.removeFromRight (90));
    viewRangeLabel.setBounds (tool.removeFromRight (44));
    clearPath.setBounds (tool.removeFromRight (140).reduced (4, 0));
    pathModes->setBounds (tool);
    elevation->setBounds (left.removeFromBottom (96));
    scene->setBounds (left);

    auto sl = m;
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
    if (tab == 0 || tab == 1) g.fillRect (main.withTrimmedLeft (main.getWidth() - 470));
    if (tab == 2) { g.fillRect (main.withWidth (360)); g.fillRect (main.withTrimmedLeft (main.getWidth() - 420)); }
    g.setColour (t.line);
    if (tab == 0 || tab == 1)
    {
        g.drawVerticalLine (main.getRight() - 470, (float) main.getY(), (float) main.getBottom());
        g.drawHorizontalLine (main.getY() + 48, 0.0f, (float) (main.getRight() - 470));
    }
    if (tab == 0) g.drawHorizontalLine (main.getBottom() - 96, 0.0f, (float) (main.getRight() - 470));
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
