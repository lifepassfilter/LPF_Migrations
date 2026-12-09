// Migrations (Life Pass Filter) — processor: parameters, state, layouts, CPU guard.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <map>
#include "Engine.h"

class MigrationsProcessor : public juce::AudioProcessor,
                             private juce::Timer
{
public:
    MigrationsProcessor();
    ~MigrationsProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor (message thread) -------------------------------------------------
    std::vector<migr::PathPoint> getPath() const { return pathPoints; }
    void setPath (const std::vector<migr::PathPoint>&);
    bool loadCustomLayout (const juce::File&, juce::String& error);
    bool setCustomLayout (const std::vector<Spatial::Speaker>&, const juce::String& name, juce::String& error);
    const migr::Gesture& gestureRef (int slot) const { return gestures[(size_t) juce::jlimit (0, migr::kGestureSlots - 1, slot)]; }
    migr::Gesture getGesture (int slot) const { return slot >= 0 && slot < migr::kGestureSlots ? gestures[(size_t) slot] : migr::Gesture(); }
    void setGesture (int slot, const migr::Gesture&);
    bool saveCustomLayout (const juce::File&) const;
    const std::vector<Spatial::Speaker>& customSpeakers() const { return customSp; }
    juce::String customName() const { return customLayoutName; }
    const Spatial::Layout* activeLayout() const { return shownLayout; }
    void applyRoomPreset (int index);
    void applyInputMap (int mode);
    void applySwarmPreset (int index);
    void panic() { engine.panic(); }
    void setParam (const juce::String& id, float plainValue);

    void switchAB (int slot);           // A/B compare: 0 = A, 1 = B
    int  abSlot() const { return ab; }
    void readParams (migr::Params&) const;

    static juce::StringArray roomPresetNames();
    static juce::StringArray swarmPresetNames();

    juce::AudioProcessorValueTreeState apvts;
    migr::Engine engine;
    std::atomic<float> cpuLoad { 0.0f };       // share of the block time used, 0..1+
    std::atomic<int>   agentLimit { migr::kMaxAgents };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void refreshLayout (bool force);

    migr::Params params;
    std::array<std::array<std::atomic<float>*, 14>, migr::kMaxSources> srcParam {};
    std::array<std::array<std::atomic<float>*, 9>, migr::kLfos> lfoParam {};
    std::array<std::array<std::atomic<float>*, 4>, migr::kModSlots> modParam {};
    juce::ValueTree abState[2];
    int ab = 0;
    double blockSeconds = 0.01;

    // layouts are never freed while the processor lives: the audio thread may still use one
    std::map<int, std::shared_ptr<const Spatial::Layout>> layoutCache;
    std::vector<std::shared_ptr<const Spatial::Layout>> customLayouts;
    const Spatial::Layout* shownLayout = nullptr;
    int layoutKey = -1, customVersion = 0, builtCustomVersion = -1;

    juce::CriticalSection layoutLock;   // message thread vs. hosts that restore state on another thread
    std::vector<Spatial::Speaker> customSp;
    juce::String customLayoutName;
    std::vector<migr::PathPoint> pathPoints;
    std::array<migr::Gesture, migr::kGestureSlots> gestures;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MigrationsProcessor)
};
