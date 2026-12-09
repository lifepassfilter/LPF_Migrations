// Renders the three views of the editor to PNG files (for the README and for checking the layout).
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    MigrationsProcessor p;
    p.setPlayConfigDetails (16, 64, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    auto set = [&p] (const juce::String& id, float v) { if (auto* q = p.apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    const juce::String mode = argc > 2 ? juce::String (argv[2]) : juce::String();
    const bool stadium = mode.startsWith ("stadium"), single = mode.isNotEmpty();
    set ("output", 15);                   // 7.1.4
    set ("formRadius", 7); set ("formRotate", 0.08f);
    set ("s4follow", 0); set ("s4path", 2); set ("s4az", 60); set ("s4dist", 5); set ("s4speed", 14); set ("pathSize", 18);
    if (stadium) { p.applySwarmPreset (2); }
    if (mode == "flock" || mode == "persource") p.applySwarmPreset (0);
    if (mode == "mod" || mode == "modscene")
    {
        set ("lfo1rate", 0.5f); set ("mod1lfo", 1); set ("mod1dest", (float) migr::kModAllBase); set ("mod1amt", 0.3f);
        set ("lfo2shape", (float) migr::LfoRandomSmooth); set ("lfo2rate", 1.5f); set ("lfo2smooth", 0.4f);
        set ("mod2lfo", 2); set ("mod2dest", (float) (1 + migr::MGFormRadius)); set ("mod2amt", 0.25f);
        set ("lfo3shape", (float) migr::LfoSquare); set ("lfo3sync", 1); set ("lfo3div", 3);
        set ("mod3lfo", 3); set ("mod3dest", (float) (migr::kModSrcBase + migr::MSLevel)); set ("mod3amt", -0.5f);
    }
    if (mode.contains ("persource") || mode == "stadiumper") { set ("swarmMode", 1); set ("spread", 3); set ("s2swShare", 0.5f); }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);   // the layout gets built on the message thread
    juce::AudioBuffer<float> buf (64, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 500; ++b)
    {
        buf.clear();
        for (int c = 0; c < 6; ++c)
            for (int i = 0; i < 512; ++i) buf.setSample (c, i, 0.2f * std::sin ((float) (b * 512 + i) * (0.03f + 0.01f * (float) c)));
        p.processBlock (buf, midi);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto* me = dynamic_cast<migrui::MigrationsEditor*> (ed.get());
    const char* names[] = { "screenshot-scene.png", "screenshot-swarm.png", "screenshot-output.png" };
    const int first = single ? 1 : 0, last = single ? 1 : 2;
    for (int t = first; t <= last; ++t)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        me->closePanels();
        me->showTab (mode == "mod" ? 3 : mode == "speakers" ? 2 : (mode == "gesture" || mode == "top" || mode == "3d" || mode == "modscene") ? 0 : t);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        if (mode == "speakers") me->getContent().openSpeakerEditor();
        if (mode == "top") me->getContent().setTopView (true);
        if (mode == "gesture")
        {
            // a recorded loop for source 1: a wobbly circle, slow then fast
            migr::Gesture g;
            for (int i = 0; i <= 200; ++i)
            {
                const float u = (float) i / 200.0f, a = 6.2832f * u;
                const float r = 7.0f + 2.5f * std::sin (3 * a);
                g.pts.push_back ({ r * std::sin (a), r * std::cos (a), 0.0f, 4.0f * std::pow (u, 1.3f) });
            }
            g.beats = 8.0f; g.songAligned = false;
            p.setGesture (1, g);
            {
                juce::MemoryBlock mb; p.getStateInformation (mb);
                MigrationsProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
                const auto& r = q.gestureRef (1);
                std::printf ("state round trip: %d points (expected %d), %.2f s, %.1f beats\n", (int) r.pts.size(), (int) g.pts.size(), r.durSec, r.beats);
            }
            set ("s1follow", 0); set ("s1path", (float) migr::PathGesture); set ("sync", 1);
            me->getContent().setTopView (true);
            me->getContent().selectSourcePublic (0);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = dir.getChildFile (single ? "screenshot-" + mode + ".png" : juce::String (names[t]));
        f.deleteFile();
        juce::FileOutputStream out (f);
        juce::PNGImageFormat png;
        png.writeImageToStream (img, out);
        std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
    }
    ed.reset();
    return 0;
}
