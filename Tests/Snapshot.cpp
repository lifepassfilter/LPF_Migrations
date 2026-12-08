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
        me->showTab (t);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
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
