// Renders the three views of the editor to PNG files (for the README and for checking the layout).
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    MigrationsProcessor p;
    p.setPlayConfigDetails (2, 64, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    auto set = [&p] (const char* id, float v) { if (auto* q = p.apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("output", 18); set ("pathMode", 2); set ("az", 60); set ("dist", 4); set ("pathSize", 18); set ("speed", 14);
    set ("swarmOn", 1); set ("agents", 96); set ("spread", 6);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);   // the layout gets built on the message thread
    juce::AudioBuffer<float> buf (64, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 300; ++b)
    {
        buf.clear();
        for (int i = 0; i < 512; ++i) { const float s = 0.2f * std::sin ((float) (b * 512 + i) * 0.05f); buf.setSample (0, i, s); buf.setSample (1, i, s); }
        p.processBlock (buf, midi);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto* me = dynamic_cast<migrui::MigrationsEditor*> (ed.get());
    const char* names[] = { "screenshot-scene.png", "screenshot-swarm.png", "screenshot-output.png" };
    for (int t = 0; t < 3; ++t)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        me->closePanels();
        me->showTab (t);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = dir.getChildFile (names[t]);
        f.deleteFile();
        juce::FileOutputStream out (f);
        juce::PNGImageFormat png;
        png.writeImageToStream (img, out);
        std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
    }
    ed.reset();
    return 0;
}
