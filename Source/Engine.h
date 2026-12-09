// Migrations (Life Pass Filter) — the audio engine.
//
// Up to 16 inputs feed up to 16 sources. Sources move together in a formation (circle,
// line, grid, random swarm) or each on its own path, with Doppler, distance, air absorption,
// occlusion and a virtual room. A swarm of up to 256 agents copies the sources and flies
// like a flock, or sits in the stands of a stadium; a "mass" layer adds thousands more voices
// as a diffuse roar.
//
// Everything runs in fixed control steps of kCtrl samples, independent of the host block
// size, so the same settings at the same song position always give the same result.
// No memory is allocated on the audio thread.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <array>
#include <vector>
#include <cmath>
#include <cstdint>
#include "Spatial.h"

namespace migr
{
constexpr int   kMaxAgents     = 256;
constexpr int   kMaxInputs     = 16;
constexpr int   kMaxSources    = 16;
constexpr int   kMixChannel    = kMaxInputs;          // history channel holding the mix of all inputs
constexpr int   kHistChannels  = kMaxInputs + 1;
constexpr int   kCtrl          = 32;      // control step, samples
constexpr int   kMaxPathPoints = 16;
constexpr int   kRevLines      = 16;
constexpr int   kBedPoints     = 50;      // internal sphere the swarm is panned onto for Ambisonics
constexpr int   kMassStreams   = 32;
constexpr int   kMassGrains    = 2;       // two long reads per stream, always overlapping
constexpr int   kLevBlock      = 256;     // level history resolution, samples
constexpr int   kLookahead     = 64;      // safety limiter look-ahead (reported as latency)
constexpr float kSoundSpeed    = 343.0f;
constexpr float kHistorySec    = 4.0f;
constexpr float kMinDist       = 0.3f;

enum PathMode { PathFree, PathOrbit, PathPassBy, PathFigure8, PathRandomWalk, PathDrawn, PathGesture, numPathModes };
inline juce::StringArray pathModeNames()    { return { "Free", "Orbit", "Pass-by", "Figure 8", "Random walk", "Drawn", "Gesture" }; }
inline juce::StringArray turnBarsNames()    { return { "Off", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars" }; }
inline float turnBars (int i)               { static const float b[] = { 0, 1, 2, 4, 8, 16, 32 }; return b[juce::jlimit (0, 6, i)]; }
inline juce::StringArray gestStartNames()   { return { "On click", "On host play" }; }
inline juce::StringArray gestRateNames()    { return { "x 1/4", "x 1/2", "x 1", "x 2", "x 4" }; }
inline float gestRate (int i)               { static const float r[] = { 0.25f, 0.5f, 1, 2, 4 }; return r[juce::jlimit (0, 4, i)]; }
inline juce::StringArray syncNames()        { return { "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }; }
inline float syncBars (int i)               { static const float b[] = { 0.5f, 1, 2, 4, 8, 16 }; return b[juce::jlimit (0, 5, i)]; }
enum SwarmSource { SrcLive, SrcGrains };
inline juce::StringArray swarmSourceNames() { return { "Live (same words)", "Grains (different words)" }; }
enum Formation { FormCircle, FormLine, FormGrid, FormRandom, FormOff, numFormations };
inline juce::StringArray formationNames()   { return { "Circle", "Line", "Grid", "Random swarm", "Off" }; }
inline juce::StringArray centreNames()      { return { "Around you", "On the path" }; }
enum SwarmLayout { LayoutFlock, LayoutStadium };
inline juce::StringArray layoutNames()      { return { "Flock", "Stadium" }; }
inline juce::StringArray listenerNames()    { return { "On the pitch", "In the stands" }; }
enum SwarmMode { SwarmMixed, SwarmPerSource };
inline juce::StringArray swarmModeNames()   { return { "Mixed", "Per source" }; }

// Source input choice: 0 = off, 1..16 = one input, 17..24 = a stereo pair, 25 = the mix of all inputs.
inline juce::StringArray sourceInputNames()
{
    juce::StringArray s { "Off" };
    for (int i = 1; i <= kMaxInputs; ++i) s.add ("In " + juce::String (i));
    for (int i = 1; i <= kMaxInputs; i += 2) s.add ("In " + juce::String (i) + "-" + juce::String (i + 1));
    s.add ("All inputs (mix)");
    return s;
}
constexpr int kInputChoices = 1 + kMaxInputs + kMaxInputs / 2 + 1;
inline void decodeInput (int choice, int& ch0, int& ch1)
{
    if (choice <= 0 || choice >= kInputChoices) { ch0 = ch1 = -1; return; }
    if (choice <= kMaxInputs) { ch0 = ch1 = choice - 1; return; }
    if (choice < kInputChoices - 1) { ch0 = (choice - kMaxInputs - 1) * 2; ch1 = ch0 + 1; return; }
    ch0 = ch1 = kMixChannel;
}

struct Transport
{
    bool playing = false, hasTime = false, hasPpq = false;
    double timeSec = 0.0, ppq = 0.0, bpm = 120.0;
    int numerator = 4, denominator = 4;
};

struct PathPoint { float x = 0, y = 0, z = 0; };

// A recorded gesture: points with their time, and where it was recorded in the song.
constexpr int kMaxGesturePoints = 4096;
constexpr int kGestureSlots     = 17;        // 0: the formation centre, 1..16: the sources
struct GesturePoint { float x = 0, y = 0, z = 0, t = 0; };
struct Gesture
{
    std::vector<GesturePoint> pts;
    float durSec = 0.0f, beats = 0.0f;       // length in seconds and in beats (at the tempo it was recorded)
    double startPpq = 0.0, startSec = 0.0;
    bool songAligned = false;                // recorded while the host played: loops from where it started
};

// What a path needs to know: where it is anchored and how big it is.
struct PathShape { float az = 0, el = 0, dist = 3, size = 20; int seed = 1; bool loop = true; };

struct SourceParams
{
    int   input = 0;
    float levelDb = 0, offset = 0, width = 0, az = 0, el = 0, dist = 4, speed = 5;
    bool  mute = false, solo = false, follow = true;
    int   pathMode = PathFree;
    float swarmDb = 0, swarmShare = 1;     // this source's swarm: level, and share of the agents
};

// ---- modulation -------------------------------------------------------------------------
constexpr int kLfos = 16, kModSlots = 16;
enum LfoShape { LfoSine, LfoTriangle, LfoSawUp, LfoSawDown, LfoSquare, LfoRandomStep, LfoRandomSmooth, numLfoShapes };
inline juce::StringArray lfoShapeNames()    { return { "Sine", "Triangle", "Saw up", "Saw down", "Square", "Random S&H", "Random smooth" }; }
inline juce::StringArray lfoDivNames()      { return { "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars" }; }
inline double lfoDivBars (int i)            { static const double b[] = { 1.0 / 32, 1.0 / 16, 1.0 / 8, 0.25, 0.5, 1, 2, 4, 8, 16, 32 }; return b[juce::jlimit (0, 10, i)]; }
inline juce::StringArray dopplerRangeNames(){ return { "Safe (pitch x0.25 to x4)", "Wild (pitch x0.05 to x20)" }; }

// What a modulation slot can move: shared settings, then the same 7 fields for "all sources"
// and for each source. Index 0 = nothing.
enum ModGlobal { MGFormRadius, MGFormRotate, MGFormSpread, MGFormHeight, MGFormWobble,
                 MGCentreAz, MGCentreEl, MGCentreDist, MGCentreSpeed, MGPathSize,
                 MGSwarmSpread, MGSwarmSpeed, MGCohesion, MGSeparation, MGSwell,
                 MGDoppler, MGFocus, numModGlobal };
enum ModSrcField { MSAz, MSEl, MSDist, MSOffset, MSSpeed, MSWidth, MSLevel, numModSrcFields };
constexpr int kModAllBase = 1 + numModGlobal;
constexpr int kModSrcBase = kModAllBase + numModSrcFields;
constexpr int kModDests   = kModSrcBase + kMaxSources * numModSrcFields;

struct ModDestInfo { const char* group; const char* name; const char* param; float span, lo, hi; };
inline ModDestInfo modGlobalInfo (int g)
{
    static const ModDestInfo t[numModGlobal] = {
        { "Formation", "Radius",           "formRadius",    20.0f,    0.3f,   60.0f },
        { "Formation", "Rotation",         "formRotate",    10.0f, -150.0f,  150.0f },
        { "Formation", "Spread",           "formSpread",     1.0f,    0.0f,    1.0f },
        { "Formation", "Height",           "formHeight",    10.0f,  -20.0f,   20.0f },
        { "Formation", "Wobble",           "formWobble",     1.0f,    0.0f,    1.0f },
        { "Centre path", "Azimuth",        "az",           180.0f, -1e6f,   1e6f },
        { "Centre path", "Elevation",      "el",            90.0f,  -90.0f,   90.0f },
        { "Centre path", "Distance",       "dist",          20.0f,    0.3f,  100.0f },
        { "Centre path", "Speed",          "speed",        100.0f,    0.0f, 3000.0f },
        { "Centre path", "Path size",      "pathSize",      50.0f,    1.0f,  200.0f },
        { "Swarm", "Spread",               "spread",        20.0f,    0.5f,   60.0f },
        { "Swarm", "Speed",                "swarmSpeed",    20.0f,    0.0f,  500.0f },
        { "Swarm", "Cohesion",             "cohesion",       1.0f,    0.0f,    1.0f },
        { "Swarm", "Separation",           "separation",     1.0f,    0.0f,    1.0f },
        { "Swarm", "Swell",                "swell",          1.0f,    0.0f,    1.0f },
        { "Sound", "Doppler amount",       "dopplerAmount",  1.0f,    0.0f,    1.0f },
        { "Sound", "Focus",                "focus",          1.0f,    0.0f,    1.0f } };
    return t[juce::jlimit (0, numModGlobal - 1, g)];
}
inline ModDestInfo modSrcInfo (int f)
{
    static const ModDestInfo t[numModSrcFields] = {
        { "", "Azimuth",  "az",    180.0f, -1e6f,  1e6f },
        { "", "Elevation","el",     90.0f, -90.0f, 90.0f },
        { "", "Distance", "dist",   20.0f,  0.3f, 100.0f },
        { "", "Offset",   "off",   180.0f, -1e6f,  1e6f },
        { "", "Speed",    "speed", 100.0f,  0.0f, 3000.0f },
        { "", "Width",    "width",  90.0f,  0.0f, 180.0f },
        { "", "Level",    "lvl",    24.0f, -60.0f, 12.0f } };
    return t[juce::jlimit (0, numModSrcFields - 1, f)];
}
// A readable name and the parameter id (empty for "all sources") of a destination
inline juce::String modDestName (int d)
{
    const juce::String dot = juce::String::fromUTF8 (" \xc2\xb7 ");
    if (d <= 0 || d >= kModDests) return "-";
    if (d < kModAllBase) { auto i = modGlobalInfo (d - 1); return juce::String (i.group) + dot + i.name; }
    if (d < kModSrcBase) return "All sources" + dot + modSrcInfo (d - kModAllBase).name;
    const int k = d - kModSrcBase;
    return "Source " + juce::String (k / numModSrcFields + 1) + dot + modSrcInfo (k % numModSrcFields).name;
}
inline juce::String modDestParam (int d)
{
    if (d <= 0 || d >= kModDests || (d >= kModAllBase && d < kModSrcBase)) return {};
    if (d < kModAllBase) return modGlobalInfo (d - 1).param;
    const int k = d - kModSrcBase;
    return "s" + juce::String (k / numModSrcFields + 1) + modSrcInfo (k % numModSrcFields).param;
}

struct LfoParams
{
    int   shape = LfoSine, div = 5;
    float rate = 0.5f, phase = 0, smooth = 0, random = 0;
    bool  sync = false, bipolar = true, retrig = false;
};
struct ModSlot { int lfo = 0; int dest = 0; float amount = 0, spread = 1; };   // lfo 0 = off

struct Params
{
    std::array<LfoParams, kLfos> lfo;
    std::array<ModSlot, kModSlots> mod;
    int   dopplerRange = 0;              // 0 safe, 1 wild
    // sources
    std::array<SourceParams, kMaxSources> src;
    bool  leadOn = false;              // with the swarm on: also hear the sources themselves
    float leadDb = 0, focus = 1, nearField = 0;
    // formation
    int   formation = FormCircle;
    bool  formAroundYou = true;
    float formRadius = 6, formRotate = 0.05f, formSpread = 1, formHeight = 0, formWobble = 0;
    // group path (the formation centre when it is "on the path")
    float az = 0, el = 0, dist = 6;
    int   pathMode = PathFree;
    float speed = 5, pathSize = 20, smoothingMs = 60;
    bool  reverse = false, sync = false;
    int   syncIndex = 1;
    int   formTurnBars = 0;                  // with sync: one formation turn every N bars (0: no turn)
    bool  gestLoop = true, gestPingPong = false, gestSnap = true;
    float gestSmooth = 0.3f;
    int   gestRateIndex = 2;
    bool  loopDrawn = true;
    // distance & Doppler
    bool  doppler = true, airAbs = true;
    float dopplerAmount = 1, distLaw = 1, occlusion = 0;
    // room
    float roomSize = 12, roomDecay = 1.2f, roomDamp = 0.4f, reflDb = -12, revDb = -20;
    // swarm
    bool  swarmOn = false;
    int   swarmLayout = LayoutFlock;
    int   swarmMode = SwarmMixed;          // one swarm mixing the sources, or one swarm per source
    int   agents = 48;
    float spread = 8, swarmSpeed = 4, cohesion = 0.5f, separation = 0.4f, alignment = 0.6f, wander = 0.3f,
          attract = 0.5f, height = 0.3f;
    float pitchJitter = 20, timeSpreadMs = 200, levelSpreadDb = 6, density = 1, grainMs = 180;
    int   swarmSource = SrcLive, seed = 1;
    bool  agentDoppler = true;
    float swarmDb = 0;
    // stadium & crowd
    float stadiumSize = 200;
    int   tiers = 3, listenerPos = 0;
    float mass = 0, swell = 0, swellSec = 12, wave = 0, chant = 0;
    // output & safety
    float outDb = 0, ceilingDb = -0.3f;
    bool  softClip = true, dcBlock = true, lfe = false, muteMismatch = false, fadeIn = true;
    int   agentLimit = kMaxAgents;           // set by the CPU guard
};

//==============================================================================
class Engine
{
public:
    Engine()
    {
        // internal bed (a VBAP sphere) the swarm is panned onto before Ambisonics encoding;
        // built once here, on the creating thread
        bedLayout = Spatial::fibonacciSphere (kBedPoints);
        revDirs = Spatial::fibonacciSphere (kRevLines);
        std::string err;
        bed = Spatial::buildCustom (bedLayout, "bed", err);
        for (auto& a : viewAgent) { a[0].store (0); a[1].store (0); a[2].store (0); }
        for (auto& a : viewAgentSrc) a.store (-1);
        for (auto& v : viewAgentOn) v.store (false);
        for (auto& s : viewSrc) { s[0].store (0); s[1].store (3); s[2].store (0); }
        for (auto& v : viewSrcOn) v.store (false);
        for (auto& v : viewSrcPitch) v.store (1.0f);
        for (auto& v : viewSrcSpeed) v.store (0.0f);
        for (auto& v : viewInputSeen) v.store (false);
        for (auto& m : meters) m.store (0.0f);
    }

    // Called from the message thread. The layout must stay alive while the engine may use it
    // (the processor keeps every layout it built).
    void setLayout (const Spatial::Layout* l) { pendingLayout.store (l); }
    const Spatial::Layout* currentLayout() const { return layout; }

    // Drawn path (message thread). Points in metres.
    void setPath (const std::vector<PathPoint>& pts)
    {
        const juce::SpinLock::ScopedLockType sl (pathLock);
        pathIn.fill ({});
        pathInCount = juce::jmin ((int) pts.size(), kMaxPathPoints);
        for (int i = 0; i < pathInCount; ++i) pathIn[(size_t) i] = pts[(size_t) i];
        ++pathInVersion;
    }

    // Gestures (message thread)
    void setGesture (int slot, const Gesture& g)
    {
        if (slot < 0 || slot >= kGestureSlots) return;
        const juce::SpinLock::ScopedLockType sl (gestLock);
        auto& d = gestIn[(size_t) slot];
        d.n = juce::jmin ((int) g.pts.size(), kMaxGesturePoints);
        for (int i = 0; i < d.n; ++i) d.p[(size_t) i] = g.pts[(size_t) i];
        d.dur = g.durSec; d.beats = g.beats; d.startPpq = g.startPpq; d.startSec = g.startSec; d.song = g.songAligned;
        ++gestInVersion[(size_t) slot];
    }
    // While recording: the target follows the mouse
    void setLive (int slot, bool on, float x = 0, float y = 0, float z = 0)
    {
        if (slot < 0 || slot >= kGestureSlots) return;
        liveX[(size_t) slot].store (x); liveY[(size_t) slot].store (y); liveZ[(size_t) slot].store (z);
        liveOn[(size_t) slot].store (on);
    }
    // A short test noise on one output channel (-18 dBFS, 0.6 s)
    void ping (int channel) { pingRequest.store (channel); }

    void panic() { panicRequest.store (true); }

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        sr = sampleRate;
        histLen = juce::nextPowerOfTwo ((int) (kHistorySec * sr) + 4096);
        for (auto& h : hist) h.assign ((size_t) histLen, 0.0f);
        levLen = histLen / kLevBlock;
        for (auto& l : levHist) l.assign ((size_t) levLen, 0.0f);
        levAcc.fill (0.0f);
        roomLen = juce::nextPowerOfTwo ((int) (0.9 * sr) + 64);
        roomLine.assign ((size_t) roomLen, 0.0f);
        revLen = juce::nextPowerOfTwo ((int) (0.5 * sr) + 64);
        for (auto& l : revLine) l.assign ((size_t) revLen, 0.0f);
        preLen = juce::nextPowerOfTwo ((int) (0.25 * sr) + 64);
        preLine.assign ((size_t) preLen, 0.0f);
        for (auto& b : binLine) b.fill (0.0f);
        for (auto& c : chanDelay) c.assign ((size_t) juce::nextPowerOfTwo ((int) (0.35 * sr) + 64), 0.0f);
        chanDelayMask = (int) chanDelay[0].size() - 1;
        for (auto& l : limLine) l.fill (0.0f);
        resetState (true);
    }

    //--------------------------------------------------------------------------
    // io: numIn input channels on entry (0 = silence), any number of output channels.
    void process (juce::AudioBuffer<float>& io, int numIn, const Transport& tr, const Params& pIn)
    {
        P = pIn;
        Pbase = pIn;
        const int nch = io.getNumChannels(), n = io.getNumSamples();
        if (sr <= 0.0 || histLen == 0) { io.clear(); return; }

        // pick up a new layout: fade out, switch, fade in
        if (auto* pl = pendingLayout.load(); pl != nullptr && pl != layout)
        {
            if (layout == nullptr) { layout = pl; setupLayout(); }
            else switching = true;
        }
        if (panicRequest.exchange (false)) panicking = true;
        if (const int pc = pingRequest.exchange (-1); pc >= 0) { pingChannel = pc; pingLen = pingLeft = (int) (0.6 * sr); }

        const int outCh = layout != nullptr ? layout->outChannels : 0;
        viewOutChannels.store (outCh);
        viewHostChannels.store (nch);
        viewHostInputs.store (juce::jmin (numIn, kMaxInputs));
        const bool mismatch = outCh > nch;
        viewMismatch.store (mismatch);

        const float* in[kMaxInputs] {};
        for (int c = 0; c < kMaxInputs; ++c) in[c] = c < juce::jmin (numIn, nch) ? io.getReadPointer (c) : nullptr;

        for (int pos = 0; pos < n; )
        {
            if (ctrlPos == 0) control (tr, (double) pos / sr);
            const int len = juce::jmin (n - pos, kCtrl - ctrlPos);
            render (in, io, pos, len, nch, mismatch);
            pos += len;
            ctrlPos = (ctrlPos + len) % kCtrl;
        }
        publishMeters (nch);
    }

    // Where a path puts a point at t (0..1). Also used by the editor to draw paths.
    static void pathPosition (const PathShape& S, const PathPoint* path, int pathCount, int mode, double t, float out[3])
    {
        const float tau = juce::MathConstants<float>::twoPi;
        const float u = (float) t;
        float cx, cy, cz;
        Spatial::toXYZ (S.az, S.el, S.dist, cx, cy, cz);
        switch (mode)
        {
            case PathOrbit:
                Spatial::toXYZ (S.az + 360.0f * u, S.el, S.dist, out[0], out[1], out[2]);
                return;
            case PathPassBy:
            {
                const float ar = S.az * 0.0174533f;
                const float tx = std::cos (ar), ty = -std::sin (ar);   // perpendicular to the closest-point direction
                const float s = (u * 2.0f - 1.0f) * S.size;
                out[0] = cx + tx * s; out[1] = cy + ty * s; out[2] = cz;
                return;
            }
            case PathFigure8:
            {
                const float a = tau * u, H = S.size * 0.5f;
                const float ar = S.az * 0.0174533f;
                const float lx = H * std::sin (a), ly = H * std::sin (a) * std::cos (a);
                out[0] = cx + lx * std::cos (ar) + ly * std::sin (ar);
                out[1] = cy - lx * std::sin (ar) + ly * std::cos (ar);
                out[2] = cz;
                return;
            }
            case PathRandomWalk:
            {
                // seeded sum of sines with whole numbers of turns: smooth and it loops
                const float H = S.size * 0.5f;
                const float ph = (float) S.seed * 1.618f;
                out[0] = cx + H * (0.6f * std::sin (tau * u * 2 + ph) + 0.4f * std::sin (tau * u * 5 + ph * 2.1f));
                out[1] = cy + H * (0.6f * std::sin (tau * u * 3 + ph * 0.7f) + 0.4f * std::cos (tau * u * 4 + ph * 1.3f));
                out[2] = cz + H * 0.3f * std::sin (tau * u * 2 + ph * 3.1f);
                return;
            }
            case PathDrawn:
            {
                const int c = pathCount;
                if (c < 2) { out[0] = cx; out[1] = cy; out[2] = cz; return; }
                const bool closed = S.loop;
                float x = u;
                if (! closed) x = x < 0.5f ? x * 2.0f : 2.0f - x * 2.0f;
                const int segs = closed ? c : c - 1;
                const float f = x * (float) segs;
                const int s = juce::jlimit (0, segs - 1, (int) f);
                const float tt = f - (float) s;
                auto pt = [&] (int i) -> const PathPoint&
                {
                    if (closed) return path[(size_t) ((i % c + c) % c)];
                    return path[(size_t) juce::jlimit (0, c - 1, i)];
                };
                const PathPoint &p0 = pt (s - 1), &p1 = pt (s), &p2 = pt (s + 1), &p3 = pt (s + 2);
                auto cr = [tt] (float a, float b, float cc, float d)
                {
                    return 0.5f * ((2 * b) + (-a + cc) * tt + (2 * a - 5 * b + 4 * cc - d) * tt * tt + (-a + 3 * b - 3 * cc + d) * tt * tt * tt);
                };
                out[0] = cr (p0.x, p1.x, p2.x, p3.x);
                out[1] = cr (p0.y, p1.y, p2.y, p3.y);
                out[2] = cr (p0.z, p1.z, p2.z, p3.z);
                return;
            }
            default:
                out[0] = cx; out[1] = cy; out[2] = cz;
        }
    }

    // Where the formation puts slot j of n, relative to its centre (also used by the editor).
    static void formationOffset (const Params& P, int j, int n, double timeSec, float out[3])
    {
        const float tau = juce::MathConstants<float>::twoPi;
        const float rot = (float) std::fmod (timeSec * P.formRotate, 1.0) * 360.0f;
        const float r = juce::jmax (0.0f, P.formRadius);
        n = juce::jmax (1, n);
        float x = 0, y = 0, z = 0;
        switch (P.formation)
        {
            case FormLine:
            {
                const float s = n > 1 ? ((float) j / (float) (n - 1) - 0.5f) * 2.0f * r * P.formSpread : 0.0f;
                float px = s, py = r;                          // a line in front, at the radius
                const float a = rot * 0.0174533f;
                x = px * std::cos (a) + py * std::sin (a);
                y = -px * std::sin (a) + py * std::cos (a);
                break;
            }
            case FormGrid:
            {
                const int k = juce::jmax (1, (int) std::ceil (std::sqrt ((float) n)));
                const float cell = 2.0f * r * juce::jmax (0.1f, P.formSpread) / (float) juce::jmax (1, k - 1);
                const float px = ((float) (j % k) - (float) (k - 1) * 0.5f) * cell;
                const float py = ((float) (j / k) - (float) (k - 1) * 0.5f) * cell;
                const float a = rot * 0.0174533f;
                x = px * std::cos (a) + py * std::sin (a);
                y = -px * std::sin (a) + py * std::cos (a);
                break;
            }
            case FormRandom:
            {
                const float t = (float) timeSec * juce::jmax (0.01f, P.formRotate) * 4.0f;
                const float p1 = hash01 (P.seed, j, 31) * tau, p2 = hash01 (P.seed, j, 32) * tau, p3 = hash01 (P.seed, j, 33) * tau;
                const float f1 = 0.6f + 0.8f * hash01 (P.seed, j, 34), f2 = 0.5f + 0.9f * hash01 (P.seed, j, 35);
                x = r * (0.7f * std::sin (t * f1 + p1) + 0.3f * std::sin (t * 2.3f * f2 + p2));
                y = r * (0.7f * std::cos (t * f2 + p2) + 0.3f * std::cos (t * 1.7f * f1 + p3));
                z = r * 0.3f * std::sin (t * (f1 + f2) * 0.5f + p3) * P.formSpread;
                break;
            }
            default:   // circle
            {
                float a = rot;
                if (P.formSpread >= 0.999f) a += 360.0f * (float) j / (float) n;
                else if (n > 1) a += ((float) j / (float) (n - 1) - 0.5f) * 360.0f * P.formSpread;
                Spatial::toXYZ (a, 0.0f, r, x, y, z);
                break;
            }
        }
        // height: tilt the whole formation up or down as seen from its centre
        const float h = P.formHeight * 0.0174533f;
        const float hd = std::sqrt (x * x + y * y);
        z += hd * std::tan (juce::jlimit (-1.4f, 1.4f, h));
        if (P.formWobble > 0.0f)
        {
            const float t = (float) timeSec;
            x += P.formWobble * r * 0.25f * std::sin (t * 0.9f + 5.0f * hash01 (P.seed, j, 41));
            y += P.formWobble * r * 0.25f * std::sin (t * 0.7f + 5.0f * hash01 (P.seed, j, 42));
            z += P.formWobble * r * 0.12f * std::sin (t * 0.5f + 5.0f * hash01 (P.seed, j, 43));
        }
        out[0] = x; out[1] = y; out[2] = z;
    }

    static float hash01 (int a, int b, int c)
    {
        uint32_t h = (uint32_t) a * 0x9E3779B1u ^ ((uint32_t) b * 0x85EBCA77u) ^ ((uint32_t) c * 0xC2B2AE3Du);
        h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
        return (float) (h & 0xFFFFFF) / 16777216.0f;
    }

    //--------------------------------------------------------------------------
    // Display state (written by the audio thread, read by the editor)
    std::atomic<float> viewX { 0 }, viewY { 0 }, viewZ { 0 };          // formation centre
    std::atomic<float> viewAX { 0 }, viewAY { 3 }, viewAZ { 0 };     // swarm centre
    std::array<std::array<std::atomic<float>, 3>, kMaxSources> viewSrc;
    std::array<std::atomic<bool>, kMaxSources> viewSrcOn;
    std::array<std::atomic<float>, kMaxSources> viewSrcPitch, viewSrcSpeed;
    std::array<std::atomic<bool>, kMaxInputs> viewInputSeen;
    std::array<std::array<std::atomic<float>, 3>, kMaxAgents> viewAgent;
    std::array<std::atomic<int>, kMaxAgents> viewAgentSrc;     // the source an agent reads (-1: the mix)
    std::array<std::atomic<bool>, kMaxAgents> viewAgentOn;
    std::array<std::atomic<float>, Spatial::maxChannels> meters;
    std::atomic<int>   viewOutChannels { 2 }, viewHostChannels { 2 }, viewHostInputs { 2 }, viewActiveAgents { 0 }, viewActiveSources { 0 };
    std::atomic<bool>  viewMismatch { false };
    std::atomic<int>   nanEvents { 0 };
    std::atomic<float> viewLimiterDb { 0 };
    std::atomic<double> viewTime { 0.0 }, viewPpq { 0.0 }, viewBpm { 120.0 };
    std::atomic<bool> viewPlaying { false }, viewHasPpq { false };
    std::atomic<int> viewBeatsPerBarX4 { 16 };

private:
    static constexpr int kArc = 256;

    struct PathState
    {
        std::array<float, kArc + 1> arc {};
        std::array<float, 8> key { { -1, 0, 0, 0, 0, 0, 0, 0 } };
        float length = 1.0f;
        double u = 0.0;
    };

    struct Source
    {
        float pos[3] { 0, 3, 0 };
        bool  init = false, snap = true, jumping = false, snapPending = false;
        float jumpFade = 1.0f;
        float sAz = 0, sEl = 0, sDist = 3;
        float d0 = 0, d1 = 0, g0 = 0, g1 = 0, a0 = 1, a1 = 1;
        float lp[2] {}, nf[2] {};
        float nfAmount = 0;
        int   ch0 = -1, ch1 = -1;
        bool  stereo = false, enabled = false;
        std::array<std::array<float, Spatial::maxBuses>, 2> G {}, GPrev {};
        PathState path;
    };

    struct Agent
    {
        float pos[3] {}, vel[3] {};
        float level = 1, pitch = 1, timeOffset = 0;   // pitch ratio, offset in samples
        int   channel = kMixChannel, hint = -1;
        bool  active = false;
        float fade = 0, fadeTarget = 0;
        float angle = 0;                              // stadium: angle around the bowl (radians)
        // per control step: previous and current targets (interpolated per sample)
        float d0 = 0, d1 = 0, g0 = 0, g1 = 0, a0 = 1, a1 = 1;
        Spatial::SparseGains s0, s1;
        float lp = 0;
        float sawPhase = 0;
        // events (density / grains)
        int   evLeft = 0, evLen = 1, evIndex = 0;
        bool  evOn = true;
        float grainStart = 0;
        int   evPos = 0;
    };

    struct MassGrain { float start = 0, len = 1, pos = 1; int ch = kMixChannel; };
    struct MassStream
    {
        std::array<MassGrain, kMassGrains> g;
        Spatial::SparseGains s0, s1;
        int hint = -1;
        float g0 = 0, g1 = 0, lpA = 0.5f, lp = 0, angle = 0;
        float rate = 1.0f;          // fixed detune of this stream: one more person, not a warble
        float hpA = 0.0f, hp = 0.0f;
        int grp = 0;                // per source: the source group this stream reads
    };

    //==========================================================================
    void resetState (bool withFadeIn)
    {
        for (auto& h : hist) std::fill (h.begin(), h.end(), 0.0f);
        std::fill (roomLine.begin(), roomLine.end(), 0.0f);
        std::fill (preLine.begin(), preLine.end(), 0.0f);
        for (auto& l : revLine) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& c : chanDelay) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& b : binLine) b.fill (0.0f);
        for (auto& l : limLine) l.fill (0.0f);
        revLp.fill (0.0f);
        binLp.fill ({});
        dcX.fill (0.0f); dcY.fill (0.0f);
        lfeZ1 = lfeZ2 = 0.0f;
        reflLp.fill (0.0f);
        limPeak.fill (0.0f);
        limGain = 1.0f;
        for (auto& a : agent) a = Agent();
        for (auto& s : source) s = Source();
        for (auto& m : mass) m = MassStream();
        massPrimed.fill (false);
        inputSeen.fill (false);
        agentsSeeded = -1;
        ctrlPos = 0;
        histW = roomW = preW = revW = binW = limW = chanW = 0;
        globalFade = withFadeIn && P.fadeIn ? 0.0f : 1.0f;
        if (! withFadeIn) globalFade = 1.0f;
        fadeInPending = withFadeIn;
        group = PathState();
        groupInit = false;
        freeTime = 0.0;
        tick = 0;
        swarmInit = false; reflInit = false; revActive = false;
        revDelay.fill (0.0f);
        nfCoef = onePole (200.0f);
        jumpStep = 1.0f / (0.01f * (float) sr);
        gAz = P.az; gEl = P.el; gDist = P.dist;
        rng = 0x12345678u;
        stadiumKey.fill (-1.0f);
        massActive = massFading = false;
        feed.fill (kMixChannel); feedCount = 1;
    }

    // Static matrices that depend on the layout only.
    void setupLayout()
    {
        const auto& L = *layout;
        const int B = L.buses;
        for (int i = 0; i < kRevLines; ++i)
        {
            float g[Spatial::maxBuses] {};
            L.gains (revDirs[(size_t) i].az + 11.0f, revDirs[(size_t) i].el, 0.7f, g);
            for (int b = 0; b < Spatial::maxBuses; ++b) revGain[(size_t) i][(size_t) b] = b < B ? g[b] : 0.0f;
        }
        if (L.kind == Spatial::Kind::ambisonics)
            for (int i = 0; i < kBedPoints; ++i)
            {
                float g[Spatial::maxBuses] {};
                L.gains (bedLayout[(size_t) i].az, bedLayout[(size_t) i].el, 1.0f, g);
                for (int b = 0; b < Spatial::maxBuses; ++b) bedGain[(size_t) i][(size_t) b] = b < B ? g[b] : 0.0f;
            }
        if (L.kind == Spatial::Kind::binaural)
            for (int v = 0; v < (int) L.speakers.size() && v < 64; ++v)
            {
                const float az = L.speakers[(size_t) v].az, el = L.speakers[(size_t) v].el;
                const float lat = std::sin (az * 0.0174533f) * std::cos (el * 0.0174533f);     // + = right
                const float theta = std::asin (juce::jlimit (-1.0f, 1.0f, std::abs (lat)));
                const float itd = 0.0875f / kSoundSpeed * (theta + std::sin (theta)) * (float) sr;  // samples
                const float back = juce::jmax (0.0f, -std::cos (az * 0.0174533f)) * std::cos (el * 0.0174533f);
                for (int e = 0; e < 2; ++e)
                {
                    const float side = e == 0 ? -lat : lat;          // >0: the source is on this ear's side
                    auto& m = bin[(size_t) v][(size_t) e];
                    m.delay = side < 0.0f ? itd : 0.0f;
                    m.shadow = juce::Decibels::decibelsToGain (side < 0 ? -14.0f * -side : 2.5f * side);
                    m.lowGain = juce::Decibels::decibelsToGain (side < 0 ? -2.0f * -side : 1.0f * side);
                    m.pinna = juce::Decibels::decibelsToGain (3.0f * std::sin (el * 0.0174533f) - 4.0f * back);
                }
            }
        for (auto& s : source) { for (auto& g : s.G) g.fill (0.0f); s.GPrev = s.G; s.g0 = s.g1 = 0.0f; }
        for (auto& g : reflG) g.fill (0.0f);
        reflGPrev = reflG;
        for (auto& a : agent) { a.s0.n = a.s1.n = 0; a.hint = -1; }
        for (auto& m : mass) { m.s0.n = m.s1.n = 0; m.hint = -1; }
        for (auto& c : chanDelay) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& b : binLine) b.fill (0.0f);
    }

    //==========================================================================
    // Paths
    void advancePath (PathState& ps, const PathShape& S, int mode, float speed, const Transport& tr,
                      double offsetSec, float dt, int salt, float out[3], int gslot)
    {
        if (mode == PathGesture) { advanceGesture (ps, S, tr, offsetSec, dt, gslot, out); return; }
        const float key[] = { (float) mode, S.az, S.el, S.dist, S.size, (float) S.seed, (float) pathVersion, S.loop ? 1.0f : 0.0f };
        bool same = true;
        for (int i = 0; i < 8; ++i) if (key[i] != ps.key[(size_t) i]) same = false;
        if (! same)
        {
            for (int i = 0; i < 8; ++i) ps.key[(size_t) i] = key[i];
            float prev[3];
            pathPosition (S, path.data(), pathCount, mode, 0.0, prev);
            ps.arc[0] = 0.0f;
            for (int i = 1; i <= kArc; ++i)
            {
                float q[3];
                pathPosition (S, path.data(), pathCount, mode, (double) i / kArc, q);
                ps.arc[(size_t) i] = ps.arc[(size_t) i - 1] + std::sqrt ((q[0] - prev[0]) * (q[0] - prev[0]) + (q[1] - prev[1]) * (q[1] - prev[1]) + (q[2] - prev[2]) * (q[2] - prev[2]));
                prev[0] = q[0]; prev[1] = q[1]; prev[2] = q[2];
            }
            ps.length = juce::jmax (0.01f, ps.arc[kArc]);
        }
        double s;
        if (P.sync && tr.playing && tr.hasPpq)
        {
            const double beats = syncBars (P.syncIndex) * 4.0 * tr.numerator / juce::jmax (1, tr.denominator);
            s = std::fmod ((tr.ppq + offsetSec * tr.bpm / 60.0) / beats + 0.137 * salt, 1.0);
        }
        else if (P.sync)
        {
            // stopped: keep turning at the tempo, one cycle per N bars
            const double bpm = tr.bpm > 1.0 ? tr.bpm : 120.0;
            const double cycle = syncBars (P.syncIndex) * 4.0 * tr.numerator / juce::jmax (1, tr.denominator) * 60.0 / bpm;
            s = std::fmod (ps.u + dt / cycle, 1.0);
        }
        else if (tr.playing && tr.hasTime)
            s = std::fmod ((tr.timeSec + offsetSec) * speed / ps.length + 0.137 * salt, 1.0);
        else
            s = std::fmod (ps.u + speed * dt / ps.length, 1.0);
        if (s < 0.0) s += 1.0;
        ps.u = s;
        // arc length -> curve parameter, so the path is travelled at constant speed
        const float target = (float) (P.reverse ? 1.0 - s : s) * ps.length;
        int lo = 0, hi = kArc;
        while (hi - lo > 1) { const int mid = (lo + hi) / 2; if (ps.arc[(size_t) mid] < target) lo = mid; else hi = mid; }
        const float seg = ps.arc[(size_t) hi] - ps.arc[(size_t) lo];
        const float f = seg > 1e-6f ? (target - ps.arc[(size_t) lo]) / seg : 0.0f;
        pathPosition (S, path.data(), pathCount, mode, ((double) lo + f) / kArc, out);
    }

    //==========================================================================
    // Modulation: 16 LFOs, 16 slots. Evaluated once per control step (about 1500 times a second),
    // added to the settings of this step; the parameters themselves (and the host automation)
    // are never changed.
    static float smoothRandomAt (uint32_t seed, double x)
    {
        const double f = std::floor (x);
        const float a = hash01 ((int) seed, (int) f, 91), b = hash01 ((int) seed, (int) f + 1, 91);
        const float t = (float) (x - f), w = 0.5f - 0.5f * std::cos (t * juce::MathConstants<float>::pi);
        return (a + (b - a) * w) * 2.0f - 1.0f;
    }

    float lfoShapeAt (int k, double ph) const
    {
        const auto& L = P.lfo[(size_t) k];
        const double f = ph - std::floor (ph);
        float v = 0.0f;
        switch (L.shape)
        {
            case LfoSine:         v = (float) std::sin (juce::MathConstants<double>::twoPi * f); break;
            case LfoTriangle:     v = (float) (f < 0.25 ? 4 * f : f < 0.75 ? 2 - 4 * f : 4 * f - 4); break;
            case LfoSawUp:        v = (float) (2 * f - 1); break;
            case LfoSawDown:      v = (float) (1 - 2 * f); break;
            case LfoSquare:       v = f < 0.5 ? 1.0f : -1.0f; break;
            case LfoRandomStep:   v = hash01 (k * 7919 + 13, (int) std::floor (ph), 90) * 2.0f - 1.0f; break;
            case LfoRandomSmooth: v = smoothRandomAt ((uint32_t) (k * 7919 + 13), ph); break;
            default: break;
        }
        // Random: the amplitude wanders too
        if (L.random > 0.0f) v *= 1.0f - 0.5f * L.random * (0.5f + 0.5f * smoothRandomAt ((uint32_t) (k * 31 + 500), lfoDrift[(size_t) k] * 1.7));
        return v;
    }

    // the LFO's value for one target (0: shared, 1..16: a source, with its own phase offset)
    float lfoValue (int k, int key, double phaseOffset, float dt)
    {
        auto& stamp = lfoStamp[(size_t) k][(size_t) key];
        if (stamp == modStamp) return lfoCache[(size_t) k][(size_t) key];
        const auto& L = P.lfo[(size_t) k];
        float v = lfoShapeAt (k, lfoPhase[(size_t) k] + L.phase / 360.0 + phaseOffset);
        if (! L.bipolar) v = 0.5f * (v + 1.0f);
        auto& sm = lfoSmoothed[(size_t) k][(size_t) key];
        if (L.smooth > 0.001f)
        {
            const float tau = juce::jlimit (0.0005f, 4.0f, L.smooth * L.smooth * 0.5f / juce::jmax (0.01f, lfoRateHz[(size_t) k]));
            sm += (v - sm) * (1.0f - std::exp (-dt / tau));
            v = sm;
        }
        else sm = v;
        stamp = modStamp;
        lfoCache[(size_t) k][(size_t) key] = v;
        return v;
    }
    std::array<float, kLfos> lfoRateHz {};

    void updateModulation (const Transport& tr, double offsetSec, float dt)
    {
        ++modStamp;
        modGlobal.fill (0.0f);
        for (auto& m : modSrc) m.fill (0.0f);
        bool used[kLfos] {};
        modOn = false; modPosition = false;
        for (const auto& m : P.mod)
            if (m.lfo > 0 && m.lfo <= kLfos && m.dest > 0 && m.dest < kModDests && m.amount != 0.0f)
            {
                used[m.lfo - 1] = true; modOn = true;
                const int d = m.dest;
                if (d == 1 + MGFormRadius || d == 1 + MGFormRotate || d == 1 + MGFormSpread || d == 1 + MGFormHeight || d == 1 + MGFormWobble
                    || (d >= 1 + MGCentreAz && d <= 1 + MGPathSize) || d >= kModAllBase)
                    modPosition = true;
            }
        const double bpm = tr.bpm > 1.0 ? tr.bpm : 120.0;
        const double bpb = 4.0 * tr.numerator / juce::jmax (1, tr.denominator);
        const bool startPlay = tr.playing && ! wasPlaying;
        wasPlaying = tr.playing;
        for (int k = 0; k < kLfos; ++k)
        {
            const auto& L = P.lfo[(size_t) k];
            lfoDrift[(size_t) k] += dt * 0.5;
            if (L.sync)
            {
                const double beats = lfoDivBars (L.div) * bpb;
                lfoRateHz[(size_t) k] = (float) (bpm / 60.0 / beats);
                if (tr.playing && tr.hasPpq) lfoPhase[(size_t) k] = (tr.ppq + offsetSec * bpm / 60.0) / beats;
                else lfoPhase[(size_t) k] += dt * lfoRateHz[(size_t) k];
            }
            else
            {
                if (L.retrig && startPlay) lfoPhase[(size_t) k] = 0.0;
                float rate = L.rate;
                if (L.random > 0.0f) rate *= 1.0f + 0.5f * L.random * smoothRandomAt ((uint32_t) (k * 31 + 200), lfoDrift[(size_t) k]);
                lfoRateHz[(size_t) k] = rate;
                lfoPhase[(size_t) k] += dt * rate;
            }
            if (lfoPhase[(size_t) k] > 1.0e6) lfoPhase[(size_t) k] = std::fmod (lfoPhase[(size_t) k], 1.0);
            if (used[k] || (tick & 7) == 0) viewLfo[(size_t) k].store (lfoValue (k, 0, 0.0, dt));
        }

        // the playing sources, in order, for the phase spread of "all sources"
        int order[kMaxSources], n = 0;
        for (int i = 0; i < kMaxSources; ++i) if (source[(size_t) i].enabled) order[n++] = i;

        for (int si = 0; si < kModSlots; ++si)
        {
            const auto& m = P.mod[(size_t) si];
            if (m.lfo <= 0 || m.lfo > kLfos || m.dest <= 0 || m.dest >= kModDests || m.amount == 0.0f) { viewSlot[(size_t) si].store (0.0f); continue; }
            const int k = m.lfo - 1, d = m.dest;
            if (d < kModAllBase)
            {
                const float v = lfoValue (k, 0, 0.0, dt);
                modGlobal[(size_t) (d - 1)] += v * m.amount * modGlobalInfo (d - 1).span;
                viewSlot[(size_t) si].store (v * m.amount);
            }
            else if (d < kModSrcBase)
            {
                const int f = d - kModAllBase;
                float shown = 0.0f;
                for (int r = 0; r < n; ++r)
                {
                    const int i = order[r];
                    const float v = lfoValue (k, i + 1, n > 0 ? (double) m.spread * r / n : 0.0, dt);
                    modSrc[(size_t) i][(size_t) f] += v * m.amount * modSrcInfo (f).span;
                    if (r == 0) shown = v * m.amount;
                }
                viewSlot[(size_t) si].store (shown);
            }
            else
            {
                const int q = d - kModSrcBase, i = q / numModSrcFields, f = q % numModSrcFields;
                const float v = lfoValue (k, i + 1, 0.0, dt);
                modSrc[(size_t) i][(size_t) f] += v * m.amount * modSrcInfo (f).span;
                viewSlot[(size_t) si].store (v * m.amount);
            }
        }

        // apply: shared settings
        auto add = [this] (float& field, int g)
        {
            const auto info = modGlobalInfo (g);
            field = juce::jlimit (info.lo, info.hi, field + modGlobal[(size_t) g]);
        };
        if (modOn)
        {
            add (P.formRadius, MGFormRadius); add (P.formRotate, MGFormRotate); add (P.formSpread, MGFormSpread);
            add (P.formHeight, MGFormHeight); add (P.formWobble, MGFormWobble);
            add (P.az, MGCentreAz); add (P.el, MGCentreEl); add (P.dist, MGCentreDist);
            add (P.speed, MGCentreSpeed); add (P.pathSize, MGPathSize);
            add (P.spread, MGSwarmSpread); add (P.swarmSpeed, MGSwarmSpeed); add (P.cohesion, MGCohesion);
            add (P.separation, MGSeparation); add (P.swell, MGSwell); add (P.dopplerAmount, MGDoppler); add (P.focus, MGFocus);
            for (int i = 0; i < kMaxSources; ++i)
            {
                auto& sp = P.src[(size_t) i];
                const auto& mo = modSrc[(size_t) i];
                // azimuth / elevation / distance of a free source are added after its smoothing (control)
                sp.offset += mo[MSOffset];
                sp.speed = juce::jlimit (0.0f, 3000.0f, sp.speed + mo[MSSpeed]);
                sp.width = juce::jlimit (0.0f, 180.0f, sp.width + mo[MSWidth]);
                if (sp.levelDb > -100.0f) sp.levelDb = juce::jlimit (-60.0f, 12.0f, sp.levelDb + mo[MSLevel]);
                // on a path the shape itself moves
                if (sp.pathMode != PathFree) { sp.az += mo[MSAz]; sp.el = juce::jlimit (-90.0f, 90.0f, sp.el + mo[MSEl]); sp.dist = juce::jlimit (0.3f, 100.0f, sp.dist + mo[MSDist]); }
            }
        }
        // what the sliders show (every 8th step is plenty)
        if ((tick & 7) == 0)
        {
            for (int g = 0; g < numModGlobal; ++g) viewModOffset[(size_t) (1 + g)].store (modGlobal[(size_t) g]);
            for (int i = 0; i < kMaxSources; ++i)
                for (int f = 0; f < numModSrcFields; ++f)
                    viewModOffset[(size_t) (kModSrcBase + i * numModSrcFields + f)].store (modSrc[(size_t) i][(size_t) f]);
        }
    }

    // A recorded gesture, played with its own timing. While the host plays it is tied to the song
    // position where it was recorded; Snap stretches it to whole bars; Rate plays it faster or slower.
    void advanceGesture (PathState& ps, const PathShape& S, const Transport& tr, double offsetSec, float dt, int slot, float out[3])
    {
        const auto& G = gest[(size_t) juce::jlimit (0, kGestureSlots - 1, slot)];
        if (G.n < 2 || G.dur <= 0.01f)
        {
            Spatial::toXYZ (S.az, S.el, S.dist, out[0], out[1], out[2]);
            return;
        }
        const double bpm = tr.bpm > 1.0 ? tr.bpm : 120.0;
        const double bpb = 4.0 * tr.numerator / juce::jmax (1, tr.denominator);
        const double rate = gestRate (P.gestRateIndex);
        double beats = G.beats > 0.0f ? (double) G.beats : (double) G.dur * bpm / 60.0;
        if (P.gestSnap) beats = juce::jmax (1.0, std::round (beats / bpb)) * bpb;
        const double cycleSec = P.gestSnap ? beats * 60.0 / bpm : (double) G.dur;
        double s;
        if (tr.playing && tr.hasPpq && G.song)
            s = (tr.ppq + offsetSec * bpm / 60.0 - G.startPpq) * rate / beats;
        else if (tr.playing && tr.hasTime && G.song)
            s = (tr.timeSec + offsetSec - G.startSec) * rate / cycleSec;
        else
            s = ps.u + dt * rate / cycleSec;
        ps.u = s;
        if (! P.gestLoop) s = juce::jlimit (0.0, P.gestPingPong ? 2.0 : 1.0, s);
        if (P.gestPingPong)
        {
            s = std::fmod (s, 2.0); if (s < 0.0) s += 2.0;
            if (s > 1.0) s = 2.0 - s;
        }
        else if (P.gestLoop) { s = std::fmod (s, 1.0); if (s < 0.0) s += 1.0; }
        if (P.reverse) s = 1.0 - s;
        // smoothing: average over a short window of the gesture's own time
        const float tc = (float) s * G.dur, w = P.gestSmooth * 0.06f * G.dur;
        float acc[3] {};
        const int taps = w > 0.001f ? 5 : 1;
        for (int k = 0; k < taps; ++k)
        {
            float t = taps == 1 ? tc : tc + w * ((float) k / (float) (taps - 1) * 2.0f - 1.0f);
            if (P.gestLoop && ! P.gestPingPong) { t = std::fmod (t, G.dur); if (t < 0.0f) t += G.dur; }
            else t = juce::jlimit (0.0f, G.dur, t);
            float q[3];
            gesturePointAt (G, t, q);
            for (int c = 0; c < 3; ++c) acc[c] += q[c];
        }
        for (int c = 0; c < 3; ++c) out[c] = acc[c] / (float) taps;
    }

    struct GestureData
    {
        std::array<GesturePoint, kMaxGesturePoints> p {};
        int n = 0;
        float dur = 0, beats = 0;
        double startPpq = 0, startSec = 0;
        bool song = false;
    };

    static void gesturePointAt (const GestureData& G, float t, float out[3])
    {
        int lo = 0, hi = G.n - 1;
        if (t <= G.p[0].t) { out[0] = G.p[0].x; out[1] = G.p[0].y; out[2] = G.p[0].z; return; }
        if (t >= G.p[(size_t) hi].t) { const auto& q = G.p[(size_t) hi]; out[0] = q.x; out[1] = q.y; out[2] = q.z; return; }
        while (hi - lo > 1) { const int mid = (lo + hi) / 2; if (G.p[(size_t) mid].t <= t) lo = mid; else hi = mid; }
        const auto& a = G.p[(size_t) lo]; const auto& b = G.p[(size_t) hi];
        const float f = b.t > a.t ? (t - a.t) / (b.t - a.t) : 0.0f;
        out[0] = a.x + (b.x - a.x) * f; out[1] = a.y + (b.y - a.y) * f; out[2] = a.z + (b.z - a.z) * f;
    }

    //==========================================================================
    void control (const Transport& tr, double offsetSec)   // offsetSec: where this step starts in the block
    {
        const float dt = (float) kCtrl / (float) sr;
        ++tick;
        P = Pbase;
        updateModulation (tr, offsetSec, dt);
        // a jump of the host transport (loop, click on the timeline): sources fade instead of sweeping
        {
            const double now = tr.timeSec + offsetSec;
            const bool jumped = tr.playing && tr.hasTime && lastTrTime >= 0.0 && std::abs (now - (lastTrTime + dt)) > 0.05;
            lastTrTime = (tr.playing && tr.hasTime) ? now : -1.0;
            if (jumped)
                for (auto& s : source) if (s.init && ! s.jumping) s.jumping = true;
        }
        {
            const juce::SpinLock::ScopedTryLockType sl (pathLock);
            if (sl.isLocked() && pathInVersion != pathVersion) { path = pathIn; pathCount = pathInCount; pathVersion = pathInVersion; }
        }
        // the clock the formation, the crowd swell and the wave follow: song time while playing
        if (tr.playing && tr.hasTime) clockSec = tr.timeSec + offsetSec;
        else clockSec = freeTime + dt;
        freeTime = clockSec;
        viewTime.store (clockSec);
        viewPlaying.store (tr.playing); viewHasPpq.store (tr.hasPpq);
        viewPpq.store (tr.ppq + offsetSec * tr.bpm / 60.0); viewBpm.store (tr.bpm > 1.0 ? tr.bpm : 120.0);
        viewBeatsPerBarX4.store (4 * tr.numerator * 4 / juce::jmax (1, tr.denominator));
        {
            const juce::SpinLock::ScopedTryLockType sl (gestLock);
            if (sl.isLocked())
                for (int k = 0; k < kGestureSlots; ++k)
                    if (gestInVersion[(size_t) k] != gestVersion[(size_t) k])
                    {
                        gest[(size_t) k] = gestIn[(size_t) k];
                        gestVersion[(size_t) k] = gestInVersion[(size_t) k];
                    }
        }
        // formation turn in bars: the rotation follows the song position
        if (P.sync && P.formTurnBars > 0)
        {
            const double bpm = tr.bpm > 1.0 ? tr.bpm : 120.0;
            const double bpb = 4.0 * tr.numerator / juce::jmax (1, tr.denominator);
            const double turnSec = turnBars (P.formTurnBars) * bpb * 60.0 / bpm;
            P.formRotate = (float) ((P.reverse ? -1.0 : 1.0) / turnSec);
            formClock = (tr.playing && tr.hasPpq) ? (tr.ppq + offsetSec * bpm / 60.0) * 60.0 / bpm : clockSec;
        }
        else if (P.sync) { P.formRotate = 0.0f; formClock = clockSec; }
        else formClock = clockSec;

        const float smoothA = 1.0f - std::exp (-dt / juce::jmax (0.001f, P.smoothingMs * 0.001f));

        // ---- formation centre ------------------------------------------------
        float centre[3] = { 0, 0, 0 };
        if (! P.formAroundYou)
        {
            if (P.pathMode == PathFree)
            {
                if (! groupInit) { gAz = Pbase.az; gEl = Pbase.el; gDist = Pbase.dist; }
                float dAz = Pbase.az - gAz;
                dAz -= 360.0f * std::round (dAz / 360.0f);
                gAz += dAz * smoothA; gEl += (Pbase.el - gEl) * smoothA; gDist += (Pbase.dist - gDist) * smoothA;
                // the modulation is added after the smoothing, so fast LFOs stay fast
                Spatial::toXYZ (gAz + modGlobal[MGCentreAz], juce::jlimit (-90.0f, 90.0f, gEl + modGlobal[MGCentreEl]),
                                juce::jlimit (0.3f, 100.0f, gDist + modGlobal[MGCentreDist]), centre[0], centre[1], centre[2]);
            }
            else
            {
                const PathShape S { P.az, P.el, P.dist, P.pathSize, P.seed, P.loopDrawn };
                advancePath (group, S, P.pathMode, P.speed, tr, offsetSec, dt, 0, centre, 0);
            }
            if (liveOn[0].load()) { centre[0] = liveX[0].load(); centre[1] = liveY[0].load(); centre[2] = liveZ[0].load(); }
            groupInit = true;
        }
        viewX.store (centre[0]); viewY.store (centre[1]); viewZ.store (centre[2]);

        // ---- which sources play, and the formation slots ---------------------
        bool anySolo = false;
        for (auto& sp : P.src) if (sp.solo && sp.input > 0) anySolo = true;
        int slotOf[kMaxSources];
        int slots = 0;
        int active = 0;
        for (int i = 0; i < kMaxSources; ++i)
        {
            auto& s = source[(size_t) i];
            const auto& sp = P.src[(size_t) i];
            decodeInput (sp.input, s.ch0, s.ch1);
            s.stereo = s.ch0 >= 0 && s.ch1 != s.ch0;
            const bool seen = s.ch0 >= 0 && (inputSeen[(size_t) s.ch0] || inputSeen[(size_t) s.ch1]);
            s.enabled = s.ch0 >= 0 && seen && ! sp.mute && (! anySolo || sp.solo);
            slotOf[i] = -1;
            if (s.enabled && sp.follow && P.formation != FormOff) slotOf[i] = slots++;
            if (s.enabled) ++active;
        }
        viewActiveSources.store (active);

        const bool hear = P.leadOn || ! P.swarmOn;
        float refSum[3] = { 0, 0, 0 };
        int refN = 0;
        for (int i = 0; i < kMaxSources; ++i)
        {
            auto& s = source[(size_t) i];
            const auto& sp = P.src[(size_t) i];
            float target[3];
            if (slotOf[i] >= 0)
            {
                float off[3];
                formationOffset (P, slotOf[i], slots, formClock, off);
                if (sp.offset != 0.0f)
                {
                    // the source's own offset turns its slot around the centre (clockwise)
                    const float a = sp.offset * 0.0174533f;
                    const float x = off[0] * std::cos (a) + off[1] * std::sin (a), y = -off[0] * std::sin (a) + off[1] * std::cos (a);
                    off[0] = x; off[1] = y;
                }
                if (modOn)
                {
                    // modulation of a source in the formation: azimuth turns its place, distance moves
                    // it in or out, elevation lifts it
                    const auto& mo = modSrc[(size_t) i];
                    if (mo[MSAz] != 0.0f)
                    {
                        const float a = mo[MSAz] * 0.0174533f;
                        const float x = off[0] * std::cos (a) + off[1] * std::sin (a), y = -off[0] * std::sin (a) + off[1] * std::cos (a);
                        off[0] = x; off[1] = y;
                    }
                    const float len = std::sqrt (off[0] * off[0] + off[1] * off[1]);
                    if (mo[MSDist] != 0.0f && len > 0.01f)
                    {
                        const float sc = juce::jmax (0.0f, len + mo[MSDist]) / len;
                        off[0] *= sc; off[1] *= sc;
                    }
                    if (mo[MSEl] != 0.0f) off[2] += juce::jmax (1.0f, len) * std::sin (juce::jlimit (-90.0f, 90.0f, mo[MSEl]) * 0.0174533f);
                }
                for (int k = 0; k < 3; ++k) target[k] = centre[k] + off[k];
                const bool fastForm = std::abs (P.formRotate) > 2.0f || modPosition || P.sync || P.speed > 100.0f;
                if (s.init && ! fastForm) for (int k = 0; k < 3; ++k) target[k] = s.pos[k] + (target[k] - s.pos[k]) * juce::jmin (1.0f, smoothA * 2.0f);
                fastLimit[(size_t) i] = fastForm ? 1.0e6f : 200.0f;
            }
            else if (sp.pathMode == PathFree)
            {
                const auto& bp = Pbase.src[(size_t) i];
                if (! s.init) { s.sAz = bp.az; s.sEl = bp.el; s.sDist = bp.dist; }
                float dAz = bp.az - s.sAz;
                dAz -= 360.0f * std::round (dAz / 360.0f);
                s.sAz += dAz * smoothA; s.sEl += (bp.el - s.sEl) * smoothA; s.sDist += (bp.dist - s.sDist) * smoothA;
                const auto& mo = modSrc[(size_t) i];
                Spatial::toXYZ (s.sAz + mo[MSAz], juce::jlimit (-90.0f, 90.0f, s.sEl + mo[MSEl]),
                                juce::jlimit (0.3f, 100.0f, s.sDist + mo[MSDist]), target[0], target[1], target[2]);
                fastLimit[(size_t) i] = modPosition ? 1.0e6f : 200.0f;
            }
            else
            {
                const PathShape S { sp.az, sp.el, sp.dist, P.pathSize, P.seed + i * 17, P.loopDrawn };
                advancePath (s.path, S, sp.pathMode, sp.speed, tr, offsetSec, dt, i, target, i + 1);
                const bool fastPath = sp.speed > 100.0f || P.sync || sp.pathMode == PathGesture || modPosition;
                if (s.init && ! fastPath) for (int k = 0; k < 3; ++k) target[k] = s.pos[k] + (target[k] - s.pos[k]) * juce::jmin (1.0f, smoothA * 5.0f);
                fastLimit[(size_t) i] = fastPath ? 1.0e6f : 200.0f;
            }
            if (liveOn[(size_t) i + 1].load())
            {
                const float lt[3] = { liveX[(size_t) i + 1].load(), liveY[(size_t) i + 1].load(), liveZ[(size_t) i + 1].load() };
                for (int k = 0; k < 3; ++k) target[k] = s.init ? s.pos[k] + (lt[k] - s.pos[k]) * juce::jmin (1.0f, smoothA * 5.0f) : lt[k];
            }
            {
                float az, el, d;
                Spatial::toDirection (target[0], target[1], target[2], az, el, d);
                if (d < kMinDist) Spatial::toXYZ (az, el, kMinDist, target[0], target[1], target[2]);
            }
            controlSource (i, target, dt, hear);
            if (s.enabled && hear) { for (int k = 0; k < 3; ++k) refSum[k] += s.pos[k]; ++refN; }
        }
        if (refN > 0) for (int k = 0; k < 3; ++k) roomRef[k] = refSum[k] / (float) refN;
        else for (int k = 0; k < 3; ++k) roomRef[k] = centre[k];

        // ---- swarm centre: the middle of the playing sources, so the swarm goes where they go
        // (with no source playing: the formation centre, a little in front when it is around you)
        {
            float c[3] {}; int n = 0;
            for (const auto& s : source) if (s.enabled) { for (int k = 0; k < 3; ++k) c[k] += s.pos[k]; ++n; }
            if (n > 0) for (int k = 0; k < 3; ++k) centroid[k] = c[k] / (float) n;
            else
            {
                for (int k = 0; k < 3; ++k) centroid[k] = centre[k];
                if (P.swarmLayout == LayoutFlock && P.formAroundYou) centroid[1] += P.spread * 0.8f;
            }
        }
        if (! swarmInit) { for (int k = 0; k < 3; ++k) attr[k] = prevAttr[k] = centroid[k]; swarmInit = true; }
        for (int k = 0; k < 3; ++k) attr[k] = centroid[k];
        viewAX.store (attr[0]); viewAY.store (attr[1]); viewAZ.store (attr[2]);
        if (P.swarmOn && P.swarmLayout == LayoutStadium) { roomRef[0] = 0; roomRef[1] = stadiumRy * 0.7f; roomRef[2] = 3; }

        controlRoom();
        controlSwarm (dt);
        controlMass();
        for (int k = 0; k < 3; ++k) prevAttr[k] = attr[k];
    }

    void controlSource (int i, const float target[3], float dt, bool hear)
    {
        auto& s = source[(size_t) i];
        const auto& sp = P.src[(size_t) i];
        float vel = 0.0f;
        if (s.init && ! s.jumping && ! s.snapPending)
        {
            const float dx = target[0] - s.pos[0], dy = target[1] - s.pos[1], dz = target[2] - s.pos[2];
            vel = std::sqrt (dx * dx + dy * dy + dz * dz) / dt;
            // a teleport (transport jump, path change): fade out, move, fade in, no Doppler sweep
            // fast on purpose (extreme speeds, tempo sync, gestures, modulation): no teleport check
            if (vel > fastLimit[(size_t) i]) { s.jumping = true; vel = 0.0f; }
        }
        if (! s.jumping)
        {
            if (! s.init || s.snapPending) s.snap = true;
            s.snapPending = false;
            for (int k = 0; k < 3; ++k) s.pos[k] = target[k];
            s.init = true;
        }
        float az, el, dist;
        Spatial::toDirection (s.pos[0], s.pos[1], s.pos[2], az, el, dist);
        dist = juce::jmax (kMinDist, dist);

        const float dop = (P.doppler ? P.dopplerAmount : 0.0f) * dist / kSoundSpeed * (float) sr;
        s.d0 = s.snap ? dop : s.d1;
        s.d1 = slewDelay (s.d0, dop);
        const float distGain = std::pow (1.0f / juce::jmax (1.0f, dist), P.distLaw);
        const float occGain = juce::Decibels::decibelsToGain (-12.0f * P.occlusion);
        s.g0 = s.snap ? 0.0f : s.g1;
        const float on = (s.enabled && hear) ? 1.0f : 0.0f;
        s.g1 = on * distGain * occGain * juce::Decibels::decibelsToGain (P.leadDb + sp.levelDb) * (s.stereo ? 0.8f : 1.0f);
        float fc = 20000.0f;
        if (P.airAbs) fc = 20000.0f / (1.0f + dist / 25.0f);
        fc = juce::jmin (fc, 20000.0f * std::pow (0.025f, P.occlusion));
        s.a0 = s.snap ? onePole (fc) : s.a1;
        s.a1 = onePole (fc);
        s.nfAmount = (juce::Decibels::decibelsToGain (9.0f * P.nearField) - 1.0f) * juce::jlimit (0.0f, 1.0f, 1.0f - (dist - kMinDist) / 0.7f);
        if (s.snap) { s.lp[0] = s.lp[1] = s.nf[0] = s.nf[1] = 0.0f; }
        s.snap = false;

        const float fEff = P.focus * juce::jlimit (0.0f, 1.0f, (dist - kMinDist) / 0.9f + 0.15f);
        const bool fromSilence = s.g0 <= 0.0f;
        s.GPrev = s.G;
        if (layout != nullptr && (s.g1 > 0.0f || s.g0 > 0.0f))
        {
            if (s.stereo)
            {
                spreadGains (az - sp.width * 0.5f, el, fEff, 0.0f, s.G[0].data());
                spreadGains (az + sp.width * 0.5f, el, fEff, 0.0f, s.G[1].data());
            }
            else
            {
                spreadGains (az, el, fEff, sp.width, s.G[0].data());
                s.G[1] = s.G[0];
            }
            if (fromSilence) s.GPrev = s.G;    // coming from silence: no pan sweep
        }
        viewSrc[(size_t) i][0].store (s.pos[0]); viewSrc[(size_t) i][1].store (s.pos[1]); viewSrc[(size_t) i][2].store (s.pos[2]);
        viewSrcOn[(size_t) i].store (s.enabled);
        viewSrcSpeed[(size_t) i].store (vel);
        viewSrcPitch[(size_t) i].store (1.0f - (s.d1 - s.d0) / (float) kCtrl);
    }

    float onePole (float fc) const { return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (fc, 0.45f * (float) sr) / (float) sr); }

    // Doppler delay may change by at most 0.75 sample per sample (pitch 0.25x to 4x)
    float slewDelay (float from, float to) const
    {
        const float maxUp = (P.dopplerRange == 1 ? 0.95f : 0.75f) * kCtrl, maxDown = (P.dopplerRange == 1 ? 19.0f : 3.0f) * kCtrl;
        return juce::jlimit (from - maxDown, from + maxUp, to);
    }

    void spreadGains (float az, float el, float focus, float width, float* g)
    {
        const auto& L = *layout;
        const int B = L.buses;
        if (width < 1.0f) { L.gains (az, el, focus, g); return; }
        const int nd = juce::jlimit (1, 9, 1 + 2 * (int) std::ceil (width / 45.0f));
        float acc[Spatial::maxBuses] {};
        float t[Spatial::maxBuses];
        for (int k = 0; k < nd; ++k)
        {
            const float a = az - width * 0.5f + width * (float) k / (float) (nd - 1);
            L.gains (a, el, focus, t);
            for (int b = 0; b < B; ++b) acc[b] += (L.kind == Spatial::Kind::ambisonics ? t[b] : t[b] * t[b]) / (float) nd;
        }
        for (int b = 0; b < B; ++b) g[b] = L.kind == Spatial::Kind::ambisonics ? acc[b] : std::sqrt (acc[b]);
    }

    //--------------------------------------------------------------------------
    void controlRoom()
    {
        const bool stadium = P.swarmOn && P.swarmLayout == LayoutStadium;
        // shoe-box room around the listener (ears 1.6 m above the floor); a stadium is a big open box
        const float size = stadium ? juce::jmax (P.roomSize, P.stadiumSize * 0.9f) : P.roomSize;
        const float W = size, D = size * 1.25f, H = juce::jlimit (2.5f, 20.0f, size * 0.4f);
        const float floorZ = -1.6f, ceilZ = H - 1.6f;
        float s[3] = { juce::jlimit (-W * 0.47f, W * 0.47f, roomRef[0]), juce::jlimit (-D * 0.47f, D * 0.47f, roomRef[1]),
                       juce::jlimit (floorZ + 0.1f, ceilZ - 0.1f, roomRef[2]) };
        const float direct = juce::jmax (kMinDist, std::sqrt (s[0] * s[0] + s[1] * s[1] + s[2] * s[2]));
        const float img[6][3] = { { W - s[0], s[1], s[2] }, { -W - s[0], s[1], s[2] },
                                  { s[0], D - s[1], s[2] }, { s[0], -D - s[1], s[2] },
                                  { s[0], s[1], 2 * floorZ - s[2] }, { s[0], s[1], 2 * ceilZ - s[2] } };
        const float absorb = 0.85f - 0.45f * P.roomDamp;
        const float lvl = P.reflDb <= -59.0f ? 0.0f : juce::Decibels::decibelsToGain (P.reflDb);
        for (int r = 0; r < 6; ++r)
        {
            float az, el, d;
            Spatial::toDirection (img[r][0], img[r][1], img[r][2], az, el, d);
            reflD0[(size_t) r] = reflD1[(size_t) r];
            const float target = juce::jmin ((float) roomLen - 8.0f, (juce::jmax (0.0f, d - direct) / kSoundSpeed + 0.0005f) * (float) sr);
            reflD1[(size_t) r] = reflInit ? slewDelay (reflD0[(size_t) r], target) : target;
            if (! reflInit) reflD0[(size_t) r] = target;
            reflAmp0[(size_t) r] = reflAmp1[(size_t) r];
            reflAmp1[(size_t) r] = (stadium && r == 5) ? 0.0f : lvl * absorb * std::pow (direct / d, juce::jmax (0.5f, P.distLaw) * (stadium ? 0.5f : 1.0f));
            reflGPrev[(size_t) r] = reflG[(size_t) r];
            if (layout != nullptr) layout->gains (az, el, 0.85f, reflG[(size_t) r].data());
        }
        reflInit = true;
        reflA = onePole (9000.0f - 7000.0f * P.roomDamp);

        static const float baseMs[kRevLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f, 59.1f, 61.7f,
                                                 67.3f, 71.9f, 73.1f, 79.7f, 83.9f, 89.1f, 97.3f, 101.9f };
        const float scale = juce::jlimit (0.15f, 4.0f, P.roomSize / 15.0f);
        for (int i = 0; i < kRevLines; ++i)
        {
            const float target = juce::jlimit (16.0f, (float) revLen - 8.0f, baseMs[i] * scale * 0.001f * (float) sr);
            revDelay[(size_t) i] = revDelay[(size_t) i] <= 0.0f ? target : revDelay[(size_t) i] + (target - revDelay[(size_t) i]) * 0.02f;
            revFb[(size_t) i] = std::pow (10.0f, -3.0f * revDelay[(size_t) i] / (juce::jmax (0.1f, P.roomDecay) * (float) sr));
        }
        revA = onePole (16000.0f - 13500.0f * P.roomDamp);
        revAmp0 = revAmp1;
        revAmp1 = P.revDb <= -59.0f ? 0.0f : juce::Decibels::decibelsToGain (P.revDb) * 0.6f;
        preDelay = juce::jlimit (8.0f, (float) preLen - 8.0f, (P.roomSize * 1.5f / kSoundSpeed) * (float) sr);
    }

    //--------------------------------------------------------------------------
    // Swarm
    void updateFeeds()
    {
        // agents copy the sources in turn (a stereo source gives its left and right in turn)
        feedCount = 0;
        for (int i = 0; i < kMaxSources; ++i)
        {
            const auto& s = source[(size_t) i];
            if (! s.enabled) continue;
            feed[(size_t) feedCount++] = s.ch0;
            if (s.stereo) feed[(size_t) feedCount++] = s.ch1;
        }
        if (feedCount == 0) { feed[0] = kMixChannel; feedCount = 1; }
    }

    // The agents are shared between the playing sources (each source's share): one group per
    // source. Mixed: the groups are interleaved and form one flock; per source: each group is its
    // own flock round its source, or its own sector of the stands.
    struct Group
    {
        int src = -1, ch0 = kMixChannel, ch1 = kMixChannel, start = 0, count = 0, cum = 0;
        bool stereo = false;
        float gain = 1.0f, pos[3] {}, prev[3] {};
    };

    void updateGroups (int N)
    {
        int n = 0;
        float wsum = 0.0f;
        for (int i = 0; i < kMaxSources; ++i)
        {
            const auto& s = source[(size_t) i];
            if (! s.enabled) continue;
            auto& g = grp[(size_t) n++];
            const bool same = g.src == i;
            g.src = i; g.ch0 = s.ch0; g.ch1 = s.stereo ? s.ch1 : s.ch0; g.stereo = s.stereo;
            g.gain = juce::Decibels::decibelsToGain (P.src[(size_t) i].swarmDb, -60.0f);
            for (int k = 0; k < 3; ++k) { g.prev[k] = same ? g.pos[k] : s.pos[k]; g.pos[k] = s.pos[k]; }
            wsum += juce::jmax (0.0f, P.src[(size_t) i].swarmShare);
        }
        if (n == 0)
        {
            auto& g = grp[0];
            const bool same = g.src == -1 && grpCount == 1;
            g.src = -1; g.ch0 = g.ch1 = kMixChannel; g.stereo = false; g.gain = 1.0f;
            for (int k = 0; k < 3; ++k) { g.prev[k] = same ? g.pos[k] : centroid[k]; g.pos[k] = centroid[k]; }
            n = 1; wsum = 0.0f;
        }
        grpCount = n;

        // agents per group (largest remainder), a share of 0 gets none
        std::array<float, kMaxSources> want {};
        int given = 0;
        for (int g = 0; g < n; ++g)
        {
            const float w = wsum > 1e-6f ? juce::jmax (0.0f, grp[(size_t) g].src >= 0 ? P.src[(size_t) grp[(size_t) g].src].swarmShare : 1.0f) / wsum
                                         : 1.0f / (float) n;
            want[(size_t) g] = w * (float) N;
            grp[(size_t) g].count = (int) want[(size_t) g];
            given += grp[(size_t) g].count;
        }
        while (given < N)
        {
            int best = 0; float br = -1.0f;
            for (int g = 0; g < n; ++g)
            {
                const float r = want[(size_t) g] - (float) grp[(size_t) g].count;
                if (r > br) { br = r; best = g; }
            }
            ++grp[(size_t) best].count; ++given;
        }
        int cum = 0;
        for (int g = 0; g < n; ++g) { grp[(size_t) g].cum = cum; cum += grp[(size_t) g].count; }

        // reassign only when something changed
        uint64_t key = 1469598103934665603ull;
        auto mix = [&key] (uint64_t v) { key ^= v; key *= 1099511628211ull; };
        mix ((uint64_t) P.swarmMode); mix ((uint64_t) N); mix ((uint64_t) P.swarmLayout);
        for (int g = 0; g < n; ++g) { mix ((uint64_t) (grp[(size_t) g].src + 2)); mix ((uint64_t) grp[(size_t) g].count); mix ((uint64_t) (grp[(size_t) g].ch0 * 64 + grp[(size_t) g].ch1)); }
        if (key == assignKey) return;
        assignKey = key;
        assignChanged = true;

        std::array<int, kMaxSources> taken {};
        for (int k = 0; k < N; ++k)
        {
            int g = 0;
            if (P.swarmMode == SwarmPerSource)
            {
                while (g < n - 1 && k >= grp[(size_t) g].cum + grp[(size_t) g].count) ++g;
            }
            else
            {
                // interleaved: the group furthest behind its share takes the next agent
                float best = -1e9f;
                for (int h = 0; h < n; ++h)
                {
                    if (taken[(size_t) h] >= grp[(size_t) h].count) continue;
                    const float lag = (float) grp[(size_t) h].count * (float) (k + 1) / (float) N - (float) taken[(size_t) h];
                    if (lag > best) { best = lag; g = h; }
                }
            }
            agentGrp[(size_t) k] = (uint8_t) g;
            agentIdx[(size_t) k] = (int16_t) taken[(size_t) g]++;
        }
    }

    const Group& groupOf (int k) const { return grp[(size_t) juce::jmin ((int) agentGrp[(size_t) k], grpCount - 1)]; }

    // where an agent is drawn to: its own source (per source), or halfway between its source and
    // the middle of all of them (mixed: one flock that leans towards what each member copies)
    void agentTarget (int k, float out[3], float drag[3]) const
    {
        const auto& g = groupOf (k);
        if (P.swarmMode == SwarmPerSource || grpCount <= 1 || g.src < 0)
        {
            for (int c = 0; c < 3; ++c) { out[c] = g.pos[c]; drag[c] = g.pos[c] - g.prev[c]; }
            if (g.src < 0) for (int c = 0; c < 3; ++c) { out[c] = attr[c]; drag[c] = attr[c] - prevAttr[c]; }
            return;
        }
        for (int c = 0; c < 3; ++c)
        {
            out[c] = 0.5f * (g.pos[c] + attr[c]);
            drag[c] = 0.5f * ((g.pos[c] - g.prev[c]) + (attr[c] - prevAttr[c]));
        }
    }

    // per source, in a stadium: each group gets its own sector of the bowl, the first one on the left
    float sectorAngle (int k) const
    {
        const auto& g = groupOf (k);
        const int N = juce::jmax (1, assignN);
        const float frac = (agentIdx[(size_t) k] + 0.15f + 0.7f * hash01 (P.seed, k, 52)) / (float) juce::jmax (1, g.count);
        const float first = (float) grp[0].count / (float) N;
        return juce::MathConstants<float>::pi + juce::MathConstants<float>::twoPi * (((float) g.cum + frac * (float) g.count) / (float) N - 0.5f * first);
    }

    // Stadium geometry: tiers of an oval bowl, the listener on the pitch or in the first tier.
    void stadiumPoint (int k, int salt, float out[3], float& angle, float angleOverride = -100.0f) const
    {
        const float S = juce::jlimit (40.0f, 400.0f, P.stadiumSize);
        const int tiers = juce::jlimit (1, 4, P.tiers);
        const float fx = S * 0.32f, fy = S * 0.21f, step = S * 0.07f;
        // tiers further out hold more people
        float wsum = 0.0f;
        for (int t = 0; t < tiers; ++t) wsum += (fx + fy + 2.0f * step * (float) t);
        float pick = hash01 (P.seed + salt, k, 51) * wsum;
        int tier = 0;
        for (int t = 0; t < tiers; ++t)
        {
            const float w = fx + fy + 2.0f * step * (float) t;
            if (pick < w) { tier = t; break; }
            pick -= w;
            tier = t;
        }
        angle = angleOverride > -99.0f ? angleOverride : juce::MathConstants<float>::twoPi * hash01 (P.seed + salt, k, 52);
        const float jit = (hash01 (P.seed + salt, k, 53) - 0.5f) * step * 0.8f;
        const float rx = fx + 6.0f + step * (float) tier + jit, ry = fy + 6.0f + step * (float) tier + jit;
        out[0] = rx * std::cos (angle);
        out[1] = ry * std::sin (angle);
        out[2] = 1.0f + S * 0.045f * (float) tier + (hash01 (P.seed + salt, k, 54) - 0.5f) * 1.5f - 1.6f;
        if (P.listenerPos == 1)
        {
            // in the stands: on the near side, first tier
            out[1] += fy + 6.0f;
            out[2] -= 1.0f;
        }
    }

    // In the stands most of the crowd is far away and a few neighbours are very close: find the
    // reference distance that gives the whole crowd the same total level as from the pitch.
    float crowdPower (bool inStands, float distRef)
    {
        const int saved = P.listenerPos;
        P.listenerPos = inStands ? 1 : 0;
        float sum = 0.0f, p[3], ang;
        for (int k = 0; k < kMaxAgents; k += 2)
        {
            stadiumPoint (k, 0, p, ang);
            const float d = std::sqrt (p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
            sum += std::pow (1.0f / juce::jmax (1.0f, d / distRef), 2.0f * P.distLaw);
        }
        P.listenerPos = saved;
        return sum;
    }

    float standsReference()
    {
        const float S = juce::jlimit (40.0f, 400.0f, P.stadiumSize);
        if (P.distLaw < 0.01f) return 3.0f;
        const float target = crowdPower (false, S * 0.21f + 6.0f);
        float lo = 1.0f, hi = S * 2.0f;
        for (int it = 0; it < 24; ++it)
        {
            const float mid = std::sqrt (lo * hi);
            if (crowdPower (true, mid) < target) lo = mid; else hi = mid;
        }
        return std::sqrt (lo * hi);
    }

    void seedAgent (int k)
    {
        auto& a = agent[(size_t) k];
        const int sd = P.seed;
        if (P.swarmLayout == LayoutStadium)
        {
            if (P.swarmMode == SwarmPerSource) stadiumPoint (k, 0, a.pos, a.angle, sectorAngle (k));
            else stadiumPoint (k, 0, a.pos, a.angle);
            a.vel[0] = a.vel[1] = a.vel[2] = 0.0f;
        }
        else
        {
            // a point in a ball around the swarm centre, flattened by Height
            float r = P.spread * std::cbrt (hash01 (sd, k, 1));
            float th = juce::MathConstants<float>::twoPi * hash01 (sd, k, 2), ph = std::acos (2.0f * hash01 (sd, k, 3) - 1.0f);
            float tg[3], dr[3];
            agentTarget (k, tg, dr);
            a.pos[0] = tg[0] + r * std::sin (ph) * std::cos (th);
            a.pos[1] = tg[1] + r * std::sin (ph) * std::sin (th);
            a.pos[2] = tg[2] + r * std::cos (ph) * juce::jmax (0.05f, P.height);
            const float vth = juce::MathConstants<float>::twoPi * hash01 (sd, k, 4);
            a.vel[0] = std::cos (vth) * P.swarmSpeed; a.vel[1] = std::sin (vth) * P.swarmSpeed; a.vel[2] = 0.0f;
        }
        a.hint = -1;
        a.lp = 0.0f; a.sawPhase = hash01 (sd, k, 5);
        a.evLeft = 0; a.evIndex = 0; a.evPos = 0;
        a.s0.n = a.s1.n = 0;
        a.d0 = a.d1 = -1.0f;
    }

    void agentVoice (int k)    // per-agent values that follow the knobs (cheap, every step)
    {
        auto& a = agent[(size_t) k];
        const int sd = P.seed;
        // chant: some agents sing together (little detune, little delay)
        const bool together = hash01 (sd, k, 61) < P.chant;
        a.pitch = std::pow (2.0f, (hash01 (sd, k, 6) * 2.0f - 1.0f) * P.pitchJitter * (together ? 0.15f : 1.0f) / 1200.0f);
        a.timeOffset = hash01 (sd, k, 7) * P.timeSpreadMs * (together ? 0.03f : 1.0f) * 0.001f * (float) sr;
        a.level = juce::Decibels::decibelsToGain (-P.levelSpreadDb * hash01 (sd, k, 8));
        const auto& g = groupOf (k);
        a.channel = (g.stereo && (agentIdx[(size_t) k] & 1)) ? g.ch1 : g.ch0;
    }

    // crowd excitement: slow swells, and a wave running round the stadium
    float swellGain() const
    {
        if (P.swell <= 0.0f) return 1.0f;
        const float T = juce::jmax (1.0f, P.swellSec);
        const float t = (float) clockSec;
        const float n = 0.6f * std::sin (juce::MathConstants<float>::twoPi * t / T + 1.3f)
                      + 0.4f * std::sin (juce::MathConstants<float>::twoPi * t / (T * 0.37f) + 4.1f);
        return juce::jmax (0.15f, 1.0f + P.swell * 0.8f * n);
    }

    float waveGain (float angle) const
    {
        if (P.wave <= 0.0f) return 1.0f;
        const float w = std::fmod ((float) clockSec / 8.0f, 1.0f) * juce::MathConstants<float>::twoPi;
        float d = angle - w;
        d -= juce::MathConstants<float>::twoPi * std::round (d / juce::MathConstants<float>::twoPi);
        return 1.0f + 2.5f * P.wave * std::exp (-(d * d) / (0.35f * 0.35f));
    }

    void controlSwarm (float dt)
    {
        updateFeeds();
        const bool stadium = P.swarmLayout == LayoutStadium;
        const int want = P.swarmOn ? juce::jlimit (0, kMaxAgents, juce::jmin (P.agents, P.agentLimit)) : 0;
        assignN = juce::jmax (1, want);
        updateGroups (assignN);
        const float skey[] = { (float) P.seed, stadium ? 1.0f : 0.0f, P.stadiumSize, (float) P.tiers, (float) P.listenerPos, P.distLaw };
        bool reseed = agentsSeeded != P.seed;
        for (int i = 0; i < 6; ++i) if (skey[i] != stadiumKey[(size_t) i]) reseed = true;
        if (reseed)
        {
            for (int i = 0; i < 6; ++i) stadiumKey[(size_t) i] = skey[i];
            for (int k = 0; k < kMaxAgents; ++k) seedAgent (k);
            agentsSeeded = P.seed;
            const float S = juce::jlimit (40.0f, 400.0f, P.stadiumSize);
            stadiumRy = S * 0.21f + 6.0f;
            stadiumNear = S * 0.21f + 6.0f;
            if (P.listenerPos == 1) stadiumNear = standsReference();
            assignChanged = false;
        }
        if (assignChanged)
        {
            // a source came or went, or its share changed: per source in a stadium the sectors move
            assignChanged = false;
            if (stadium)
                for (int k = 0; k < assignN; ++k)
                {
                    auto& a = agent[(size_t) k];
                    if (P.swarmMode == SwarmPerSource) stadiumPoint (k, 0, a.pos, a.angle, sectorAngle (k));
                    else stadiumPoint (k, 0, a.pos, a.angle);
                }
        }

        int active = 0;
        const float speed = juce::jmax (0.0f, P.swarmSpeed);
        const int N = juce::jmax (1, want);
        const float sepR = juce::jmax (0.3f, P.spread * 1.2f / std::cbrt ((float) N));
        const float t = (float) tick * dt;
        const float normGain = juce::Decibels::decibelsToGain (P.swarmDb) * swellGain()
                             / std::sqrt ((float) N * juce::jlimit (0.05f, 1.0f, P.density) * 0.5f + 0.5f);
        // in a stadium the level is relative to the nearest seats, so the bowl is not lost in distance
        const float distRef = stadium ? juce::jmax (1.0f, stadiumNear) : 1.0f;

        for (int k = 0; k < kMaxAgents; ++k)
        {
            auto& a = agent[(size_t) k];
            const bool on = k < want;
            if (on && ! a.active && a.fade <= 0.0f) { seedAgent (k); a.active = true; }
            a.fadeTarget = on ? 1.0f : 0.0f;
            if (! on && a.fade <= 0.0f) { a.active = false; viewAgentOn[(size_t) k].store (false); continue; }
            ++active;
            agentVoice (k);

            if (! stadium)
            {
                // ---- flocking (a few neighbours per step, rotating: cheap and deterministic)
                float coh[3] {}, sep[3] {}, ali[3] {};
                int nn = 0;
                float tg[3], drag[3];
                agentTarget (k, tg, drag);
                // neighbours: the whole flock (mixed), or only the agents of the same source
                int gs = 0, gn = N, kk = k;
                if (P.swarmMode == SwarmPerSource && k < N)
                {
                    const auto& g = groupOf (k);
                    gs = g.cum; gn = juce::jmax (1, g.count); kk = k - gs;
                }
                if (gn > 1)
                {
                    for (int m = 0; m < 10; ++m)
                    {
                        const int j = gs + (kk + 1 + ((m * 37 + (int) tick * 7) % (gn - 1))) % gn;
                        if (j == k) continue;
                        const auto& b = agent[(size_t) j];
                        float d[3] = { a.pos[0] - b.pos[0], a.pos[1] - b.pos[1], a.pos[2] - b.pos[2] };
                        const float dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
                        for (int c = 0; c < 3; ++c) { coh[c] += b.pos[c]; ali[c] += b.vel[c]; }
                        if (dd < sepR * sepR && dd > 1e-6f)
                            for (int c = 0; c < 3; ++c) sep[c] += d[c] / dd * sepR;
                        ++nn;
                    }
                }
                float des[3] {};
                const float inv = 1.0f / P.spread;
                for (int c = 0; c < 3; ++c)
                {
                    if (nn > 0)
                    {
                        des[c] += P.cohesion * (coh[c] / (float) nn - a.pos[c]) * inv * speed * 1.5f;
                        des[c] += P.alignment * (ali[c] / (float) nn);
                    }
                    des[c] += P.separation * sep[c] * speed;
                    des[c] += P.attract * (tg[c] - a.pos[c]) * inv * speed;
                }
                const float w1 = 0.13f + 0.21f * hash01 (P.seed, k, 9), w2 = 0.11f + 0.19f * hash01 (P.seed, k, 10);
                des[0] += P.wander * speed * std::sin (t * w1 * 6.28f + 7.0f * hash01 (P.seed, k, 11)) * 1.5f;
                des[1] += P.wander * speed * std::cos (t * w2 * 6.28f + 7.0f * hash01 (P.seed, k, 12)) * 1.5f;
                des[2] += P.wander * speed * P.height * std::sin (t * (w1 + w2) * 3.14f + 7.0f * hash01 (P.seed, k, 13));
                float off[3] = { a.pos[0] - tg[0], a.pos[1] - tg[1], a.pos[2] - tg[2] };
                const float od = std::sqrt (off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
                if (od > P.spread)
                    for (int c = 0; c < 3; ++c) des[c] -= off[c] / od * (od - P.spread) * inv * (speed + 1.0f) * 3.0f;
                des[2] -= off[2] * (1.0f - P.height) * 3.0f;

                const float steer = juce::jmin (1.0f, 2.5f * dt);
                for (int c = 0; c < 3; ++c) a.vel[c] += (des[c] - a.vel[c]) * steer;
                const float vmag = std::sqrt (a.vel[0] * a.vel[0] + a.vel[1] * a.vel[1] + a.vel[2] * a.vel[2]);
                const float vmax = speed * 1.6f + 0.2f;
                if (vmag > vmax) for (int c = 0; c < 3; ++c) a.vel[c] *= vmax / vmag;
                for (int c = 0; c < 3; ++c) a.pos[c] += a.vel[c] * dt + drag[c];
                if (! std::isfinite (a.pos[0] + a.pos[1] + a.pos[2] + a.vel[0] + a.vel[1] + a.vel[2])) seedAgent (k);
            }

            // ---- audio targets
            float az, el, d;
            Spatial::toDirection (a.pos[0], a.pos[1], a.pos[2], az, el, d);
            d = juce::jmax (kMinDist, d);
            const float dop = (P.doppler && P.agentDoppler ? P.dopplerAmount : 0.0f) * d / kSoundSpeed * (float) sr;
            const bool first = a.d1 < 0.0f;
            a.d0 = first ? dop : a.d1;
            a.d1 = first ? dop : slewDelay (a.d0, dop);
            a.g0 = first ? 0.0f : a.g1;
            a.g1 = std::pow (1.0f / juce::jmax (1.0f, d / distRef), P.distLaw) * a.level * normGain
                 * (stadium ? waveGain (a.angle) : 1.0f) * groupOf (k).gain;
            a.a0 = first ? onePole (20000.0f) : a.a1;
            a.a1 = onePole (P.airAbs ? 20000.0f / (1.0f + d / 25.0f) : 20000.0f);
            a.s0 = a.s1;
            if (layout != nullptr)
            {
                if (layout->isSparse()) layout->sparse (az, el, a.s1, a.hint);
                else if (bed != nullptr) bed->sparse (az, el, a.s1, a.hint);
            }
            if (first) a.s0 = a.s1;

            if ((tick & 3) == 0)
            {
                viewAgent[(size_t) k][0].store (a.pos[0]); viewAgent[(size_t) k][1].store (a.pos[1]); viewAgent[(size_t) k][2].store (a.pos[2]);
                viewAgentOn[(size_t) k].store (true);
                viewAgentSrc[(size_t) k].store (groupOf (k).src);
            }
        }
        viewActiveAgents.store (active);
        swarmActive = active > 0;
    }

    //--------------------------------------------------------------------------
    // Mass: thousands more voices, as short grains read from the recent input and spread
    // over fixed points around (the stands, or a shell around the swarm).
    uint32_t nextRandom() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
    float rand01() { return (float) (nextRandom() & 0xFFFFFF) / 16777216.0f; }

    void controlMass()
    {
        massActive = P.swarmOn && P.mass > 0.001f;
        if (! massActive && ! massFading) return;
        const bool stadium = P.swarmLayout == LayoutStadium;
        const float distRef = stadium ? juce::jmax (1.0f, stadiumNear) : 1.0f;
        // sin windows on two reads half a length apart: constant power per stream
        const float base = P.mass * juce::Decibels::decibelsToGain (P.swarmDb) * swellGain() * 1.6f
                         / std::sqrt ((float) kMassStreams);
        const float jitter = juce::jlimit (12.0f, 45.0f, P.pitchJitter);
        float peak = 0.0f;
        for (int m = 0; m < kMassStreams; ++m)
        {
            auto& ms = mass[(size_t) m];
            // per source, each stream belongs to one source (in proportion to its share of agents)
            const bool per = P.swarmMode == SwarmPerSource && grpCount > 1;
            ms.grp = 0;
            if (per)
            {
                const float at = ((float) m + 0.5f) / (float) kMassStreams * (float) assignN;
                while (ms.grp < grpCount - 1 && at >= (float) (grp[(size_t) ms.grp].cum + grp[(size_t) ms.grp].count)) ++ms.grp;
            }
            const auto& g = grp[(size_t) ms.grp];
            float p[3];
            if (stadium)
            {
                if (per)
                {
                    const int N = juce::jmax (1, assignN);
                    const float first = (float) grp[0].count / (float) N;
                    const float frac = hash01 (P.seed, m, 76);
                    const float ang = juce::MathConstants<float>::pi
                                    + juce::MathConstants<float>::twoPi * (((float) g.cum + frac * (float) g.count) / (float) N - 0.5f * first);
                    stadiumPoint (m, 977, p, ms.angle, ang);
                }
                else stadiumPoint (m, 977, p, ms.angle);
            }
            else
            {
                // a shell around the swarm (or around its source), a little bigger than the swarm
                const float th = juce::MathConstants<float>::twoPi * hash01 (P.seed, m, 71);
                const float ph = std::acos (2.0f * hash01 (P.seed, m, 72) - 1.0f);
                const float r = P.spread * 1.3f;
                const float* o = per ? g.pos : attr;
                p[0] = o[0] + r * std::sin (ph) * std::cos (th);
                p[1] = o[1] + r * std::sin (ph) * std::sin (th);
                p[2] = o[2] + r * std::cos (ph) * juce::jmax (0.1f, P.height);
                ms.angle = th;
            }
            float az, el, d;
            Spatial::toDirection (p[0], p[1], p[2], az, el, d);
            d = juce::jmax (1.0f, d);
            ms.g0 = ms.g1;
            const float srcGain = per ? g.gain : 1.0f;
            ms.g1 = massActive ? base * srcGain * std::pow (1.0f / juce::jmax (1.0f, d / distRef), P.distLaw * 0.7f) * (stadium ? waveGain (ms.angle) : 1.0f) : 0.0f;
            // softer and a little different on every stream, so they melt together
            const float h = hash01 (P.seed, m, 73);
            ms.lpA = onePole (juce::jmin (7000.0f, 16000.0f / (1.0f + d / 25.0f)) * (0.75f + 0.5f * h));
            ms.hpA = onePole (60.0f + 140.0f * hash01 (P.seed, m, 74));
            ms.rate = std::pow (2.0f, (hash01 (P.seed, m, 75) * 2.0f - 1.0f) * jitter / 1200.0f);
            ms.s0 = ms.s1;
            if (layout != nullptr)
            {
                if (layout->isSparse()) layout->sparse (az, el, ms.s1, ms.hint);
                else if (bed != nullptr) bed->sparse (az, el, ms.s1, ms.hint);
            }
            if (ms.s0.n == 0) ms.s0 = ms.s1;
            peak = juce::jmax (peak, ms.g0, ms.g1);
        }
        massFading = peak > 0.0f;
    }

    // mean peak level of the history between two delays (samples behind the write head)
    float levelBetween (int ch, float dNear, float dFar) const
    {
        if (levLen <= 0) return 0.0f;
        const int bNow = histW / kLevBlock;
        const int b0 = (int) (juce::jmax (0.0f, dNear) / kLevBlock) + 1, b1 = juce::jmax (b0, (int) (dFar / kLevBlock));
        const int step = juce::jmax (1, (b1 - b0) / 6);
        float sum = 0.0f; int n = 0;
        for (int b = b0; b <= b1; b += step, ++n)
            sum += levHist[(size_t) ch][(size_t) ((bNow - b + levLen) % levLen)];
        return n > 0 ? sum / (float) n : 0.0f;
    }

    // a long read (0.5 to 2 s) taken in a passage that has level, never in a silence
    static float fastSinPi (float x) noexcept      // sin (pi x) for x in [0, 1], parabolic approximation
    {
        const float y = 4.0f * x * (1.0f - x);
        return y * (0.775f + 0.225f * y);
    }

    void restartGrain (MassGrain& g, float rate, float wantedLen, int grpIndex)
    {
        g.len = juce::jlimit (0.5f, 2.0f, wantedLen > 0.0f ? wantedLen / (float) sr : 0.5f + 1.5f * rand01()) * (float) sr;
        g.pos = 0.0f;
        const float margin = std::abs (1.0f - rate) * g.len + 64.0f;
        const float maxStart = (float) histLen - 8192.0f - margin;
        const float window = juce::jmin (maxStart, juce::jmax (1.0f, P.timeSpreadMs * 0.001f + 2.0f) * (float) sr);
        float bestLev = -1.0f;
        for (int t = 0; t < 6; ++t)
        {
            int ch;
            if (grpIndex >= 0)
            {
                const auto& gr = grp[(size_t) grpIndex];
                ch = (gr.stereo && (nextRandom() & 1)) ? gr.ch1 : gr.ch0;
            }
            else ch = feed[(size_t) (nextRandom() % (uint32_t) feedCount)];
            const float st = margin + rand01() * juce::jmax (1.0f, window - margin);
            // what this read will play: from st behind the head, the following len samples
            const float lev = levelBetween (ch, st - g.len, st);
            if (lev > bestLev) { bestLev = lev; g.start = st; g.ch = ch; }
        }
    }

    //==========================================================================
    float readHist (int ch, float delay) const     // cubic (Hermite) read, delay in samples behind the write head
    {
        const float rp = (float) (histW + histLen) - delay;
        const int i = (int) rp;
        const float f = rp - (float) i;
        const int m = histLen - 1;
        const float* h = hist[(size_t) ch].data();
        const float y0 = h[(i - 1) & m], y1 = h[i & m], y2 = h[(i + 1) & m], y3 = h[(i + 2) & m];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    float readHistLinear (int ch, float delay) const
    {
        const float rp = (float) (histW + histLen) - delay;     // kept positive: a plain cast floors
        const int i = (int) rp;
        const float f = rp - (float) i;
        const int m = histLen - 1;
        const float* h = hist[(size_t) ch].data();
        return h[i & m] + (h[(i + 1) & m] - h[i & m]) * f;
    }

    static float readLine (const std::vector<float>& l, int w, float delay)
    {
        const int len = (int) l.size();
        const float rp = (float) w - delay;
        const int i = (int) std::floor (rp);
        const float f = rp - (float) i;
        const int m = len - 1;
        return l[(size_t) (i & m)] + (l[(size_t) ((i + 1) & m)] - l[(size_t) (i & m)]) * f;
    }

    //--------------------------------------------------------------------------
    void render (const float* const* in, juce::AudioBuffer<float>& io, int start, int len, int nch, bool mismatch)
    {
        const auto* L = layout;
        if (L == nullptr) { for (int c = 0; c < nch; ++c) io.clear (c, start, len); return; }
        const int B = L->buses;
        const int outCh = L->outChannels;
        const bool ambi = L->kind == Spatial::Kind::ambisonics;
        const float maxDelay = (float) histLen - 2048.0f;
        const bool useBed = ambi && (swarmActive || massActive || massFading);

        for (int b = 0; b < B; ++b) std::fill (bus[(size_t) b].begin(), bus[(size_t) b].begin() + len, 0.0f);
        if (useBed) for (auto& bb : bedBus) std::fill (bb.begin(), bb.begin() + len, 0.0f);

        int seenCount = 0;
        for (int c = 0; c < kMaxInputs; ++c) if (inputSeen[(size_t) c]) ++seenCount;
        const float mixGain = 1.0f / std::sqrt ((float) juce::jmax (1, seenCount));

        for (int i = 0; i < len; ++i)
        {
            // ---- inputs into the history (sanitised: no NaN, no absurd levels)
            float mix = 0.0f;
            for (int c = 0; c < kMaxInputs; ++c)
            {
                float x = in[c] != nullptr ? in[c][start + i] : 0.0f;
                if (! std::isfinite (x)) x = 0.0f;
                x = juce::jlimit (-16.0f, 16.0f, x);
                if (x != 0.0f && ! inputSeen[(size_t) c] && std::abs (x) > 1e-6f) { inputSeen[(size_t) c] = true; viewInputSeen[(size_t) c].store (true); }
                hist[(size_t) c][(size_t) histW] = x;
                levAcc[(size_t) c] = juce::jmax (levAcc[(size_t) c], std::abs (x));
                mix += x;
            }
            hist[kMixChannel][(size_t) histW] = mix * mixGain;
            levAcc[kMixChannel] = juce::jmax (levAcc[kMixChannel], std::abs (mix * mixGain));
            if ((histW & (kLevBlock - 1)) == kLevBlock - 1)
            {
                const int b = histW / kLevBlock;
                for (int c = 0; c < kHistChannels; ++c) { levHist[(size_t) c][(size_t) b] = levAcc[(size_t) c]; levAcc[(size_t) c] = 0.0f; }
            }
            const float a = (float) (ctrlPos + i + 1) / (float) kCtrl;     // position inside the control step
            float roomSend = 0.0f, lfeSum = 0.0f;

            // ---- sources
            for (int si = 0; si < kMaxSources; ++si)
            {
                auto& s = source[(size_t) si];
                if (s.jumping)
                {
                    s.jumpFade = juce::jmax (0.0f, s.jumpFade - jumpStep);
                    if (s.jumpFade <= 0.0f) { s.jumping = false; s.snapPending = true; }
                }
                else s.jumpFade = juce::jmin (1.0f, s.jumpFade + jumpStep);
                if (s.g0 <= 0.0f && s.g1 <= 0.0f) continue;
                if (s.ch0 < 0) continue;
                const float g = (s.g0 + (s.g1 - s.g0) * a) * s.jumpFade;
                const float dly = juce::jlimit (3.0f, maxDelay, s.d0 + (s.d1 - s.d0) * a);
                const float coef = s.a0 + (s.a1 - s.a0) * a;
                const int chs[2] = { s.ch0, s.ch1 };
                float xs[2];
                for (int k = 0; k < (s.stereo ? 2 : 1); ++k)
                {
                    float x = readHist (chs[k], dly);
                    s.lp[k] += (x - s.lp[k]) * coef;               // air absorption / occlusion
                    x = s.lp[k];
                    s.nf[k] += (x - s.nf[k]) * nfCoef;            // near-field low boost
                    xs[k] = (x + s.nfAmount * s.nf[k]) * g;
                }
                const float* g0L = s.GPrev[0].data(); const float* g1L = s.G[0].data();
                if (s.stereo)
                {
                    const float* g0R = s.GPrev[1].data(); const float* g1R = s.G[1].data();
                    for (int b = 0; b < B; ++b)
                        bus[(size_t) b][(size_t) i] += xs[0] * (g0L[b] + (g1L[b] - g0L[b]) * a) + xs[1] * (g0R[b] + (g1R[b] - g0R[b]) * a);
                }
                else
                    for (int b = 0; b < B; ++b)
                        bus[(size_t) b][(size_t) i] += xs[0] * (g0L[b] + (g1L[b] - g0L[b]) * a);
                const float mono = s.stereo ? 0.5f * (xs[0] + xs[1]) : xs[0];
                roomSend += mono;
                lfeSum += mono;
            }

            // ---- swarm
            if (swarmActive)
            {
                for (int k = 0; k < kMaxAgents; ++k)
                {
                    auto& ag = agent[(size_t) k];
                    if (! ag.active) continue;
                    ag.fade += (ag.fadeTarget - ag.fade) * fadeCoef;
                    if (ag.fadeTarget <= 0.0f && ag.fade < 1e-4f) { ag.fade = 0.0f; continue; }
                    float env = 1.0f;
                    const bool continuous = P.swarmSource == SrcLive && P.density >= 0.999f;
                    if (! continuous)
                    {
                        if (ag.evLeft <= 0) startEvent (k);
                        --ag.evLeft; ++ag.evPos;
                        if (! ag.evOn) continue;
                        const float ph = juce::jlimit (0.0f, 1.0f, (float) ag.evPos / (float) ag.evLen);
                        env = 4.0f * ph * (1.0f - ph);
                        env *= env;
                    }
                    const float d = ag.d0 + (ag.d1 - ag.d0) * a;
                    float x;
                    if (P.swarmSource == SrcGrains)
                    {
                        const float rd = ag.grainStart + d + (1.0f - ag.pitch) * (float) ag.evPos;
                        x = readHistLinear (ag.channel, juce::jlimit (1.0f, maxDelay, rd));
                    }
                    else if (std::abs (ag.pitch - 1.0f) < 0.0003f)
                        x = readHistLinear (ag.channel, juce::jlimit (1.0f, maxDelay, ag.timeOffset + d + 1.0f));
                    else
                    {
                        // pitch shift with two crossfaded moving taps (window 40 ms)
                        const float W = 0.04f * (float) sr;
                        ag.sawPhase += (1.0f - ag.pitch) / W;
                        if (ag.sawPhase < 0.0f) ag.sawPhase += 1.0f;
                        if (ag.sawPhase >= 1.0f) ag.sawPhase -= 1.0f;
                        const float p2 = ag.sawPhase < 0.5f ? ag.sawPhase + 0.5f : ag.sawPhase - 0.5f;
                        const float w1 = 4.0f * ag.sawPhase * (1.0f - ag.sawPhase);   // ~ sin(pi * phase), 0 at the jumps
                        const float wa = w1 * w1;
                        const float base = ag.timeOffset + d + 2.0f;
                        x = wa * readHistLinear (ag.channel, juce::jlimit (1.0f, maxDelay, base + ag.sawPhase * W))
                          + (1.0f - wa) * readHistLinear (ag.channel, juce::jlimit (1.0f, maxDelay, base + p2 * W));
                    }
                    ag.lp += (x - ag.lp) * (ag.a0 + (ag.a1 - ag.a0) * a);
                    const float y = ag.lp * (ag.g0 + (ag.g1 - ag.g0) * a) * env * ag.fade;
                    if (y == 0.0f) continue;
                    const float y0 = y * (1.0f - a), y1 = y * a;
                    if (ambi)
                    {
                        for (int s = 0; s < ag.s0.n; ++s) bedBus[(size_t) ag.s0.idx[s]][(size_t) i] += y0 * ag.s0.g[s];
                        for (int s = 0; s < ag.s1.n; ++s) bedBus[(size_t) ag.s1.idx[s]][(size_t) i] += y1 * ag.s1.g[s];
                    }
                    else
                    {
                        for (int s = 0; s < ag.s0.n; ++s) bus[(size_t) ag.s0.idx[s]][(size_t) i] += y0 * ag.s0.g[s];
                        for (int s = 0; s < ag.s1.n; ++s) bus[(size_t) ag.s1.idx[s]][(size_t) i] += y1 * ag.s1.g[s];
                    }
                    roomSend += y;
                    lfeSum += y;
                }
            }

            // ---- mass layer
            if (massActive || massFading)
            {
                for (int m = 0; m < kMassStreams; ++m)
                {
                    auto& ms = mass[(size_t) m];
                    const float gm = ms.g0 + (ms.g1 - ms.g0) * a;
                    if (gm <= 0.0f) continue;
                    float x = 0.0f;
                    for (size_t k = 0; k < ms.g.size(); ++k)
                    {
                        auto& g = ms.g[k];
                        if (g.pos >= g.len)
                        {
                            // the new read peaks when the other one ends, so their sin fades
                            // interleave and the stream never dips (a little drift keeps it alive)
                            const auto& o = ms.g[1 - k];
                            const float wanted = massPrimed[(size_t) m] ? 2.0f * (o.len - o.pos) * (0.85f + 0.3f * rand01()) : 0.0f;
                            restartGrain (g, ms.rate, wanted, (P.swarmMode == SwarmPerSource && grpCount > 1) ? ms.grp : -1);
                            if (! massPrimed[(size_t) m] && k == 1) g.pos = 0.5f * g.len;
                        }
                        const float ph = g.pos / g.len;
                        const float w = fastSinPi (ph);
                        const float rd = g.start + (1.0f - ms.rate) * g.pos;
                        x += w * readHist (g.ch, juce::jlimit (1.0f, maxDelay, rd));
                        g.pos += 1.0f;
                    }
                    massPrimed[(size_t) m] = true;
                    ms.lp += (x - ms.lp) * ms.lpA;
                    ms.hp += (ms.lp - ms.hp) * ms.hpA;
                    const float y = (ms.lp - ms.hp) * gm;
                    const float y0 = y * (1.0f - a), y1 = y * a;
                    if (ambi)
                    {
                        for (int s = 0; s < ms.s0.n; ++s) bedBus[(size_t) ms.s0.idx[s]][(size_t) i] += y0 * ms.s0.g[s];
                        for (int s = 0; s < ms.s1.n; ++s) bedBus[(size_t) ms.s1.idx[s]][(size_t) i] += y1 * ms.s1.g[s];
                    }
                    else
                    {
                        for (int s = 0; s < ms.s0.n; ++s) bus[(size_t) ms.s0.idx[s]][(size_t) i] += y0 * ms.s0.g[s];
                        for (int s = 0; s < ms.s1.n; ++s) bus[(size_t) ms.s1.idx[s]][(size_t) i] += y1 * ms.s1.g[s];
                    }
                    roomSend += y * 0.5f;
                    lfeSum += y;
                }
            }

            // ---- room: early reflections from the room send
            roomLine[(size_t) roomW] = roomSend;
            for (int r = 0; r < 6; ++r)
            {
                const float amp = reflAmp0[(size_t) r] + (reflAmp1[(size_t) r] - reflAmp0[(size_t) r]) * a;
                if (amp <= 0.0f && reflAmp0[(size_t) r] <= 0.0f) continue;
                const float rd = juce::jlimit (1.0f, (float) roomLen - 4.0f, reflD0[(size_t) r] + (reflD1[(size_t) r] - reflD0[(size_t) r]) * a);
                float x = readLine (roomLine, roomW, rd) * amp;
                reflLp[(size_t) r] += (x - reflLp[(size_t) r]) * reflA;
                x = reflLp[(size_t) r];
                const float* gp = reflGPrev[(size_t) r].data(); const float* gc = reflG[(size_t) r].data();
                for (int b = 0; b < B; ++b) bus[(size_t) b][(size_t) i] += x * (gp[b] + (gc[b] - gp[b]) * a);
            }
            roomW = (roomW + 1) & (roomLen - 1);

            // ---- room: diffuse tail (16-line feedback delay network)
            const float ramp = revAmp0 + (revAmp1 - revAmp0) * a;
            preLine[(size_t) preW] = roomSend;
            const float rin = readLine (preLine, preW, preDelay);
            preW = (preW + 1) & (preLen - 1);
            if (ramp > 0.0f || revAmp0 > 0.0f || revActive)
            {
                float o[kRevLines];
                float energy = 0.0f;
                for (int l = 0; l < kRevLines; ++l)
                {
                    float x = readLine (revLine[(size_t) l], revW, revDelay[(size_t) l]);
                    revLp[(size_t) l] += (x - revLp[(size_t) l]) * revA;
                    o[l] = revLp[(size_t) l];
                    energy += o[l] * o[l];
                }
                revActive = energy > 1e-12f || std::abs (rin) > 1e-9f;
                float h[kRevLines];
                for (int l = 0; l < kRevLines; ++l) h[l] = o[l];
                hadamard16 (h);
                for (int l = 0; l < kRevLines; ++l)
                {
                    const float fb = h[l] * 0.25f * revFb[(size_t) l];
                    const float sign = (l * 7 % 3 == 0) ? -1.0f : 1.0f;
                    revLine[(size_t) l][(size_t) revW] = fb + rin * sign * 0.35f;
                }
                for (int l = 0; l < kRevLines; ++l)
                {
                    const float x = o[l] * ramp;
                    const float* gl = revGain[(size_t) l].data();
                    for (int b = 0; b < B; ++b) bus[(size_t) b][(size_t) i] += x * gl[b];
                }
            }
            revW = (revW + 1) & (revLen - 1);

            lfeBuf[(size_t) i] = lfeSum;
            histW = (histW + 1) & (histLen - 1);
        }

        // ---- swarm bed -> Ambisonics
        if (useBed)
            for (int p = 0; p < kBedPoints; ++p)
            {
                const float* gp = bedGain[(size_t) p].data();
                const float* src = bedBus[(size_t) p].data();
                for (int b = 0; b < B; ++b)
                {
                    const float gb = gp[b];
                    if (gb == 0.0f) continue;
                    float* dst = bus[(size_t) b].data();
                    for (int i = 0; i < len; ++i) dst[i] += src[i] * gb;
                }
            }

        // ---- buses -> output channels
        for (int c = 0; c < outCh; ++c) std::fill (outBuf[(size_t) c].begin(), outBuf[(size_t) c].begin() + len, 0.0f);
        if (L->kind == Spatial::Kind::binaural) renderBinaural (B, len);
        else if (L->kind == Spatial::Kind::ambisonics)
            for (int b = 0; b < B; ++b) std::copy (bus[(size_t) b].begin(), bus[(size_t) b].begin() + len, outBuf[(size_t) b].begin());
        else
            for (int b = 0; b < B; ++b)
            {
                const int c = L->busChannel[(size_t) b];
                if (c < 0 || c >= outCh) continue;
                float* dst = outBuf[(size_t) c].data();
                for (int i = 0; i < len; ++i) dst[i] += bus[(size_t) b][(size_t) i];
            }
        if (P.lfe && L->lfeChannel >= 0 && L->lfeChannel < outCh)
        {
            const float la = onePole (120.0f);
            float* dst = outBuf[(size_t) L->lfeChannel].data();
            for (int i = 0; i < len; ++i)
            {
                lfeZ1 += (lfeBuf[(size_t) i] - lfeZ1) * la;
                lfeZ2 += (lfeZ1 - lfeZ2) * la;
                dst[i] += lfeZ2;
            }
        }

        // ---- per-channel alignment (custom layouts)
        bool anyDelay = false;
        for (int c = 0; c < outCh; ++c) if (L->channelDelaySec[(size_t) c] > 0.0f || L->channelGain[(size_t) c] != 1.0f) anyDelay = true;
        if (anyDelay)
        {
            for (int i = 0; i < len; ++i)
            {
                for (int c = 0; c < outCh; ++c)
                {
                    auto& line = chanDelay[(size_t) c];
                    line[(size_t) chanW] = outBuf[(size_t) c][(size_t) i];
                    const int dS = juce::jmin (chanDelayMask - 1, (int) std::lround (L->channelDelaySec[(size_t) c] * (float) sr));
                    outBuf[(size_t) c][(size_t) i] = line[(size_t) ((chanW - dS) & chanDelayMask)] * L->channelGain[(size_t) c];
                }
                chanW = (chanW + 1) & chanDelayMask;
            }
        }

        // ---- output stage: gain, fades, DC blocker, NaN guard, limiter, soft clip
        const float outGain = juce::Decibels::decibelsToGain (P.outDb);
        const float ceiling = juce::Decibels::decibelsToGain (juce::jlimit (-12.0f, 0.0f, P.ceilingDb));
        const float dcR = 1.0f - juce::MathConstants<float>::twoPi * 5.0f / (float) sr;
        const float fadeStep = 1.0f / (0.3f * (float) sr), quick = 1.0f / (0.02f * (float) sr);
        const float relCoef = 1.0f - std::exp (-1.0f / (0.15f * (float) sr));
        const float atkCoef = 1.0f - std::exp (-3.0f / (float) kLookahead);
        const int usable = juce::jmin (outCh, nch, Spatial::maxChannels);
        bool bad = false;
        float minGain = 1.0f;

        for (int i = 0; i < len; ++i)
        {
            if (switching || panicking) globalFade = juce::jmax (0.0f, globalFade - quick);
            else if (globalFade < 1.0f) globalFade = juce::jmin (1.0f, globalFade + (fadeInPending ? fadeStep : quick));
            if (globalFade <= 0.0f)
            {
                if (switching) { layout = pendingLayout.load(); switching = false; setupLayout(); }
                if (panicking) { panicking = false; resetState (true); }
            }
            if (globalFade >= 1.0f) fadeInPending = false;

            const float gain = outGain * globalFade * (mismatch && P.muteMismatch ? 0.0f : 1.0f);
            float peak = 0.0f;
            for (int c = 0; c < usable; ++c)
            {
                float v = outBuf[(size_t) c][(size_t) i] * gain;
                if (P.dcBlock)
                {
                    const float y = v - dcX[(size_t) c] + dcR * dcY[(size_t) c];
                    dcX[(size_t) c] = v; dcY[(size_t) c] = y; v = y;
                }
                if (! std::isfinite (v)) { bad = true; v = 0.0f; }
                outBuf[(size_t) c][(size_t) i] = v;
                peak = juce::jmax (peak, std::abs (v));
            }
            // look-ahead limiter, linked over every channel
            const int rd = (limW + 1) % kLookahead;    // oldest slot = kLookahead samples ago
            limPeak[(size_t) rd] = peak;
            float wmax = 0.0f;
            for (int k = 0; k < kLookahead; ++k) wmax = juce::jmax (wmax, limPeak[(size_t) k]);
            const float tgt = wmax > ceiling ? ceiling / wmax : 1.0f;
            limGain = tgt < limGain ? limGain + (tgt - limGain) * atkCoef : limGain + (tgt - limGain) * relCoef;
            minGain = juce::jmin (minGain, limGain);
            for (int c = 0; c < nch; ++c)
            {
                float v = 0.0f;
                if (c < usable)
                {
                    auto& line = limLine[(size_t) c];
                    v = line[(size_t) rd] * limGain;
                    line[(size_t) rd] = outBuf[(size_t) c][(size_t) i];
                    if (P.softClip)
                    {
                        const float knee = ceiling * 0.8f, av = std::abs (v);
                        if (av > knee) v = std::copysign (knee + (ceiling - knee) * std::tanh ((av - knee) / (ceiling - knee)), v);
                    }
                    v = juce::jlimit (-ceiling, ceiling, v);
                    if (c == pingChannel && pingLeft > 0)
                    {
                        // test noise: -18 dBFS with 20 ms fades
                        const int pos = pingLen - pingLeft;
                        const float fade = juce::jmin (1.0f, juce::jmin ((float) pos, (float) pingLeft) / (0.02f * (float) sr));
                        pingRng = pingRng * 1664525u + 1013904223u;
                        v += 0.126f * fade * ((float) (pingRng >> 8) / 8388608.0f - 1.0f);
                    }
                    meterPeak[(size_t) c] = juce::jmax (meterPeak[(size_t) c], std::abs (v));
                }
                io.setSample (c, start + i, v);
            }
            limW = rd;
            if (pingLeft > 0) --pingLeft;
        }
        viewLimiterDb.store (juce::Decibels::gainToDecibels (minGain, -60.0f));
        if (bad)
        {
            // something went wrong numerically: silence and restart cleanly
            ++nanEvents;
            for (int c = 0; c < nch; ++c) io.clear (c, start, len);
            resetState (true);
        }
    }

    void startEvent (int k)
    {
        auto& a = agent[(size_t) k];
        ++a.evIndex;
        const float r = hash01 (P.seed * 131 + k, a.evIndex, 21);
        a.evLen = juce::jmax (64, (int) (P.grainMs * 0.001f * (float) sr * (0.5f + r)));
        a.evLeft = a.evLen; a.evPos = 0;
        a.evOn = hash01 (P.seed * 131 + k, a.evIndex, 22) < P.density;
        const float margin = std::abs (1.0f - a.pitch) * (float) a.evLen + 64.0f;
        const float window = juce::jmin ((float) histLen - 8192.0f - margin,
                                         juce::jmax (P.timeSpreadMs * 0.001f * (float) sr, (float) a.evLen * 2.0f));
        a.grainStart = margin + hash01 (P.seed * 131 + k, a.evIndex, 23) * juce::jmax (1.0f, window);
        if (P.swarmSource == SrcLive) a.grainStart = 0.0f;
    }

    static void hadamard16 (float* x)
    {
        for (int h = 1; h < 16; h <<= 1)
            for (int i = 0; i < 16; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = x[j], b = x[j + h];
                    x[j] = a + b; x[j + h] = a - b;
                }
    }

    void renderBinaural (int B, int len)
    {
        const float shA = onePole (1500.0f), piA = onePole (6000.0f);
        float* l = outBuf[0].data();
        float* r = outBuf[1].data();
        for (int i = 0; i < len; ++i)
        {
            float ears[2] = { 0.0f, 0.0f };
            for (int v = 0; v < B && v < 64; ++v)
            {
                auto& line = binLine[(size_t) v];
                line[(size_t) binW] = bus[(size_t) v][(size_t) i];
                for (int e = 0; e < 2; ++e)
                {
                    const auto& m = bin[(size_t) v][(size_t) e];
                    float x;
                    if (m.delay > 0.0f)
                    {
                        const float rp = (float) (binW + 256) - m.delay;
                        const int ii = (int) rp;
                        const float f = rp - (float) ii;
                        x = line[(size_t) (ii & 255)] + (line[(size_t) ((ii + 1) & 255)] - line[(size_t) (ii & 255)]) * f;
                    }
                    else x = line[(size_t) binW];
                    auto& st = binLp[(size_t) (v * 2 + e)];
                    st[0] += (x - st[0]) * shA;                 // head shadow: low band / high band
                    float y = st[0] * m.lowGain + (x - st[0]) * m.shadow;
                    st[1] += (y - st[1]) * piA;                 // pinna / elevation tilt above 6 kHz
                    y = st[1] + (y - st[1]) * m.pinna;
                    ears[e] += y;
                }
            }
            binW = (binW + 1) & 255;
            l[i] = ears[0]; r[i] = ears[1];
        }
    }

    void publishMeters (int nch)
    {
        for (int c = 0; c < Spatial::maxChannels; ++c)
        {
            meters[(size_t) c].store (c < nch ? meterPeak[(size_t) c] : 0.0f);
            meterPeak[(size_t) c] = 0.0f;
        }
    }

    //==========================================================================
    double sr = 0.0;
    Params P, Pbase;          // P: the settings with the modulation applied, for this control step

    // ---- modulation state
    std::array<double, kLfos> lfoPhase {}, lfoDrift {};
    std::array<std::array<float, kMaxSources + 1>, kLfos> lfoSmoothed {};
    std::array<std::array<int, kMaxSources + 1>, kLfos> lfoStamp {};
    std::array<std::array<float, kMaxSources + 1>, kLfos> lfoCache {};
    std::array<float, numModGlobal> modGlobal {};
    std::array<std::array<float, numModSrcFields>, kMaxSources> modSrc {};
    bool modOn = false, modPosition = false, wasPlaying = false;
    int modStamp = 0;
    double lastTrTime = -1.0;
public:
    std::array<std::atomic<float>, kLfos> viewLfo {};
    std::array<std::atomic<float>, kModDests> viewModOffset {};    // what the modulation adds now, in the parameter's units
    std::array<std::atomic<float>, kModSlots> viewSlot {};         // each slot's current output (-1..1 x amount)
private:
    std::atomic<const Spatial::Layout*> pendingLayout { nullptr };
    const Spatial::Layout* layout = nullptr;
    std::vector<Spatial::Speaker> bedLayout, revDirs;   // built once in the constructor
    std::shared_ptr<const Spatial::Layout> bed;
    bool switching = false, panicking = false, fadeInPending = true;
    std::atomic<bool> panicRequest { false };
    float globalFade = 0.0f;

    int ctrlPos = 0;
    int64_t tick = 0;
    double clockSec = 0.0, freeTime = 0.0;
    float jumpStep = 1.0f / 480.0f;

    // history of the inputs (16) and of their mix, read by sources, agents, mass and Doppler
    std::array<std::vector<float>, kHistChannels> hist;
    int histLen = 0, histW = 0;
    // peak level of the history per block of kLevBlock samples: the mass skips silences
    std::array<std::vector<float>, kHistChannels> levHist;
    std::array<float, kHistChannels> levAcc {};
    int levLen = 0;
    std::array<bool, kMaxInputs> inputSeen {};

    // paths
    juce::SpinLock pathLock;
    std::array<PathPoint, kMaxPathPoints> pathIn {}, path {};
    int pathInCount = 0, pathCount = 0, pathInVersion = 0, pathVersion = 0;
    PathState group;
    bool groupInit = false;
    float gAz = 0, gEl = 0, gDist = 6;

    // sources
    std::array<Source, kMaxSources> source;
    float nfCoef = 0.026f;
    float roomRef[3] { 0, 3, 0 };

    // room
    std::vector<float> roomLine, preLine;
    int roomLen = 0, roomW = 0, preLen = 0, preW = 0;
    float preDelay = 100.0f;
    std::array<float, 6> reflD0 {}, reflD1 {}, reflAmp0 {}, reflAmp1 {}, reflLp {};
    std::array<std::array<float, Spatial::maxBuses>, 6> reflG {}, reflGPrev {};
    float reflA = 0.5f;
    bool reflInit = false;
    std::array<std::vector<float>, kRevLines> revLine;
    int revLen = 0, revW = 0;
    std::array<float, kRevLines> revDelay {}, revFb {}, revLp {};
    float revA = 0.5f, revAmp0 = 0.0f, revAmp1 = 0.0f;
    bool revActive = false;
    std::array<std::array<float, Spatial::maxBuses>, kRevLines> revGain {};

    // swarm
    std::array<Agent, kMaxAgents> agent;
    juce::SpinLock gestLock;
    std::array<GestureData, kGestureSlots> gestIn {}, gest {};
    std::array<int, kGestureSlots> gestInVersion {}, gestVersion {};
    std::array<std::atomic<bool>, kGestureSlots> liveOn {};
    std::array<std::atomic<float>, kGestureSlots> liveX {}, liveY {}, liveZ {};
    double formClock = 0.0;
    std::atomic<int> pingRequest { -1 };
    std::array<float, kMaxSources> fastLimit {};
    int pingChannel = -1, pingLeft = 0, pingLen = 0;
    uint32_t pingRng = 12345;
    std::array<Group, kMaxSources> grp {};
    int grpCount = 1, assignN = 1;
    std::array<uint8_t, kMaxAgents> agentGrp {};
    std::array<int16_t, kMaxAgents> agentIdx {};
    uint64_t assignKey = 0;
    bool assignChanged = false;
    float centroid[3] { 0, 3, 0 };
    int agentsSeeded = -1;
    std::array<float, 6> stadiumKey {};
    float stadiumRy = 50.0f, stadiumNear = 48.0f;
    bool swarmInit = false, swarmActive = false;
    float attr[3] { 0, 3, 0 }, prevAttr[3] { 0, 3, 0 };
    float fadeCoef = 0.002f;
    std::array<int, kMaxSources * 2> feed {};
    int feedCount = 1;
    std::array<std::array<float, kCtrl>, kBedPoints> bedBus {};
    std::array<std::array<float, Spatial::maxBuses>, kBedPoints> bedGain {};

    // mass
    std::array<MassStream, kMassStreams> mass;
    bool massActive = false, massFading = false;
    std::array<bool, kMassStreams> massPrimed {};
    uint32_t rng = 0x12345678u;

    // binaural head model
    struct EarModel { float delay = 0, shadow = 1, lowGain = 1, pinna = 1; };
    std::array<std::array<EarModel, 2>, 64> bin {};
    std::array<std::array<float, 256>, 64> binLine {};
    std::array<std::array<float, 2>, 128> binLp {};
    int binW = 0;

    // mixing
    std::array<std::array<float, kCtrl>, Spatial::maxBuses> bus {};
    std::array<std::array<float, kCtrl>, Spatial::maxChannels> outBuf {};
    std::array<float, kCtrl> lfeBuf {};
    float lfeZ1 = 0, lfeZ2 = 0;
    std::array<std::vector<float>, Spatial::maxChannels> chanDelay;
    int chanDelayMask = 0, chanW = 0;

    // output safety
    std::array<float, Spatial::maxChannels> dcX {}, dcY {}, meterPeak {};
    std::array<std::array<float, kLookahead>, Spatial::maxChannels> limLine {};
    std::array<float, kLookahead> limPeak {};
    int limW = 0;
    float limGain = 1.0f;
};

} // namespace migr
