// Migrations (Life Pass Filter) — the audio engine.
//
// One lead source (the track's audio) placed or moved along a path, with Doppler, distance,
// air absorption, occlusion and a virtual room; and a swarm of up to 256 agents that copy the
// input (live, or as grains) and fly around the lead like a flock, a crowd or insects.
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
constexpr int   kCtrl          = 32;      // control step, samples
constexpr int   kMaxPathPoints = 16;
constexpr int   kRevLines      = 16;
constexpr int   kBedPoints     = 50;      // internal sphere the swarm is panned onto for Ambisonics
constexpr int   kLookahead     = 64;      // safety limiter look-ahead (reported as latency)
constexpr float kSoundSpeed    = 343.0f;
constexpr float kHistorySec    = 6.0f;
constexpr float kMinDist       = 0.3f;

enum PathMode { PathFree, PathOrbit, PathPassBy, PathFigure8, PathRandomWalk, PathDrawn, numPathModes };
inline juce::StringArray pathModeNames()    { return { "Free", "Orbit", "Pass-by", "Figure 8", "Random walk", "Drawn" }; }
inline juce::StringArray syncNames()        { return { "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }; }
inline float syncBars (int i)               { static const float b[] = { 0.5f, 1, 2, 4, 8, 16 }; return b[juce::jlimit (0, 5, i)]; }
enum SwarmSource { SrcLive, SrcGrains };
inline juce::StringArray swarmSourceNames() { return { "Live input", "Grains from input" }; }

struct Transport
{
    bool playing = false, hasTime = false, hasPpq = false;
    double timeSec = 0.0, ppq = 0.0, bpm = 120.0;
    int numerator = 4, denominator = 4;
};

struct PathPoint { float x = 0, y = 0, z = 0; };

struct Params
{
    // lead source
    float az = 0, el = 0, dist = 3, width = 0, focus = 1, nearField = 0;
    bool  leadOn = true;
    float leadDb = 0;
    // motion
    int   pathMode = PathFree;
    float speed = 5, pathSize = 10, smoothingMs = 60;
    bool  reverse = false, sync = false;
    int   syncIndex = 1;
    bool  loopDrawn = true;
    // distance & Doppler
    bool  doppler = true, airAbs = true;
    float dopplerAmount = 1, distLaw = 1, occlusion = 0;
    // room
    float roomSize = 12, roomDecay = 1.2f, roomDamp = 0.4f, reflDb = -12, revDb = -20;
    // swarm
    bool  swarmOn = false;
    int   agents = 48;
    float spread = 8, swarmSpeed = 4, cohesion = 0.5f, separation = 0.4f, alignment = 0.6f, wander = 0.3f,
          attract = 0.5f, height = 0.3f;
    float pitchJitter = 20, timeSpreadMs = 200, levelSpreadDb = 6, density = 1, grainMs = 180;
    int   swarmSource = SrcLive, seed = 1;
    bool  agentDoppler = true;
    float swarmDb = 0;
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
        for (auto& v : viewAgentOn) v.store (false);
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

    void panic() { panicRequest.store (true); }

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        sr = sampleRate;
        histLen = juce::nextPowerOfTwo ((int) (kHistorySec * sr) + 4096);
        hist[0].assign ((size_t) histLen, 0.0f);
        hist[1].assign ((size_t) histLen, 0.0f);
        roomLen = juce::nextPowerOfTwo ((int) (0.6 * sr) + 64);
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
        const int nch = io.getNumChannels(), n = io.getNumSamples();
        if (sr <= 0.0 || histLen == 0) { io.clear(); return; }

        // pick up a new layout: fade out, switch, fade in
        if (auto* pl = pendingLayout.load(); pl != nullptr && pl != layout)
        {
            if (layout == nullptr) { layout = pl; setupLayout(); }
            else switching = true;
        }
        if (panicRequest.exchange (false)) panicking = true;

        const int outCh = layout != nullptr ? layout->outChannels : 0;
        viewOutChannels.store (outCh);
        viewHostChannels.store (nch);
        const bool mismatch = outCh > nch;
        viewMismatch.store (mismatch);

        const float* in[2] = { numIn > 0 ? io.getReadPointer (0) : nullptr,
                               numIn > 1 ? io.getReadPointer (1) : (numIn > 0 ? io.getReadPointer (0) : nullptr) };
        inputStereo = numIn > 1;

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

    //--------------------------------------------------------------------------
    // Display state (written by the audio thread, read by the editor)
    std::atomic<float> viewX { 0 }, viewY { 3 }, viewZ { 0 }, viewSpeed { 0 }, viewPitch { 1 };
    std::atomic<float> viewAX { 0 }, viewAY { 3 }, viewAZ { 0 };     // swarm centre
    std::array<std::array<std::atomic<float>, 3>, kMaxAgents> viewAgent;
    std::array<std::atomic<bool>, kMaxAgents> viewAgentOn;
    std::array<std::atomic<float>, Spatial::maxChannels> meters;
    std::atomic<int>   viewOutChannels { 2 }, viewHostChannels { 2 }, viewActiveAgents { 0 };
    std::atomic<bool>  viewMismatch { false };
    std::atomic<int>   nanEvents { 0 };
    std::atomic<float> viewLimiterDb { 0 };

private:
    //==========================================================================
    struct Agent
    {
        float pos[3] {}, vel[3] {};
        float level = 1, pitch = 1, timeOffset = 0;   // pitch ratio, offset in samples
        int   channel = 0, hint = -1;
        bool  active = false;
        float fade = 0, fadeTarget = 0;
        // per control step: previous and current targets (interpolated per sample)
        float d0 = 0, d1 = 0, g0 = 0, g1 = 0, a0 = 1, a1 = 1;
        Spatial::SparseGains s0, s1;
        float lp = 0;
        float sawPhase = 0;
        // events (density / grains)
        int   evLeft = 0, evLen = 1, evIndex = 0;
        bool  evOn = true;
        float grainStart = 0;   // grains: read offset at event start (samples)
        int   evPos = 0;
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
        leadLp[0] = leadLp[1] = leadNf[0] = leadNf[1] = 0.0f;
        reflLp.fill (0.0f);
        limPeak.fill (0.0f);
        limGain = 1.0f;
        for (auto& a : agent) { a = Agent(); }
        agentsSeeded = -1;
        ctrlPos = 0;
        histW = roomW = preW = revW = binW = limW = chanW = 0;
        leadInit = false;
        globalFade = withFadeIn && P.fadeIn ? 0.0f : 1.0f;
        if (! withFadeIn) globalFade = 1.0f;
        fadeInPending = withFadeIn;
        pathU = 0.0;
        tick = 0;
        swarmInit = false; reflInit = false; revActive = false;
        revDelay.fill (0.0f);
        leadJumping = false; leadSnapPending = false; leadJumpFade = 1.0f; leadSnap = true;
        nfCoef = onePole (200.0f);
        for (auto& g : leadG) for (auto& v : g) v = 0.0f;
    }

    // Static matrices that depend on the layout only.
    void setupLayout()
    {
        const auto& L = *layout;
        const int B = L.buses;
        // reverb: 16 lines spread over the sphere, slightly blurred
        for (int i = 0; i < kRevLines; ++i)
        {
            float g[Spatial::maxBuses] {};
            L.gains (revDirs[(size_t) i].az + 11.0f, revDirs[(size_t) i].el, 0.7f, g);
            for (int b = 0; b < Spatial::maxBuses; ++b) revGain[(size_t) i][(size_t) b] = b < B ? g[b] : 0.0f;
        }
        // swarm bed -> buses (Ambisonics only)
        if (L.kind == Spatial::Kind::ambisonics)
            for (int i = 0; i < kBedPoints; ++i)
            {
                float g[Spatial::maxBuses] {};
                L.gains (bedLayout[(size_t) i].az, bedLayout[(size_t) i].el, 1.0f, g);
                for (int b = 0; b < Spatial::maxBuses; ++b) bedGain[(size_t) i][(size_t) b] = b < B ? g[b] : 0.0f;
            }
        // binaural head model for the virtual speakers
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
        // gains of the lead and reflections start from silence
        for (auto& g : leadG) for (auto& v : g) v = 0.0f;
        for (auto& g : reflG) for (auto& v : g) v = 0.0f;
        for (auto& a : agent) { a.s0.n = a.s1.n = 0; a.hint = -1; }
        for (auto& c : chanDelay) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& b : binLine) b.fill (0.0f);
    }

    //==========================================================================
    // Path
    static float frac (float x) { return x - std::floor (x); }

public:
    // Where a path puts the lead at t (0..1). Also used by the editor to draw the path.
    static void pathPosition (const Params& P, const PathPoint* path, int pathCount, int mode, double t, float out[3])
    {
        const float tau = juce::MathConstants<float>::twoPi;
        const float u = (float) t;
        float cx, cy, cz;
        Spatial::toXYZ (P.az, P.el, P.dist, cx, cy, cz);
        switch (mode)
        {
            case PathOrbit:
            {
                const float a = P.az + 360.0f * u;
                Spatial::toXYZ (a, P.el, P.dist, out[0], out[1], out[2]);
                return;
            }
            case PathPassBy:
            {
                const float ar = P.az * 0.0174533f;
                const float tx = std::cos (ar), ty = -std::sin (ar);   // perpendicular to the closest-point direction
                const float s = (u * 2.0f - 1.0f) * P.pathSize;
                out[0] = cx + tx * s; out[1] = cy + ty * s; out[2] = cz;
                return;
            }
            case PathFigure8:
            {
                const float a = tau * u, S = P.pathSize * 0.5f;
                const float ar = P.az * 0.0174533f;
                const float lx = S * std::sin (a), ly = S * std::sin (a) * std::cos (a);
                out[0] = cx + lx * std::cos (ar) + ly * std::sin (ar);
                out[1] = cy - lx * std::sin (ar) + ly * std::cos (ar);
                out[2] = cz;
                return;
            }
            case PathRandomWalk:
            {
                // seeded sum of sines with whole numbers of turns: smooth and it loops
                const float S = P.pathSize * 0.5f;
                const float ph = (float) P.seed * 1.618f;
                out[0] = cx + S * (0.6f * std::sin (tau * u * 2 + ph) + 0.4f * std::sin (tau * u * 5 + ph * 2.1f));
                out[1] = cy + S * (0.6f * std::sin (tau * u * 3 + ph * 0.7f) + 0.4f * std::cos (tau * u * 4 + ph * 1.3f));
                out[2] = cz + S * 0.3f * std::sin (tau * u * 2 + ph * 3.1f);
                return;
            }
            case PathDrawn:
            {
                const int c = pathCount;
                if (c < 2) { out[0] = cx; out[1] = cy; out[2] = cz; return; }
                // closed (loop) or open (ping-pong) Catmull-Rom through the points
                const bool closed = P.loopDrawn;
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

private:
    void pathPoint (int mode, double t, float out[3]) const { pathPosition (P, path.data(), pathCount, mode, t, out); }

    // Arc-length table so that every path moves at the set speed in m/s.
    void updatePathTable()
    {
        const float key[] = { (float) P.pathMode, P.az, P.el, P.dist, P.pathSize, (float) P.seed, (float) pathVersion, P.loopDrawn ? 1.0f : 0.0f };
        bool same = true;
        for (int i = 0; i < 8; ++i) if (key[i] != pathKey[(size_t) i]) same = false;
        if (same) return;
        for (int i = 0; i < 8; ++i) pathKey[(size_t) i] = key[i];
        float prev[3];
        pathPoint (P.pathMode, 0.0, prev);
        arc[0] = 0.0f;
        for (int i = 1; i <= kArc; ++i)
        {
            float q[3];
            pathPoint (P.pathMode, (double) i / kArc, q);
            arc[(size_t) i] = arc[(size_t) i - 1] + std::sqrt ((q[0] - prev[0]) * (q[0] - prev[0]) + (q[1] - prev[1]) * (q[1] - prev[1]) + (q[2] - prev[2]) * (q[2] - prev[2]));
            prev[0] = q[0]; prev[1] = q[1]; prev[2] = q[2];
        }
        pathLength = juce::jmax (0.01f, arc[kArc]);
    }

    double arcToParam (double s) const      // s = fraction of the length
    {
        const float target = (float) s * pathLength;
        int lo = 0, hi = kArc;
        while (hi - lo > 1) { const int mid = (lo + hi) / 2; if (arc[(size_t) mid] < target) lo = mid; else hi = mid; }
        const float seg = arc[(size_t) hi] - arc[(size_t) lo];
        const float f = seg > 1e-6f ? (target - arc[(size_t) lo]) / seg : 0.0f;
        return ((double) lo + f) / kArc;
    }

    //==========================================================================
    void control (const Transport& tr, double offsetSec)   // offsetSec: where this step starts in the block
    {
        const float dt = (float) kCtrl / (float) sr;
        ++tick;

        // drawn path from the message thread
        {
            const juce::SpinLock::ScopedTryLockType sl (pathLock);
            if (sl.isLocked() && pathInVersion != pathVersion)
            {
                path = pathIn; pathCount = pathInCount; pathVersion = pathInVersion;
            }
        }

        // ---- lead position ------------------------------------------------
        float target[3];
        if (P.pathMode == PathFree)
        {
            // smooth azimuth (shortest way), elevation and distance separately
            const float a = 1.0f - std::exp (-dt / juce::jmax (0.001f, P.smoothingMs * 0.001f));
            if (! leadInit) { sAz = P.az; sEl = P.el; sDist = P.dist; }
            float dAz = P.az - sAz;
            dAz -= 360.0f * std::round (dAz / 360.0f);
            sAz += dAz * a; sEl += (P.el - sEl) * a; sDist += (P.dist - sDist) * a;
            Spatial::toXYZ (sAz, sEl, sDist, target[0], target[1], target[2]);
        }
        else
        {
            updatePathTable();
            double s;
            if (P.sync && tr.playing && tr.hasPpq)
            {
                const double beats = syncBars (P.syncIndex) * 4.0 * tr.numerator / juce::jmax (1, tr.denominator);
                s = std::fmod ((tr.ppq + offsetSec * tr.bpm / 60.0) / beats, 1.0);
            }
            else if (tr.playing && tr.hasTime)
                s = std::fmod ((tr.timeSec + offsetSec) * P.speed / pathLength, 1.0);
            else
                s = std::fmod (pathU + P.speed * dt / pathLength, 1.0);
            if (s < 0.0) s += 1.0;
            pathU = s;
            const double u = arcToParam (P.reverse ? 1.0 - s : s);
            pathPoint (P.pathMode, u, target);
            // light smoothing so parameter moves do not jump
            const float a = 1.0f - std::exp (-dt / juce::jmax (0.002f, P.smoothingMs * 0.0002f));
            if (leadInit) for (int k = 0; k < 3; ++k) target[k] = lead[k] + (target[k] - lead[k]) * a;
            sAz = P.az; sEl = P.el; sDist = P.dist;
        }
        // keep out of the head
        {
            float az, el, d;
            Spatial::toDirection (target[0], target[1], target[2], az, el, d);
            if (d < kMinDist) Spatial::toXYZ (az, el, kMinDist, target[0], target[1], target[2]);
        }
        float vel = 0.0f;
        if (leadInit && ! leadJumping && ! leadSnapPending)
        {
            const float dx = target[0] - lead[0], dy = target[1] - lead[1], dz = target[2] - lead[2];
            vel = std::sqrt (dx * dx + dy * dy + dz * dz) / dt;
            // a teleport (transport jump, path change): fade out, move, fade in, no Doppler sweep
            if (vel > 200.0f) { leadJumping = true; vel = 0.0f; }
        }
        if (! leadJumping)          // while fading out, the lead stays where it was
        {
            if (! leadInit || leadSnapPending) leadSnap = true;
            leadSnapPending = false;
            for (int k = 0; k < 3; ++k) lead[k] = target[k];
            leadInit = true;
        }
        float az, el, dist;
        Spatial::toDirection (lead[0], lead[1], lead[2], az, el, dist);
        dist = juce::jmax (kMinDist, dist);

        // ---- lead audio targets ------------------------------------------
        const float dop = (P.doppler ? P.dopplerAmount : 0.0f) * dist / kSoundSpeed * (float) sr;
        leadD0 = leadSnap ? dop : leadD1;
        leadD1 = slewDelay (leadD0, dop);
        const float distGain = std::pow (1.0f / juce::jmax (1.0f, dist), P.distLaw);
        const float occGain = juce::Decibels::decibelsToGain (-12.0f * P.occlusion);
        leadGain0 = leadSnap ? 0.0f : leadGain1;
        leadGain1 = (P.leadOn || ! P.swarmOn ? 1.0f : 0.0f) * distGain * occGain * juce::Decibels::decibelsToGain (P.leadDb);
        float fc = 20000.0f;
        if (P.airAbs) fc = 20000.0f / (1.0f + dist / 25.0f);
        fc = juce::jmin (fc, 20000.0f * std::pow (0.025f, P.occlusion));
        leadA0 = leadSnap ? onePole (fc) : leadA1;
        leadA1 = onePole (fc);
        nfAmount = (juce::Decibels::decibelsToGain (9.0f * P.nearField) - 1.0f) * juce::jlimit (0.0f, 1.0f, 1.0f - (dist - kMinDist) / 0.7f);
        if (leadSnap) { leadLp[0] = leadLp[1] = leadNf[0] = leadNf[1] = 0.0f; }
        leadSnap = false;

        const float fEff = P.focus * juce::jlimit (0.0f, 1.0f, (dist - kMinDist) / 0.9f + 0.15f);
        const bool snapGains = leadGain0 <= 0.0f;
        leadGPrev = leadG;
        if (layout != nullptr)
        {
            if (inputStereo)
            {
                leadGains (az - P.width * 0.5f, el, fEff, 0.0f, leadG[0].data());
                leadGains (az + P.width * 0.5f, el, fEff, 0.0f, leadG[1].data());
            }
            else
            {
                leadGains (az, el, fEff, P.width, leadG[0].data());
                leadG[1] = leadG[0];
            }
            if (snapGains) leadGPrev = leadG;    // coming from silence: no pan sweep
        }

        // view
        viewX.store (lead[0]); viewY.store (lead[1]); viewZ.store (lead[2]);
        viewSpeed.store (vel);
        viewPitch.store (1.0f - (leadD1 - leadD0) / (float) kCtrl);

        // ---- room ---------------------------------------------------------
        controlRoom();

        // ---- swarm --------------------------------------------------------
        controlSwarm (dt);
        prevAttr[0] = attr[0]; prevAttr[1] = attr[1]; prevAttr[2] = attr[2];
    }

    float onePole (float fc) const { return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (fc, 0.45f * (float) sr) / (float) sr); }

    // Doppler delay may change by at most 0.75 sample per sample (pitch 0.25x to 4x)
    float slewDelay (float from, float to) const
    {
        const float maxUp = 0.75f * kCtrl, maxDown = 3.0f * kCtrl;
        return juce::jlimit (from - maxDown, from + maxUp, to);
    }

    void leadGains (float az, float el, float focus, float width, float* g)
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
        // shoe-box room around the listener (ears 1.6 m above the floor)
        const float W = P.roomSize, D = P.roomSize * 1.25f, H = juce::jlimit (2.5f, 20.0f, P.roomSize * 0.4f);
        const float floorZ = -1.6f, ceilZ = H - 1.6f;
        const float* ref = (P.swarmOn && ! P.leadOn) ? attr : lead;
        float s[3] = { juce::jlimit (-W * 0.47f, W * 0.47f, ref[0]), juce::jlimit (-D * 0.47f, D * 0.47f, ref[1]),
                       juce::jlimit (floorZ + 0.1f, ceilZ - 0.1f, ref[2]) };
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
            const float target = (juce::jmax (0.0f, d - direct) / kSoundSpeed + 0.0005f) * (float) sr;
            reflD1[(size_t) r] = reflInit ? slewDelay (reflD0[(size_t) r], target) : target;
            if (! reflInit) reflD0[(size_t) r] = target;
            reflAmp0[(size_t) r] = reflAmp1[(size_t) r];
            reflAmp1[(size_t) r] = lvl * absorb * std::pow (direct / d, juce::jmax (0.5f, P.distLaw));
            reflGPrev[(size_t) r] = reflG[(size_t) r];
            if (layout != nullptr) layout->gains (az, el, 0.85f, reflG[(size_t) r].data());
        }
        reflInit = true;
        reflA = onePole (9000.0f - 7000.0f * P.roomDamp);

        // reverb: delays follow the room size (smoothly), decay sets the feedback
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
    static float hash01 (int a, int b, int c)
    {
        uint32_t h = (uint32_t) a * 0x9E3779B1u ^ ((uint32_t) b * 0x85EBCA77u) ^ ((uint32_t) c * 0xC2B2AE3Du);
        h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
        return (float) (h & 0xFFFFFF) / 16777216.0f;
    }

    void seedAgent (int k)
    {
        auto& a = agent[(size_t) k];
        const int sd = P.seed;
        // a point in a ball around the swarm centre, flattened by Height
        float r = P.spread * std::cbrt (hash01 (sd, k, 1));
        float th = juce::MathConstants<float>::twoPi * hash01 (sd, k, 2), ph = std::acos (2.0f * hash01 (sd, k, 3) - 1.0f);
        a.pos[0] = attr[0] + r * std::sin (ph) * std::cos (th);
        a.pos[1] = attr[1] + r * std::sin (ph) * std::sin (th);
        a.pos[2] = attr[2] + r * std::cos (ph) * juce::jmax (0.05f, P.height);
        const float vth = juce::MathConstants<float>::twoPi * hash01 (sd, k, 4);
        a.vel[0] = std::cos (vth) * P.swarmSpeed; a.vel[1] = std::sin (vth) * P.swarmSpeed; a.vel[2] = 0.0f;
        a.channel = k & 1;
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
        a.pitch = std::pow (2.0f, (hash01 (sd, k, 6) * 2.0f - 1.0f) * P.pitchJitter / 1200.0f);
        a.timeOffset = hash01 (sd, k, 7) * P.timeSpreadMs * 0.001f * (float) sr;
        a.level = juce::Decibels::decibelsToGain (-P.levelSpreadDb * hash01 (sd, k, 8));
    }

    void controlSwarm (float dt)
    {
        // the swarm centre follows the lead's path
        if (! swarmInit) { attr[0] = lead[0]; attr[1] = lead[1]; attr[2] = lead[2]; prevAttr[0] = attr[0]; prevAttr[1] = attr[1]; prevAttr[2] = attr[2]; swarmInit = true; }
        attr[0] = lead[0]; attr[1] = lead[1]; attr[2] = lead[2];
        viewAX.store (attr[0]); viewAY.store (attr[1]); viewAZ.store (attr[2]);

        const int want = P.swarmOn ? juce::jlimit (0, kMaxAgents, juce::jmin (P.agents, P.agentLimit)) : 0;
        if (agentsSeeded != P.seed) { for (int k = 0; k < kMaxAgents; ++k) seedAgent (k); agentsSeeded = P.seed; }

        int active = 0;
        const float speed = juce::jmax (0.0f, P.swarmSpeed);
        const int N = juce::jmax (1, want);
        const float sepR = juce::jmax (0.3f, P.spread * 1.2f / std::cbrt ((float) N));
        const float t = (float) tick * dt;
        const float drag[3] = { attr[0] - prevAttr[0], attr[1] - prevAttr[1], attr[2] - prevAttr[2] };
        const float normGain = juce::Decibels::decibelsToGain (P.swarmDb) / std::sqrt ((float) N * juce::jlimit (0.05f, 1.0f, P.density) * 0.5f + 0.5f);

        for (int k = 0; k < kMaxAgents; ++k)
        {
            auto& a = agent[(size_t) k];
            const bool on = k < want;
            if (on && ! a.active && a.fade <= 0.0f) { seedAgent (k); a.active = true; }
            a.fadeTarget = on ? 1.0f : 0.0f;
            if (! on && a.fade <= 0.0f) { a.active = false; viewAgentOn[(size_t) k].store (false); continue; }
            ++active;
            agentVoice (k);

            // ---- flocking (a few neighbours per step, rotating: cheap and deterministic)
            float coh[3] {}, sep[3] {}, ali[3] {};
            int nn = 0;
            if (N > 1)
            {
                for (int m = 0; m < 10; ++m)
                {
                    const int j = (k + 1 + ((m * 37 + (int) tick * 7) % (N - 1))) % N;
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
                des[c] += P.attract * (attr[c] - a.pos[c]) * inv * speed;
            }
            // wander: smooth, seeded
            const float w1 = 0.13f + 0.21f * hash01 (P.seed, k, 9), w2 = 0.11f + 0.19f * hash01 (P.seed, k, 10);
            des[0] += P.wander * speed * std::sin (t * w1 * 6.28f + 7.0f * hash01 (P.seed, k, 11)) * 1.5f;
            des[1] += P.wander * speed * std::cos (t * w2 * 6.28f + 7.0f * hash01 (P.seed, k, 12)) * 1.5f;
            des[2] += P.wander * speed * P.height * std::sin (t * (w1 + w2) * 3.14f + 7.0f * hash01 (P.seed, k, 13));
            // stay within Spread of the centre, and within Height of its level
            float off[3] = { a.pos[0] - attr[0], a.pos[1] - attr[1], a.pos[2] - attr[2] };
            const float od = std::sqrt (off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
            if (od > P.spread)
                for (int c = 0; c < 3; ++c) des[c] -= off[c] / od * (od - P.spread) * inv * (speed + 1.0f) * 3.0f;
            des[2] -= off[2] * (1.0f - P.height) * 3.0f;

            const float steer = juce::jmin (1.0f, 2.5f * dt);
            for (int c = 0; c < 3; ++c) a.vel[c] += (des[c] - a.vel[c]) * steer;
            const float vmag = std::sqrt (a.vel[0] * a.vel[0] + a.vel[1] * a.vel[1] + a.vel[2] * a.vel[2]);
            const float vmax = speed * 1.6f + 0.2f;
            if (vmag > vmax) for (int c = 0; c < 3; ++c) a.vel[c] *= vmax / vmag;
            // move, and follow the centre as it travels (a teleport moves the whole swarm)
            for (int c = 0; c < 3; ++c) a.pos[c] += a.vel[c] * dt + drag[c];
            if (! std::isfinite (a.pos[0] + a.pos[1] + a.pos[2] + a.vel[0] + a.vel[1] + a.vel[2])) seedAgent (k);

            // ---- audio targets
            float az, el, d;
            Spatial::toDirection (a.pos[0], a.pos[1], a.pos[2], az, el, d);
            d = juce::jmax (kMinDist, d);
            const float dop = (P.doppler && P.agentDoppler ? P.dopplerAmount : 0.0f) * d / kSoundSpeed * (float) sr;
            const bool first = a.d1 < 0.0f;
            a.d0 = first ? dop : a.d1;
            a.d1 = first ? dop : slewDelay (a.d0, dop);
            a.g0 = first ? 0.0f : a.g1;
            a.g1 = std::pow (1.0f / juce::jmax (1.0f, d), P.distLaw) * a.level * normGain;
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
            }
        }
        viewActiveAgents.store (active);
        swarmActive = active > 0;
    }

    //==========================================================================
    float readHist (int ch, float delay) const     // cubic (Hermite) read, delay in samples behind the write head
    {
        const float rp = (float) histW - delay;
        const int i = (int) std::floor (rp);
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

        for (int b = 0; b < B; ++b) std::fill (bus[(size_t) b].begin(), bus[(size_t) b].begin() + len, 0.0f);
        if (swarmActive && ambi) for (auto& bb : bedBus) std::fill (bb.begin(), bb.begin() + len, 0.0f);

        for (int i = 0; i < len; ++i)
        {
            // ---- input into the history (sanitised: no NaN, no absurd levels)
            for (int c = 0; c < 2; ++c)
            {
                float x = in[c] != nullptr ? in[c][start + i] : 0.0f;
                if (! std::isfinite (x)) x = 0.0f;
                hist[(size_t) c][(size_t) histW] = juce::jlimit (-16.0f, 16.0f, x);
            }
            const float a = (float) (ctrlPos + i + 1) / (float) kCtrl;     // position inside the control step
            float roomSend = 0.0f, lfeSum = 0.0f;

            // ---- lead source
            const float dly = juce::jlimit (3.0f, maxDelay, leadD0 + (leadD1 - leadD0) * a);
            const float g = (leadGain0 + (leadGain1 - leadGain0) * a) * leadJumpFade;
            if (g > 0.0f || leadGain0 > 0.0f)
            {
                const float coef = leadA0 + (leadA1 - leadA0) * a;
                float xs[2];
                for (int s = 0; s < 2; ++s)
                {
                    float x = readHist (s, dly);
                    leadLp[s] += (x - leadLp[s]) * coef;               // air absorption / occlusion
                    x = leadLp[s];
                    leadNf[s] += (x - leadNf[s]) * nfCoef;            // near-field low boost
                    xs[s] = (x + nfAmount * leadNf[s]) * g;
                }
                if (! inputStereo) xs[1] = xs[0];
                const float* g0L = leadGPrev[0].data(); const float* g1L = leadG[0].data();
                const float* g0R = leadGPrev[1].data(); const float* g1R = leadG[1].data();
                if (inputStereo)
                    for (int b = 0; b < B; ++b)
                        bus[(size_t) b][(size_t) i] += xs[0] * (g0L[b] + (g1L[b] - g0L[b]) * a) + xs[1] * (g0R[b] + (g1R[b] - g0R[b]) * a);
                else
                    for (int b = 0; b < B; ++b)
                        bus[(size_t) b][(size_t) i] += xs[0] * (g0L[b] + (g1L[b] - g0L[b]) * a);
                const float mono = inputStereo ? 0.5f * (xs[0] + xs[1]) : xs[0];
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
                        const float ph = (float) ag.evPos / (float) ag.evLen;
                        env = std::sin (juce::MathConstants<float>::pi * juce::jlimit (0.0f, 1.0f, ph));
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
        if (swarmActive && ambi)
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
            // fades: layout switch, panic, start-up, lead teleport
            if (switching || panicking) globalFade = juce::jmax (0.0f, globalFade - quick);
            else if (globalFade < 1.0f) globalFade = juce::jmin (1.0f, globalFade + (fadeInPending ? fadeStep : quick));
            if (globalFade <= 0.0f)
            {
                if (switching) { layout = pendingLayout.load(); switching = false; setupLayout(); }
                if (panicking) { panicking = false; resetState (true); }
            }
            if (globalFade >= 1.0f) fadeInPending = false;
            if (leadJumping)
            {
                leadJumpFade = juce::jmax (0.0f, leadJumpFade - quick * 2.0f);
                if (leadJumpFade <= 0.0f) { leadJumping = false; leadSnapPending = true; }
            }
            else leadJumpFade = juce::jmin (1.0f, leadJumpFade + quick * 2.0f);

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
                    meterPeak[(size_t) c] = juce::jmax (meterPeak[(size_t) c], std::abs (v));
                }
                io.setSample (c, start + i, v);
            }
            limW = rd;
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
        // grains read from somewhere in the recent input; the margin lets the pitch move the read point
        const float margin = std::abs (1.0f - a.pitch) * (float) a.evLen + 64.0f;
        const float window = juce::jmax (P.timeSpreadMs * 0.001f * (float) sr, (float) a.evLen * 2.0f);
        a.grainStart = margin + hash01 (P.seed * 131 + k, a.evIndex, 23) * window;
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
                        const float rp = (float) binW - m.delay;
                        const int ii = (int) std::floor (rp);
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
    Params P;
    std::atomic<const Spatial::Layout*> pendingLayout { nullptr };
    const Spatial::Layout* layout = nullptr;
    std::vector<Spatial::Speaker> bedLayout, revDirs;   // built once in the constructor
    std::shared_ptr<const Spatial::Layout> bed;
    bool switching = false, panicking = false, fadeInPending = true;
    std::atomic<bool> panicRequest { false };
    float globalFade = 0.0f;
    bool inputStereo = false;

    int ctrlPos = 0;
    int64_t tick = 0;

    // history of the input (2 channels), read by the lead, the agents and their Doppler
    std::array<std::vector<float>, 2> hist;
    int histLen = 0, histW = 0;

    // path
    juce::SpinLock pathLock;
    std::array<PathPoint, kMaxPathPoints> pathIn {}, path {};
    int pathInCount = 0, pathCount = 0, pathInVersion = 0, pathVersion = 0;
    static constexpr int kArc = 256;
    std::array<float, kArc + 1> arc {};
    std::array<float, 8> pathKey { { -1, 0, 0, 0, 0, 0, 0, 0 } };
    float pathLength = 1.0f;
    double pathU = 0.0;

    // lead
    float lead[3] { 0, 3, 0 };
    bool leadInit = false, leadSnap = true, leadJumping = false, leadSnapPending = false;
    float leadJumpFade = 1.0f;
    float sAz = 0, sEl = 0, sDist = 3;
    float leadD0 = 0, leadD1 = 0, leadGain0 = 0, leadGain1 = 0, leadA0 = 1, leadA1 = 1;
    float leadLp[2] {}, leadNf[2] {};
    float nfAmount = 0.0f, nfCoef = 0.026f;
    std::array<std::array<float, Spatial::maxBuses>, 2> leadG {}, leadGPrev {};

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
    int agentsSeeded = -1;
    bool swarmInit = false, swarmActive = false;
    float attr[3] { 0, 3, 0 }, prevAttr[3] { 0, 3, 0 };
    float fadeCoef = 0.002f;
    std::array<std::array<float, kCtrl>, kBedPoints> bedBus {};
    std::array<std::array<float, Spatial::maxBuses>, kBedPoints> bedGain {};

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
