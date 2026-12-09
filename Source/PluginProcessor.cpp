#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace migr;

namespace
{
    const juce::String DEGREE (juce::CharPointer_UTF8 ("\xc2\xb0"));
    using APF = juce::AudioParameterFloat;
    using APC = juce::AudioParameterChoice;
    using APB = juce::AudioParameterBool;
    using API = juce::AudioParameterInt;
    using NR  = juce::NormalisableRange<float>;

    NR skewed (float lo, float hi, float centre, float step = 0.0f)
    {
        NR r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }
    juce::ParameterID pid (const juce::String& s) { return { s, 1 }; }

    juce::AudioParameterFloatAttributes unit (const juce::String& u, int decimals = 1)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel (u)
            .withStringFromValueFunction ([u, decimals] (float v, int)
            {
                const bool deg = u == juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
                return juce::String (v, decimals) + (u.isEmpty() ? juce::String() : (deg ? u : " " + u));
            });
    }
    juce::AudioParameterFloatAttributes percent()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; });
    }
    juce::AudioParameterFloatAttributes decibels (bool offAtMin = false)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([offAtMin] (float v, int)
            {
                if (offAtMin && v <= -59.5f) return juce::String ("Off");
                return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB";
            });
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout MigrationsProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto add = [&p] (auto* x) { p.emplace_back (x); };

    // sources (16): input, level, mute / solo, formation, own placement and path
    const auto inputs = sourceInputNames();
    for (int n = 1; n <= kMaxSources; ++n)
    {
        const juce::String id = "s" + juce::String (n), nm = "Source " + juce::String (n) + " ";
        add (new APC (pid (id + "in"), nm + "Input", inputs, n));
        add (new APF (pid (id + "lvl"), nm + "Level", NR (-60.0f, 12.0f, 0.1f), 0.0f, decibels (true)));
        add (new APB (pid (id + "mute"), nm + "Mute", false));
        add (new APB (pid (id + "solo"), nm + "Solo", false));
        add (new APB (pid (id + "follow"), nm + "Follows Formation", true));
        add (new APF (pid (id + "off"), nm + "Offset in Formation", NR (-180.0f, 180.0f, 0.1f), 0.0f, unit (DEGREE, 0)));
        add (new APF (pid (id + "width"), nm + "Width", NR (0.0f, 180.0f, 0.1f), 0.0f, unit (DEGREE, 0)));
        add (new APF (pid (id + "az"), nm + "Azimuth", NR (-180.0f, 180.0f, 0.1f), (n - 1) * 22.5f > 180.0f ? (n - 1) * 22.5f - 360.0f : (n - 1) * 22.5f, unit (DEGREE, 0)));
        add (new APF (pid (id + "el"), nm + "Elevation", NR (-90.0f, 90.0f, 0.1f), 0.0f, unit (DEGREE, 0)));
        add (new APF (pid (id + "dist"), nm + "Distance", skewed (0.3f, 100.0f, 5.0f, 0.01f), 4.0f, unit ("m", 1)));
        add (new APC (pid (id + "path"), nm + "Path", pathModeNames(), PathFree));
        add (new APF (pid (id + "speed"), nm + "Speed", skewed (0.0f, 3000.0f, 60.0f, 0.01f), 5.0f, unit ("m/s", 1)));
        add (new APF (pid (id + "swDb"), nm + "Swarm Level", NR (-60.0f, 12.0f, 0.1f), 0.0f, decibels (true)));
        add (new APF (pid (id + "swShare"), nm + "Swarm Share", NR (0.0f, 1.0f, 0.001f), 1.0f, percent()));
    }
    add (new APF (pid ("focus"), "Focus", NR (0.0f, 1.0f, 0.001f), 1.0f, percent()));
    add (new APF (pid ("nearField"), "Near-field Boost", NR (0.0f, 1.0f, 0.001f), 0.3f, percent()));
    add (new APB (pid ("leadOn"), "Hear the Sources", false));
    add (new APF (pid ("leadDb"), "Sources Level", NR (-24.0f, 12.0f, 0.1f), 0.0f, decibels()));

    // formation
    add (new APC (pid ("formation"), "Formation", formationNames(), FormCircle));
    add (new APC (pid ("formCentre"), "Formation Centre", centreNames(), 0));
    add (new APF (pid ("formRadius"), "Formation Radius", skewed (0.3f, 60.0f, 6.0f, 0.01f), 6.0f, unit ("m", 1)));
    // half of each side of the slider covers -2..+2 turn/s, the rest goes up to 150 (audio rate)
    add (new APF (pid ("formRotate"), "Formation Rotation", NR (-150.0f, 150.0f, 0.001f, 0.16f, true), 0.05f, unit ("turn/s", 2)));
    add (new APF (pid ("formSpread"), "Formation Spread", NR (0.0f, 1.0f, 0.001f), 1.0f, percent()));
    add (new APF (pid ("formHeight"), "Formation Height", NR (-60.0f, 60.0f, 0.1f), 0.0f, unit (DEGREE, 0)));
    add (new APF (pid ("formWobble"), "Formation Wobble", NR (0.0f, 1.0f, 0.001f), 0.0f, percent()));

    // group path: where the formation centre goes when it is "on the path"
    add (new APF (pid ("az"), "Path Azimuth", NR (-180.0f, 180.0f, 0.1f), 0.0f, unit (DEGREE, 0)));
    add (new APF (pid ("el"), "Path Elevation", NR (-90.0f, 90.0f, 0.1f), 0.0f, unit (DEGREE, 0)));
    add (new APF (pid ("dist"), "Path Distance", skewed (0.3f, 100.0f, 5.0f, 0.01f), 6.0f, unit ("m", 1)));
    add (new APC (pid ("pathMode"), "Path", pathModeNames(), PathFree));
    add (new APF (pid ("speed"), "Speed", skewed (0.0f, 3000.0f, 60.0f, 0.01f), 5.0f, unit ("m/s", 1)));
    add (new APF (pid ("pathSize"), "Path Size", skewed (1.0f, 200.0f, 20.0f, 0.1f), 20.0f, unit ("m", 1)));
    add (new APF (pid ("smoothing"), "Smoothing", skewed (5.0f, 1000.0f, 80.0f, 1.0f), 60.0f, unit ("ms", 0)));
    add (new APB (pid ("reverse"), "Reverse", false));
    add (new APB (pid ("sync"), "Sync to Host", false));
    add (new APC (pid ("syncDiv"), "Cycle Length", syncNames(), 1));
    add (new APB (pid ("loopDrawn"), "Drawn Path Loops", true));
    add (new APC (pid ("formTurnBars"), "Formation Turn (bars)", turnBarsNames(), 4));
    add (new APC (pid ("gestStart"), "Gesture Starts", gestStartNames(), 1));
    add (new APB (pid ("gestLoop"), "Gesture Loops", true));
    add (new APB (pid ("gestPingPong"), "Gesture Ping-Pong", false));
    add (new APB (pid ("gestSnap"), "Gesture Snap to Bars", true));
    add (new APF (pid ("gestSmooth"), "Gesture Smoothing", NR (0.0f, 1.0f, 0.001f), 0.3f, percent()));
    add (new APC (pid ("gestRate"), "Gesture Rate", gestRateNames(), 2));

    // distance & Doppler
    add (new APB (pid ("doppler"), "Doppler", true));
    add (new APF (pid ("dopplerAmount"), "Doppler Amount", NR (0.0f, 1.0f, 0.001f), 1.0f, percent()));
    add (new APB (pid ("airAbs"), "Air Absorption", true));
    add (new APF (pid ("distLaw"), "Distance Law", NR (0.0f, 2.0f, 0.01f), 1.0f, unit ("", 2)));
    add (new APF (pid ("occlusion"), "Occlusion", NR (0.0f, 1.0f, 0.001f), 0.0f, percent()));

    // room
    add (new APF (pid ("roomSize"), "Room Size", skewed (3.0f, 60.0f, 14.0f, 0.1f), 14.0f, unit ("m", 1)));
    add (new APF (pid ("roomDecay"), "Decay", skewed (0.1f, 12.0f, 1.5f, 0.01f), 1.4f, unit ("s", 2)));
    add (new APF (pid ("roomDamp"), "Damping", NR (0.0f, 1.0f, 0.001f), 0.4f, percent()));
    add (new APF (pid ("reflDb"), "Reflections", NR (-60.0f, 0.0f, 0.1f), -14.0f, decibels (true)));
    add (new APF (pid ("revDb"), "Reverb", NR (-60.0f, 0.0f, 0.1f), -22.0f, decibels (true)));

    // swarm
    add (new APB (pid ("swarmOn"), "Swarm", false));
    add (new API (pid ("agents"), "Agents", 1, kMaxAgents, 48));
    add (new APF (pid ("spread"), "Spread", skewed (0.5f, 100.0f, 10.0f, 0.1f), 8.0f, unit ("m", 1)));
    add (new APF (pid ("swarmSpeed"), "Swarm Speed", skewed (0.0f, 500.0f, 30.0f, 0.01f), 4.0f, unit ("m/s", 1)));
    add (new APC (pid ("dopplerRange"), "Doppler Range", dopplerRangeNames(), 0));

    // ---- modulation: 16 LFOs and 16 slots
    for (int k = 1; k <= kLfos; ++k)
    {
        const juce::String id = "lfo" + juce::String (k), nm = "LFO " + juce::String (k) + " ";
        add (new APC (pid (id + "shape"), nm + "Shape", lfoShapeNames(), LfoSine));
        add (new APF (pid (id + "rate"), nm + "Rate", skewed (0.01f, 150.0f, 2.0f, 0.001f), 0.5f, unit ("Hz", 2)));
        add (new APB (pid (id + "sync"), nm + "Sync", false));
        add (new APC (pid (id + "div"), nm + "Sync Length", lfoDivNames(), 5));
        add (new APF (pid (id + "phase"), nm + "Phase", NR (0.0f, 360.0f, 0.1f), 0.0f, unit (DEGREE, 0)));
        add (new APF (pid (id + "smooth"), nm + "Smooth", NR (0.0f, 1.0f, 0.001f), 0.0f, percent()));
        add (new APF (pid (id + "rand"), nm + "Random", NR (0.0f, 1.0f, 0.001f), 0.0f, percent()));
        add (new APB (pid (id + "bi"), nm + "Bipolar", true));
        add (new APB (pid (id + "retrig"), nm + "Retrigger", false));
    }
    {
        juce::StringArray lfoNames { "Off" };
        for (int k = 1; k <= kLfos; ++k) lfoNames.add ("LFO " + juce::String (k));
        for (int n = 1; n <= kModSlots; ++n)
        {
            const juce::String id = "mod" + juce::String (n), nm = "Mod " + juce::String (n) + " ";
            add (new APC (pid (id + "lfo"), nm + "Source", lfoNames, 0));
            add (new juce::AudioParameterInt (pid (id + "dest"), nm + "Destination", 0, kModDests - 1, 0,
                                              juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return modDestName (v); })));
            add (new APF (pid (id + "amt"), nm + "Amount", NR (-1.0f, 1.0f, 0.001f), 0.0f, percent()));
            add (new APF (pid (id + "spread"), nm + "Phase Spread", NR (0.0f, 1.0f, 0.001f), 1.0f, percent()));
        }
    }
    add (new APF (pid ("cohesion"), "Cohesion", NR (0.0f, 1.0f, 0.001f), 0.5f, percent()));
    add (new APF (pid ("separation"), "Separation", NR (0.0f, 1.0f, 0.001f), 0.4f, percent()));
    add (new APF (pid ("alignment"), "Alignment", NR (0.0f, 1.0f, 0.001f), 0.6f, percent()));
    add (new APF (pid ("wander"), "Wander", NR (0.0f, 1.0f, 0.001f), 0.3f, percent()));
    add (new APF (pid ("attract"), "Attraction", NR (0.0f, 1.0f, 0.001f), 0.5f, percent()));
    add (new APF (pid ("height"), "Height", NR (0.0f, 1.0f, 0.001f), 0.3f, percent()));
    add (new APF (pid ("pitchJitter"), "Pitch Jitter", skewed (0.0f, 1200.0f, 100.0f, 0.1f), 20.0f, unit ("ct", 0)));
    add (new APF (pid ("timeSpread"), "Time Spread", skewed (0.0f, 2000.0f, 200.0f, 0.1f), 200.0f, unit ("ms", 0)));
    add (new APF (pid ("levelSpread"), "Level Spread", NR (0.0f, 24.0f, 0.1f), 6.0f, unit ("dB", 1)));
    add (new APF (pid ("density"), "Density", NR (0.0f, 1.0f, 0.001f), 1.0f, percent()));
    add (new APF (pid ("grainMs"), "Event Length", skewed (10.0f, 1000.0f, 150.0f, 0.1f), 180.0f, unit ("ms", 0)));
    add (new APC (pid ("swarmSource"), "Voices Read", swarmSourceNames(), SrcLive));
    add (new APB (pid ("agentDoppler"), "Per-agent Doppler", true));
    add (new API (pid ("seed"), "Seed", 1, 999, 1));
    add (new APF (pid ("swarmDb"), "Swarm Level", NR (-24.0f, 24.0f, 0.1f), 0.0f, decibels()));
    add (new APC (pid ("swarmLayout"), "Swarm Layout", layoutNames(), LayoutFlock));
    add (new APC (pid ("swarmMode"), "Swarm Mode", swarmModeNames(), SwarmMixed));
    add (new APF (pid ("stadiumSize"), "Stadium Size", skewed (40.0f, 400.0f, 180.0f, 1.0f), 200.0f, unit ("m", 0)));
    add (new API (pid ("tiers"), "Tiers", 1, 4, 3));
    add (new APC (pid ("listenerPos"), "Listener", listenerNames(), 0));
    add (new APF (pid ("mass"), "Mass Layer", NR (0.0f, 1.0f, 0.001f), 0.0f, percent()));
    add (new APF (pid ("swell"), "Swell", NR (0.0f, 1.0f, 0.001f), 0.0f, percent()));
    add (new APF (pid ("swellSec"), "Swell Speed", skewed (2.0f, 60.0f, 12.0f, 0.1f), 12.0f, unit ("s", 1)));
    add (new APF (pid ("wave"), "Wave", NR (0.0f, 1.0f, 0.001f), 0.0f, percent()));
    add (new APF (pid ("chant"), "Chant Sync", NR (0.0f, 1.0f, 0.001f), 0.0f, percent()));

    // output & safety
    juce::StringArray outs;
    for (int i = 0; i < Spatial::numOutputChoices; ++i) outs.add (Spatial::outputNames[i]);
    add (new APC (pid ("output"), "Output Format", outs, 0));
    add (new APB (pid ("frontCentre"), "Ring Starts at Front Centre", false));
    add (new APB (pid ("lfe"), "Feed LFE", false));
    add (new APF (pid ("outDb"), "Output", NR (-24.0f, 12.0f, 0.1f), 0.0f, decibels()));
    add (new APF (pid ("ceiling"), "Ceiling", NR (-12.0f, 0.0f, 0.1f), -0.3f, decibels()));
    add (new APB (pid ("softClip"), "Soft Clipper", true));
    add (new APB (pid ("dcBlock"), "DC Blocker", true));
    add (new APB (pid ("muteMismatch"), "Mute When Track Too Narrow", false));
    add (new APB (pid ("fadeIn"), "Fade In on Load", true));
    add (new APF (pid ("cpuGuard"), "CPU Guard", NR (30.0f, 100.0f, 1.0f), 70.0f, unit ("%", 0)));
    add (new APB (pid ("autoThin"), "Thin Swarm When CPU Is High", true));

    return { p.begin(), p.end() };
}

juce::StringArray MigrationsProcessor::roomPresetNames()
{
    return { "Dry (no room)", "Small room", "Studio", "Medium hall", "Large hall", "Cathedral", "Forest", "Open field", "Stadium" };
}

juce::StringArray MigrationsProcessor::swarmPresetNames()
{
    return { "Murmuration", "Crowd", "Stadium", "Insects", "Rain", "Choir" };
}

// VST3 cannot describe a bus of "N discrete channels" (JUCE has no VST3 speaker
// arrangement for it), so a host such as Reaper falls back to stereo. An Ambisonics bus
// of the same size (or the next size up) is describable and gives the host plain
// channels 1..N, in order. AU and the standalone app keep plain discrete channels.
static juce::AudioChannelSet defaultOutputBus (int channels)
{
    if (juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_VST3)
        for (int order = 1; order <= 7; ++order)
            if ((order + 1) * (order + 1) >= channels)
                return juce::AudioChannelSet::ambisonic (order);
    return juce::AudioChannelSet::discreteChannels (channels);
}

//==============================================================================
MigrationsProcessor::MigrationsProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  defaultOutputBus (kMaxInputs), true)
                          .withOutput ("Output", defaultOutputBus (Spatial::maxChannels), true)),
      apvts (*this, nullptr, "MIGRATIONS", createLayout())
{
    static const char* const fields[14] = { "in", "lvl", "mute", "solo", "follow", "off", "width", "az", "el", "dist", "path", "speed", "swDb", "swShare" };
    for (int n = 0; n < kMaxSources; ++n)
        for (int k = 0; k < 14; ++k)
            srcParam[(size_t) n][(size_t) k] = apvts.getRawParameterValue ("s" + juce::String (n + 1) + fields[k]);
    static const char* const lf[9] = { "shape", "rate", "sync", "div", "phase", "smooth", "rand", "bi", "retrig" };
    for (int k = 0; k < kLfos; ++k)
        for (int j = 0; j < 9; ++j)
            lfoParam[(size_t) k][(size_t) j] = apvts.getRawParameterValue ("lfo" + juce::String (k + 1) + lf[j]);
    static const char* const mf[4] = { "lfo", "dest", "amt", "spread" };
    for (int n = 0; n < kModSlots; ++n)
        for (int j = 0; j < 4; ++j)
            modParam[(size_t) n][(size_t) j] = apvts.getRawParameterValue ("mod" + juce::String (n + 1) + mf[j]);
    refreshLayout (true);
    startTimerHz (20);
}

MigrationsProcessor::~MigrationsProcessor()
{
    stopTimer();
}

bool MigrationsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // AU / standalone: any output width from 1 to 64 channels; VST3: the 64-channel bus only
    const auto out = layouts.getMainOutputChannelSet();
    if (out.isDisabled() || out.size() > Spatial::maxChannels) return false;
    // VST3: keep the full-width bus. Reaper asks for stereo when the plugin is inserted; if we
    // accepted, the plugin would stay at 2 outputs. Refusing keeps the default bus, and the
    // host routes outputs 1..N to the track channels.
    if (wrapperType == wrapperType_VST3 && out != defaultOutputBus (Spatial::maxChannels)) return false;
    // inputs: up to 16 (VST3: the 16-channel bus only, for the same reason)
    const auto in = layouts.getMainInputChannelSet();
    if (wrapperType == wrapperType_VST3) return in.isDisabled() || in == defaultOutputBus (kMaxInputs);
    return in.isDisabled() || in.size() <= kMaxInputs;
}

void MigrationsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    setLatencySamples (kLookahead);
    blockSeconds = juce::jmax (1, samplesPerBlock) / juce::jmax (1.0, sampleRate);
    readParams (params);
    engine.prepare (sampleRate, samplesPerBlock);
}

//==============================================================================
void MigrationsProcessor::readParams (Params& p) const
{
    auto f = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto i = [&f]   (const char* id) { return (int) std::lround (f (id)); };
    auto b = [&f]   (const char* id) { return f (id) > 0.5f; };

    for (int k = 0; k < kLfos; ++k)
    {
        const auto& q = lfoParam[(size_t) k];
        auto& L = p.lfo[(size_t) k];
        L.shape = (int) std::lround (q[0]->load()); L.rate = q[1]->load(); L.sync = q[2]->load() > 0.5f;
        L.div = (int) std::lround (q[3]->load()); L.phase = q[4]->load(); L.smooth = q[5]->load(); L.random = q[6]->load();
        L.bipolar = q[7]->load() > 0.5f; L.retrig = q[8]->load() > 0.5f;
    }
    for (int n = 0; n < kModSlots; ++n)
    {
        const auto& q = modParam[(size_t) n];
        auto& m = p.mod[(size_t) n];
        m.lfo = (int) std::lround (q[0]->load()); m.dest = (int) std::lround (q[1]->load());
        m.amount = q[2]->load(); m.spread = q[3]->load();
    }
    p.dopplerRange = i ("dopplerRange");
    for (int n = 0; n < kMaxSources; ++n)
    {
        const auto& q = srcParam[(size_t) n];
        auto& sp = p.src[(size_t) n];
        sp.input = (int) std::lround (q[0]->load()); sp.levelDb = q[1]->load() <= -59.5f ? -200.0f : q[1]->load();
        sp.mute = q[2]->load() > 0.5f; sp.solo = q[3]->load() > 0.5f; sp.follow = q[4]->load() > 0.5f;
        sp.offset = q[5]->load(); sp.width = q[6]->load(); sp.az = q[7]->load(); sp.el = q[8]->load();
        sp.dist = q[9]->load(); sp.pathMode = (int) std::lround (q[10]->load()); sp.speed = q[11]->load();
        sp.swarmDb = q[12]->load() <= -59.5f ? -200.0f : q[12]->load(); sp.swarmShare = q[13]->load();
    }
    p.formation = i ("formation"); p.formAroundYou = i ("formCentre") == 0; p.formRadius = f ("formRadius");
    p.formRotate = f ("formRotate"); p.formSpread = f ("formSpread"); p.formHeight = f ("formHeight"); p.formWobble = f ("formWobble");
    p.swarmLayout = i ("swarmLayout"); p.swarmMode = i ("swarmMode"); p.stadiumSize = f ("stadiumSize"); p.tiers = i ("tiers"); p.listenerPos = i ("listenerPos");
    p.mass = f ("mass"); p.swell = f ("swell"); p.swellSec = f ("swellSec"); p.wave = f ("wave"); p.chant = f ("chant");
    p.az = f ("az"); p.el = f ("el"); p.dist = f ("dist"); p.focus = f ("focus");
    p.nearField = f ("nearField"); p.leadOn = b ("leadOn"); p.leadDb = f ("leadDb");
    p.pathMode = i ("pathMode"); p.speed = f ("speed"); p.pathSize = f ("pathSize"); p.smoothingMs = f ("smoothing");
    p.reverse = b ("reverse"); p.sync = b ("sync"); p.syncIndex = i ("syncDiv"); p.loopDrawn = b ("loopDrawn");
    p.formTurnBars = i ("formTurnBars"); p.gestLoop = b ("gestLoop"); p.gestPingPong = b ("gestPingPong");
    p.gestSnap = b ("gestSnap"); p.gestSmooth = f ("gestSmooth"); p.gestRateIndex = i ("gestRate");
    p.doppler = b ("doppler"); p.dopplerAmount = f ("dopplerAmount"); p.airAbs = b ("airAbs");
    p.distLaw = f ("distLaw"); p.occlusion = f ("occlusion");
    p.roomSize = f ("roomSize"); p.roomDecay = f ("roomDecay"); p.roomDamp = f ("roomDamp");
    p.reflDb = f ("reflDb"); p.revDb = f ("revDb");
    p.swarmOn = b ("swarmOn"); p.agents = i ("agents"); p.spread = f ("spread"); p.swarmSpeed = f ("swarmSpeed");
    p.cohesion = f ("cohesion"); p.separation = f ("separation"); p.alignment = f ("alignment");
    p.wander = f ("wander"); p.attract = f ("attract"); p.height = f ("height");
    p.pitchJitter = f ("pitchJitter"); p.timeSpreadMs = f ("timeSpread"); p.levelSpreadDb = f ("levelSpread");
    p.density = f ("density"); p.grainMs = f ("grainMs"); p.swarmSource = i ("swarmSource");
    p.agentDoppler = b ("agentDoppler"); p.seed = i ("seed"); p.swarmDb = f ("swarmDb");
    p.outDb = f ("outDb"); p.ceilingDb = f ("ceiling"); p.softClip = b ("softClip"); p.dcBlock = b ("dcBlock");
    p.lfe = b ("lfe"); p.muteMismatch = b ("muteMismatch"); p.fadeIn = b ("fadeIn");
    p.agentLimit = b ("autoThin") ? agentLimit.load() : kMaxAgents;
}

void MigrationsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    const auto t0 = juce::Time::getHighResolutionTicks();

    readParams (params);
    Transport tr;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            tr.playing = pos->getIsPlaying();
            if (auto t = pos->getTimeInSeconds()) { tr.hasTime = true; tr.timeSec = *t; }
            if (auto q = pos->getPpqPosition())   { tr.hasPpq = true; tr.ppq = *q; }
            if (auto b = pos->getBpm())           tr.bpm = *b;
            if (auto ts = pos->getTimeSignature()) { tr.numerator = ts->numerator; tr.denominator = ts->denominator; }
        }

    engine.process (buffer, juce::jmin (kMaxInputs, getTotalNumInputChannels()), tr, params);

    // CPU guard: when a block takes too long, play fewer agents; give them back slowly
    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    const double blockSec = buffer.getNumSamples() / juce::jmax (1.0, getSampleRate());
    const float load = (float) (used / juce::jmax (1e-6, blockSec));
    cpuLoad.store (cpuLoad.load() * 0.9f + load * 0.1f);
    const float guard = apvts.getRawParameterValue ("cpuGuard")->load() / 100.0f;
    int lim = agentLimit.load();
    if (guard < 0.995f && cpuLoad.load() > guard)            lim = juce::jmax (8, (int) ((float) lim * 0.9f));
    else if (cpuLoad.load() < guard * 0.6f || guard >= 0.995f) lim = juce::jmin (kMaxAgents, lim + 2);
    agentLimit.store (lim);
}

//==============================================================================
void MigrationsProcessor::refreshLayout (bool force)
{
    const juce::ScopedLock sl (layoutLock);
    const int choice = (int) std::lround (apvts.getRawParameterValue ("output")->load());
    const bool fc = apvts.getRawParameterValue ("frontCentre")->load() > 0.5f;
    const int key = choice * 2 + (fc ? 1 : 0);
    if (! force && key == layoutKey && (choice != Spatial::outputCustom || builtCustomVersion == customVersion)) return;
    layoutKey = key;

    const Spatial::Layout* l = nullptr;
    if (choice == Spatial::outputCustom)
    {
        if (builtCustomVersion != customVersion || customLayouts.empty())
        {
            std::string err;
            std::shared_ptr<const Spatial::Layout> c;
            if (! customSp.empty()) c = Spatial::buildCustom (customSp, customLayoutName.toStdString(), err);
            if (c == nullptr)
            {
                // nothing loaded yet: a placeholder ring of 8 so the plugin keeps working
                auto ring = Spatial::build (5, fc);
                c = ring;
            }
            customLayouts.push_back (c);
            builtCustomVersion = customVersion;
        }
        l = customLayouts.back().get();
    }
    else
    {
        auto& slot = layoutCache[key];
        if (slot == nullptr) slot = Spatial::build (choice, fc);
        l = slot.get();
    }
    shownLayout = l;
    engine.setLayout (l);
}

void MigrationsProcessor::timerCallback()
{
    refreshLayout (false);
}

void MigrationsProcessor::setParam (const juce::String& id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void MigrationsProcessor::applyRoomPreset (int i)
{
    struct R { float size, decay, damp, refl, rev; };
    static const R r[] = {
        { 14, 1.4f, 0.4f, -60, -60 },    // dry
        { 5, 0.45f, 0.5f, -9, -24 },     // small room
        { 8, 0.7f, 0.6f, -12, -26 },     // studio
        { 18, 1.6f, 0.4f, -12, -18 },    // medium hall
        { 32, 2.8f, 0.35f, -14, -15 },   // large hall
        { 50, 6.0f, 0.3f, -16, -12 },    // cathedral
        { 40, 0.9f, 0.85f, -22, -20 },   // forest: few reflections, soft diffuse tail
        { 60, 0.3f, 0.9f, -30, -40 },    // open field: ground reflection only, nearly dry
        { 60, 2.4f, 0.65f, -14, -14 },   // stadium: far stands answer, long dark tail
    };
    const auto& x = r[juce::jlimit (0, 8, i)];
    setParam ("roomSize", x.size); setParam ("roomDecay", x.decay); setParam ("roomDamp", x.damp);
    setParam ("reflDb", x.refl); setParam ("revDb", x.rev);
}

void MigrationsProcessor::applySwarmPreset (int i)
{
    struct S { float agents, spread, speed, coh, sep, ali, wan, att, height, pitch, time, level, dens, grain; int src; };
    static const S s[] = {
        { 96, 14, 8, 0.7f, 0.35f, 0.85f, 0.25f, 0.5f, 0.45f, 30, 150, 6, 1.0f, 180, SrcLive },     // murmuration
        { 64, 10, 1.2f, 0.2f, 0.8f, 0.1f, 0.6f, 0.3f, 0.05f, 150, 1200, 9, 0.8f, 600, SrcGrains }, // crowd
        { 256, 40, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 300, 2000, 9, 0.7f, 600, SrcGrains },  // stadium
        { 128, 3, 6, 0.4f, 0.5f, 0.2f, 1.0f, 0.7f, 0.8f, 400, 80, 12, 0.6f, 60, SrcGrains },      // insects
        { 200, 20, 0.5f, 0.0f, 1.0f, 0.0f, 0.2f, 0.2f, 0.9f, 600, 1500, 18, 0.25f, 25, SrcGrains }, // rain
        { 24, 6, 0.3f, 0.5f, 0.9f, 0.3f, 0.2f, 0.6f, 0.1f, 15, 40, 3, 1.0f, 400, SrcLive },       // choir
    };
    const auto& x = s[juce::jlimit (0, 5, i)];
    const bool stadium = i == 2;
    setParam ("agents", x.agents); setParam ("spread", x.spread); setParam ("swarmSpeed", x.speed);
    setParam ("cohesion", x.coh); setParam ("separation", x.sep); setParam ("alignment", x.ali);
    setParam ("wander", x.wan); setParam ("attract", x.att); setParam ("height", x.height);
    setParam ("pitchJitter", x.pitch); setParam ("timeSpread", x.time); setParam ("levelSpread", x.level);
    setParam ("density", x.dens); setParam ("grainMs", x.grain); setParam ("swarmSource", (float) x.src);
    setParam ("swarmLayout", stadium ? (float) LayoutStadium : (float) LayoutFlock);
    setParam ("mass", stadium ? 0.7f : 0.0f);
    setParam ("swell", stadium ? 0.45f : 0.0f);
    setParam ("wave", stadium ? 0.3f : 0.0f);
    setParam ("chant", 0.0f);
    if (stadium) { setParam ("swarmDb", 6.0f); applyRoomPreset (8); }
    setParam ("swarmOn", 1.0f);
}

void MigrationsProcessor::applyInputMap (int mode)
{
    // 0: one source per input, 1: one source per stereo pair, 2: everything in source 1
    for (int n = 1; n <= kMaxSources; ++n)
    {
        int choice = 0;
        if (mode == 0) choice = n;
        else if (mode == 1) choice = n <= kMaxInputs / 2 ? kMaxInputs + n : 0;
        else choice = n == 1 ? kInputChoices - 1 : 0;
        setParam ("s" + juce::String (n) + "in", (float) choice);
    }
}

void MigrationsProcessor::switchAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == ab) return;
    abState[ab] = apvts.copyState();
    if (abState[slot].isValid()) apvts.replaceState (abState[slot].createCopy());
    ab = slot;
}

void MigrationsProcessor::setPath (const std::vector<PathPoint>& pts)
{
    pathPoints = pts;
    if ((int) pathPoints.size() > kMaxPathPoints) pathPoints.resize ((size_t) kMaxPathPoints);
    for (auto& q : pathPoints)
    {
        q.x = juce::jlimit (-200.0f, 200.0f, std::isfinite (q.x) ? q.x : 0.0f);
        q.y = juce::jlimit (-200.0f, 200.0f, std::isfinite (q.y) ? q.y : 0.0f);
        q.z = juce::jlimit (-100.0f, 100.0f, std::isfinite (q.z) ? q.z : 0.0f);
    }
    engine.setPath (pathPoints);
}

void MigrationsProcessor::setGesture (int slot, const migr::Gesture& g)
{
    if (slot < 0 || slot >= migr::kGestureSlots) return;
    auto c = g;
    if ((int) c.pts.size() > migr::kMaxGesturePoints) c.pts.resize ((size_t) migr::kMaxGesturePoints);
    float last = 0.0f;
    for (auto& q : c.pts)
    {
        q.x = juce::jlimit (-200.0f, 200.0f, std::isfinite (q.x) ? q.x : 0.0f);
        q.y = juce::jlimit (-200.0f, 200.0f, std::isfinite (q.y) ? q.y : 0.0f);
        q.z = juce::jlimit (-100.0f, 100.0f, std::isfinite (q.z) ? q.z : 0.0f);
        q.t = juce::jmax (last, std::isfinite (q.t) ? q.t : last);      // times never go back
        last = q.t;
    }
    c.durSec = c.pts.empty() ? 0.0f : c.pts.back().t;
    if (! std::isfinite (c.beats) || c.beats < 0.0f) c.beats = 0.0f;
    gestures[(size_t) slot] = c;
    engine.setGesture (slot, c);
}

bool MigrationsProcessor::setCustomLayout (const std::vector<Spatial::Speaker>& sp, const juce::String& name, juce::String& error)
{
    std::string err;
    auto test = Spatial::buildCustom (sp, name.toStdString(), err);
    if (test == nullptr) { error = err; return false; }
    {
        const juce::ScopedLock sl (layoutLock);
        customSp = sp;
        customLayoutName = name.isEmpty() ? juce::String ("My speakers") : name;
        ++customVersion;
    }
    setParam ("output", (float) Spatial::outputCustom);
    refreshLayout (true);
    return true;
}

bool MigrationsProcessor::loadCustomLayout (const juce::File& f, juce::String& error)
{
    if (! f.existsAsFile() || f.getSize() > 1000000) { error = "File missing or too big."; return false; }
    std::vector<Spatial::Speaker> sp;
    std::string name, err;
    if (! Spatial::parseLayoutJson (f.loadFileAsString().toStdString(), sp, name, err)) { error = err; return false; }
    auto test = Spatial::buildCustom (sp, name, err);
    if (test == nullptr) { error = err; return false; }
    {
        const juce::ScopedLock sl (layoutLock);
        customSp = sp;
        customLayoutName = name.empty() ? f.getFileNameWithoutExtension() : juce::String (name);
        ++customVersion;
    }
    setParam ("output", (float) Spatial::outputCustom);
    refreshLayout (true);
    return true;
}

bool MigrationsProcessor::saveCustomLayout (const juce::File& f) const
{
    std::vector<Spatial::Speaker> sp = customSp;
    if (sp.empty() && shownLayout != nullptr)
    {
        for (auto& s : shownLayout->speakers) sp.push_back (s);
        if (shownLayout->lfeChannel >= 0) { Spatial::Speaker l; l.lfe = true; l.channel = shownLayout->lfeChannel; sp.push_back (l); }
    }
    return f.replaceWithText (Spatial::layoutToJson (sp, customLayoutName.isEmpty() ? std::string ("Layout") : customLayoutName.toStdString()));
}

//==============================================================================
void MigrationsProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("PATH"), nullptr);
    state.removeChild (state.getChildWithName ("CUSTOM"), nullptr);
    juce::ValueTree path ("PATH");
    for (auto& q : pathPoints)
    {
        juce::ValueTree pt ("P");
        pt.setProperty ("x", q.x, nullptr); pt.setProperty ("y", q.y, nullptr); pt.setProperty ("z", q.z, nullptr);
        path.appendChild (pt, nullptr);
    }
    state.appendChild (path, nullptr);
    state.removeChild (state.getChildWithName ("GESTURES"), nullptr);
    juce::ValueTree gs ("GESTURES");
    for (int k = 0; k < migr::kGestureSlots; ++k)
    {
        const auto& g = gestures[(size_t) k];
        if (g.pts.size() < 2) continue;
        juce::ValueTree gt ("G");
        gt.setProperty ("slot", k, nullptr); gt.setProperty ("beats", g.beats, nullptr);
        gt.setProperty ("startPpq", g.startPpq, nullptr); gt.setProperty ("startSec", g.startSec, nullptr);
        gt.setProperty ("song", g.songAligned, nullptr);
        // compact: x y z t per point, as text
        juce::String data;
        for (auto& q : g.pts) data << juce::String (q.x, 3) << ' ' << juce::String (q.y, 3) << ' ' << juce::String (q.z, 3) << ' ' << juce::String (q.t, 4) << ' ';
        gt.setProperty ("pts", data, nullptr);
        gs.appendChild (gt, nullptr);
    }
    state.appendChild (gs, nullptr);
    const juce::ScopedLock sl (layoutLock);
    if (! customSp.empty())
    {
        juce::ValueTree c ("CUSTOM");
        c.setProperty ("json", juce::String (Spatial::layoutToJson (customSp, customLayoutName.toStdString())), nullptr);
        state.appendChild (c, nullptr);
    }
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void MigrationsProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    std::vector<PathPoint> pts;
    auto path = tree.getChildWithName ("PATH");
    for (int i = 0; i < path.getNumChildren() && i < kMaxPathPoints; ++i)
    {
        auto pt = path.getChild (i);
        pts.push_back ({ (float) pt.getProperty ("x", 0.0), (float) pt.getProperty ("y", 0.0), (float) pt.getProperty ("z", 0.0) });
    }
    auto custom = tree.getChildWithName ("CUSTOM");
    if (custom.isValid())
    {
        std::vector<Spatial::Speaker> sp;
        std::string name, err;
        if (Spatial::parseLayoutJson (custom.getProperty ("json").toString().toStdString(), sp, name, err)
            && Spatial::buildCustom (sp, name, err) != nullptr)
        {
            const juce::ScopedLock sl (layoutLock);
            customSp = sp; customLayoutName = name; ++customVersion;
        }
    }
    std::array<migr::Gesture, migr::kGestureSlots> gl;
    auto gs = tree.getChildWithName ("GESTURES");
    for (int i = 0; i < gs.getNumChildren(); ++i)
    {
        auto gt = gs.getChild (i);
        const int k = (int) gt.getProperty ("slot", -1);
        if (k < 0 || k >= migr::kGestureSlots) continue;
        auto& g = gl[(size_t) k];
        g.beats = (float) (double) gt.getProperty ("beats", 0.0);
        g.startPpq = (double) gt.getProperty ("startPpq", 0.0);
        g.startSec = (double) gt.getProperty ("startSec", 0.0);
        g.songAligned = (bool) gt.getProperty ("song", false);
        auto tok = juce::StringArray::fromTokens (gt.getProperty ("pts").toString(), " ", "");
        tok.removeEmptyStrings();
        for (int j = 0; j + 3 < tok.size() && (int) g.pts.size() < migr::kMaxGesturePoints; j += 4)
            g.pts.push_back ({ tok[j].getFloatValue(), tok[j + 1].getFloatValue(), tok[j + 2].getFloatValue(), tok[j + 3].getFloatValue() });
    }
    tree.removeChild (tree.getChildWithName ("GESTURES"), nullptr);
    apvts.replaceState (tree);
    setPath (pts);
    for (int k = 0; k < migr::kGestureSlots; ++k) setGesture (k, gl[(size_t) k]);
    refreshLayout (true);
}

juce::AudioProcessorEditor* MigrationsProcessor::createEditor()
{
    return new migrui::MigrationsEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MigrationsProcessor();
}
