// Offline test: checks the output formats, then runs the engine on synthetic signals and
// checks Doppler, binaural cues, the safety stage, determinism and CPU cost.
// Writes a few WAVs to listen to.
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine.h"
#include <functional>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

static juce::AudioBuffer<float> sine (double sr, double secs, float freq, float amp = 0.5f)
{
    juce::AudioBuffer<float> b (2, (int) (sr * secs));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float s = amp * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / sr);
        b.setSample (0, i, s); b.setSample (1, i, s);
    }
    return b;
}

static juce::AudioBuffer<float> chirps (double sr, double secs)
{
    juce::AudioBuffer<float> b (2, (int) (sr * secs));
    juce::Random rnd (7);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr;
        const double ph = std::fmod (t, 0.25);
        const float env = ph < 0.08 ? (float) std::sin (juce::MathConstants<double>::pi * ph / 0.08) : 0.0f;
        const float s = 0.4f * env * (float) std::sin (juce::MathConstants<double>::twoPi * (2500.0 + 8000.0 * ph) * t);
        b.setSample (0, i, s + 0.02f * (rnd.nextFloat() - 0.5f));
        b.setSample (1, i, s * 0.9f);
    }
    return b;
}

// Source 1 on inputs 1-2, placed on its own (outside the formation).
static void single (migr::Params& p, float az, float dist, int mode = migr::PathFree, float speed = 0.0f)
{
    auto& s = p.src[0];
    s.input = migr::kMaxInputs + 1; s.follow = false; s.az = az; s.dist = dist; s.pathMode = mode; s.speed = speed;
}

struct Run { juce::AudioBuffer<float> out; double seconds = 0.0; };

static Run render (const migr::Params& p, const Spatial::Layout* layout, const juce::AudioBuffer<float>& src,
                   double sr, int channels, int block = 256, bool playing = true,
                   const std::vector<migr::PathPoint>* path = nullptr,
                   std::function<void (const migr::Engine&, double)> probe = {},
                   std::function<void (migr::Engine&)> setup = {})
{
    juce::ScopedNoDenormals noDenormals;   // as in the plugin
    auto ep = std::make_unique<migr::Engine>();
    auto& e = *ep;
    e.setLayout (layout);
    if (path != nullptr) e.setPath (*path);
    e.prepare (sr, block);
    if (setup) setup (e);
    const int total = src.getNumSamples();
    Run r;
    r.out.setSize (channels, total);
    r.out.clear();
    const int ins = src.getNumChannels();
    juce::AudioBuffer<float> io (juce::jmax (ins, channels), block);
    migr::Transport tr; tr.playing = playing; tr.hasTime = true; tr.hasPpq = true; tr.bpm = 120.0;
    const auto t0 = juce::Time::getHighResolutionTicks();
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        io.setSize (juce::jmax (ins, channels), n, false, false, true);
        io.clear();
        for (int c = 0; c < ins; ++c) io.copyFrom (c, 0, src, c, pos, n);
        tr.timeSec = pos / sr;
        tr.ppq = tr.timeSec * 2.0;
        e.process (io, ins, tr, p);
        for (int c = 0; c < channels; ++c) r.out.copyFrom (c, pos, io, c, 0, n);
        if (probe) probe (e, (pos + n) / sr);
    }
    r.seconds = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    return r;
}

static void write (const juce::AudioBuffer<float>& b, double sr, const juce::String& name)
{
    auto f = juce::File::getCurrentWorkingDirectory().getChildFile (name);
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr,
                                                                    (unsigned) b.getNumChannels(), 24, {}, 0));
    if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static float peak (const juce::AudioBuffer<float>& b)
{
    float m = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c) m = juce::jmax (m, b.getMagnitude (c, 0, b.getNumSamples()));
    return m;
}

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static float rms (const juce::AudioBuffer<float>& b, int ch, int start, int len)
{
    return b.getRMSLevel (ch, start, juce::jmin (len, b.getNumSamples() - start));
}

// frequency by counting rising zero crossings
static float freqOf (const juce::AudioBuffer<float>& b, int ch, int start, int len, double sr)
{
    int crossings = 0, first = -1, last = -1;
    for (int i = start + 1; i < start + len; ++i)
        if (b.getSample (ch, i - 1) <= 0.0f && b.getSample (ch, i) > 0.0f)
        {
            if (first < 0) first = i;
            last = i; ++crossings;
        }
    if (crossings < 2) return 0.0f;
    return (float) ((crossings - 1) * sr / (last - first));
}

int main (int argc, char** argv)
{
    const double sr = 48000.0;
    if (argc > 1 && juce::String (argv[1]) == "--bench")
    {
        // rough CPU breakdown, binaural, 96 agents
        auto L = Spatial::build (1, false);
        auto src = chirps (sr, 4.0);
        auto bench = [&] (const char* what, std::function<void (migr::Params&)> f)
        {
            migr::Params p; p.swarmOn = true; p.agents = 96; p.formAroundYou = false; p.pathMode = migr::PathOrbit; p.speed = 6; p.dist = 8;
            single (p, 0.0f, 8.0f);
            f (p);
            auto r = render (p, L.get(), src, sr, 2);
            std::printf ("%-40s %5.1f %%\n", what, r.seconds / 4.0 * 100.0);
        };
        bench ("all", [] (migr::Params&) {});
        bench ("no room", [] (migr::Params& p) { p.reflDb = -60; p.revDb = -60; });
        bench ("no pitch jitter", [] (migr::Params& p) { p.pitchJitter = 0; });
        bench ("no swarm", [] (migr::Params& p) { p.swarmOn = false; });
        bench ("no swarm, no room", [] (migr::Params& p) { p.swarmOn = false; p.reflDb = -60; p.revDb = -60; });
        return 0;
    }
    if (argc > 1 && juce::String (argv[1]) == "--stands")
    {
        auto src = chirps (sr, 5.0);
        for (int fmt : { 1, 15, 20 })
        {
            auto L = Spatial::build (fmt, false);
            for (int ag : { 48, 256 })
                for (float mass : { 0.0f, 0.7f })
                {
                    float lv[2];
                    for (int lp = 0; lp < 2; ++lp)
                    {
                        migr::Params p;
                        p.src[0].input = migr::kMaxInputs + 1;
                        p.swarmOn = true; p.swarmLayout = migr::LayoutStadium; p.agents = ag; p.mass = mass;
                        p.swarmSource = migr::SrcGrains; p.pitchJitter = 300.0f; p.timeSpreadMs = 2000.0f; p.density = 0.7f; p.grainMs = 600.0f;
                        p.levelSpreadDb = 9.0f; p.swarmDb = 6.0f; p.roomSize = 60.0f; p.roomDecay = 2.4f; p.roomDamp = 0.65f; p.reflDb = -14.0f; p.revDb = -14.0f;
                        p.listenerPos = lp;
                        auto r = render (p, L.get(), src, sr, L->outChannels);
                        double e = 0; for (int c = 0; c < r.out.getNumChannels(); ++c) { auto v = rms (r.out, c, (int) (2 * sr), (int) (3 * sr)); e += v * v; }
                        lv[lp] = juce::Decibels::gainToDecibels ((float) std::sqrt (e));
                    }
                    std::printf ("fmt %2d (%2d ch) agents %3d mass %.1f: pitch %6.1f  stands %6.1f\n", fmt, L->outChannels, ag, mass, lv[0], lv[1]);
                }
        }
        return 0;
    }

    //--------------------------------------------------------------------------
    // 1. every output format: channel count, finite gains, constant energy
    std::vector<std::shared_ptr<const Spatial::Layout>> layouts;
    for (int c = 0; c < Spatial::outputCustom; ++c)
    {
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto L = Spatial::build (c, false);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        layouts.push_back (L);
        bool ok = L != nullptr && L->outChannels == Spatial::channelsFor (c);
        float worst = 0.0f;
        juce::Random rnd (c);
        for (int k = 0; k < 300 && ok; ++k)
        {
            const float az = rnd.nextFloat() * 360.0f - 180.0f, el = rnd.nextFloat() * 180.0f - 90.0f;
            float g[Spatial::maxBuses] {};
            L->gains (az, el, 1.0f, g);
            float e = 0.0f;
            for (int b = 0; b < L->buses; ++b) { if (! std::isfinite (g[b])) ok = false; e += g[b] * g[b]; }
            if (L->kind == Spatial::Kind::ambisonics) e = g[0] * g[0];
            worst = juce::jmax (worst, std::abs (e - 1.0f));
            Spatial::SparseGains s; int hint = -1;
            if (L->isSparse())
            {
                L->sparse (az, el, s, hint);
                float es = 0.0f;
                for (int i = 0; i < s.n; ++i) es += s.g[i] * s.g[i];
                worst = juce::jmax (worst, std::abs (es - 1.0f));
            }
        }
        check (ok && worst < 0.02f, juce::String (Spatial::outputNames[c]) + ": " + juce::String (L ? L->outChannels : 0)
               + " ch, energy error " + juce::String (worst, 4) + ", built in " + juce::String (ms, 1) + " ms");
    }

    // VBAP: a source exactly on a speaker plays from that speaker only
    {
        auto L = Spatial::build (5, true);   // ring 8, channel 1 at the front
        float g[Spatial::maxBuses] {};
        L->gains (90.0f, 0.0f, 1.0f, g);
        check (std::abs (g[2] - 1.0f) < 1e-3f && g[1] < 1e-3f, "Ring 8: source at 90 degrees plays on channel 3 only");
        auto D = Spatial::build (18, true);  // dome 64
        D->gains (0.0f, 90.0f, 1.0f, g);
        float top = 0.0f; for (int b = 52; b < 64; ++b) top += g[b] * g[b];
        check (top > 0.99f, "Dome 64: a sound straight above plays on the top ring");
    }
    // Ambisonics: AmbiX conventions
    {
        float y[64];
        Spatial::sphericalHarmonics (7, -90.0f, 0.0f, y);   // left
        check (std::abs (y[0] - 1.0f) < 1e-5f && std::abs (y[1] - 1.0f) < 1e-4f && std::abs (y[3]) < 1e-4f, "AmbiX: left = +Y (ACN 1), W = 1 (SN3D)");
        Spatial::sphericalHarmonics (7, 0.0f, 90.0f, y);    // up
        check (std::abs (y[2] - 1.0f) < 1e-4f, "AmbiX: up = +Z (ACN 2)");
        // SN3D: the average of Y^2 over the sphere is 1 / (2l + 1)
        auto pts = Spatial::fibonacciSphere (4000);
        double acc = 0.0;
        for (auto& p : pts) { Spatial::sphericalHarmonics (7, p.az, p.el, y); acc += (double) y[60] * y[60]; }
        acc /= (double) pts.size();
        check (std::abs (acc - 1.0 / 15.0) < 0.004, "SN3D normalisation at 7th order (mean Y^2 = 1/15): " + juce::String (acc, 4));
    }
    // custom layouts: IEM JSON
    {
        const std::string iem = R"({"Name":"Test","LoudspeakerLayout":{"Name":"Cube","Loudspeakers":[
            {"Azimuth":45,"Elevation":0,"Radius":2,"IsImaginary":false,"Channel":1,"Gain":1},
            {"Azimuth":-45,"Elevation":0,"Radius":2,"IsImaginary":false,"Channel":2,"Gain":1},
            {"Azimuth":135,"Elevation":0,"Radius":2.5,"IsImaginary":false,"Channel":3,"Gain":1},
            {"Azimuth":-135,"Elevation":0,"Radius":2.5,"IsImaginary":false,"Channel":4,"Gain":1},
            {"Azimuth":45,"Elevation":40,"Radius":2,"IsImaginary":false,"Channel":5,"Gain":1},
            {"Azimuth":-45,"Elevation":40,"Radius":2,"IsImaginary":false,"Channel":6,"Gain":1},
            {"Azimuth":180,"Elevation":40,"Radius":2,"IsImaginary":false,"Channel":7,"Gain":1},
            {"Azimuth":0,"Elevation":-90,"Radius":1,"IsImaginary":true,"Channel":20,"Gain":0}]}})";
        std::vector<Spatial::Speaker> sp; std::string name, err;
        const bool parsed = Spatial::parseLayoutJson (iem, sp, name, err);
        auto L = parsed ? Spatial::buildCustom (sp, name, err) : nullptr;
        bool ok = L != nullptr && L->outChannels == 7;
        if (ok)
        {
            float g[Spatial::maxBuses] {};
            L->gains (-45.0f, 0.0f, 1.0f, g);           // IEM +45 (left) = our -45
            ok = g[0] > 0.99f;
        }
        check (ok, "Custom layout from an IEM JSON file (imaginary speaker, counter-clockwise azimuth) " + juce::String (err));
        auto file = juce::File (__FILE__).getParentDirectory().getSiblingFile ("layouts").getChildFile ("example-cube-8.json");
        std::vector<Spatial::Speaker> cube; std::string cname, cerr;
        auto CL = Spatial::parseLayoutJson (file.loadFileAsString().toStdString(), cube, cname, cerr) ? Spatial::buildCustom (cube, cname, cerr) : nullptr;
        check (CL != nullptr && CL->outChannels == 9 && CL->lfeChannel == 8 && CL->channelDelaySec[0] > 0.0f,
               "Example layout file: 8 speakers + LFE on channel 9, delay alignment " + juce::String (CL ? CL->channelDelaySec[0] * 1000.0f : 0.0f, 2) + " ms on channel 1 " + juce::String (cerr));
        std::vector<Spatial::Speaker> bad; std::string e2;
        const bool refused = ! Spatial::parseLayoutJson ("{nope", bad, name, e2);
        check (refused, "Broken JSON is refused: " + juce::String (e2));
    }

    //--------------------------------------------------------------------------
    // 2. Doppler: a 1 kHz tone passing by at 20 m/s
    {
        migr::Params p;
        single (p, 90.0f, 3.0f, migr::PathPassBy, 20.0f); p.pathSize = 60.0f;
        p.reflDb = -60.0f; p.revDb = -60.0f; p.airAbs = false; p.distLaw = 0.0f; p.focus = 0.0f;
        auto src = sine (sr, 6.0, 1000.0f, 0.3f);
        auto r = render (p, layouts[0].get(), src, sr, 2, 256, false);
        const float fIn  = freqOf (r.out, 0, (int) (0.6 * sr), (int) (0.5 * sr), sr);
        const float fOut = freqOf (r.out, 0, (int) (4.6 * sr), (int) (0.5 * sr), sr);
        check (fIn > 1040.0f && fIn < 1075.0f && fOut < 965.0f && fOut > 930.0f,
               "Doppler pass-by at 20 m/s: approaching " + juce::String (fIn, 1) + " Hz, going away " + juce::String (fOut, 1) + " Hz (expected about 1062 / 945)");
        write (r.out, sr, "migrations_doppler_passby.wav");

        p.doppler = false;
        auto r2 = render (p, layouts[0].get(), src, sr, 2, 256, false);
        const float f2 = freqOf (r2.out, 0, (int) (0.6 * sr), (int) (0.5 * sr), sr);
        check (std::abs (f2 - 1000.0f) < 3.0f, "Doppler off: pitch unchanged (" + juce::String (f2, 1) + " Hz)");
    }

    // 3. Binaural: a source on the right is louder in the right ear
    {
        migr::Params p;
        single (p, 90.0f, 2.0f); p.reflDb = -60.0f; p.revDb = -60.0f;
        auto src = chirps (sr, 2.0);
        auto r = render (p, layouts[1].get(), src, sr, 2);
        const float l = rms (r.out, 0, (int) sr / 2, (int) sr), rr = rms (r.out, 1, (int) sr / 2, (int) sr);
        const float diff = juce::Decibels::gainToDecibels (rr / juce::jmax (1e-9f, l));
        check (diff > 6.0f, "Binaural: source at 90 degrees is " + juce::String (diff, 1) + " dB louder on the right");
    }

    // 4. Safety: very loud input stays under the ceiling, NaN input is ignored
    {
        migr::Params p;
        p.outDb = 12.0f; single (p, 0.0f, 0.5f); p.ceilingDb = -1.0f;
        auto src = sine (sr, 2.0, 200.0f, 4.0f);
        src.setSample (0, 1000, std::numeric_limits<float>::quiet_NaN());
        src.setSample (1, 2000, std::numeric_limits<float>::infinity());
        auto r = render (p, layouts[4].get(), src, sr, 8);
        const float pk = peak (r.out);
        check (finite (r.out) && pk <= juce::Decibels::decibelsToGain (-1.0f) + 1e-5f,
               "Safety: +24 dB input, NaN and Inf: output finite, peak " + juce::String (juce::Decibels::gainToDecibels (pk), 2) + " dBFS (ceiling -1)");
    }

    // 5. Swarm: 256 agents, 7th-order Ambisonics (64 ch), moving, room on; cost and level
    {
        migr::Params p;
        p.swarmOn = true; p.agents = 256; p.leadOn = false; p.formAroundYou = false; p.pathMode = migr::PathOrbit; p.speed = 6.0f; p.dist = 8.0f;
        single (p, 0.0f, 8.0f);
        p.pitchJitter = 200.0f; p.density = 0.7f; p.swarmSource = migr::SrcGrains; p.grainMs = 90.0f;
        auto src = chirps (sr, 4.0);
        auto r = render (p, layouts[26].get(), src, sr, 64);
        const double rt = r.seconds / 4.0;
        check (finite (r.out) && peak (r.out) > 0.001f && peak (r.out) < 1.0f,
               "Swarm 256 agents, 7th-order Ambisonics: peak " + juce::String (juce::Decibels::gainToDecibels (peak (r.out)), 1)
               + " dBFS, CPU " + juce::String (rt * 100.0, 1) + " % of real time (one core)");
        juce::AudioBuffer<float> foa (4, r.out.getNumSamples());
        for (int c = 0; c < 4; ++c) foa.copyFrom (c, 0, r.out, c, 0, r.out.getNumSamples());
        write (foa, sr, "migrations_swarm_foa_ambix.wav");

        p.agents = 96; p.swarmSource = migr::SrcLive; p.density = 1.0f; p.leadOn = true;
        auto r2 = render (p, layouts[1].get(), src, sr, 2);
        check (finite (r2.out) && peak (r2.out) > 0.001f, "Swarm 96 agents, binaural: CPU " + juce::String (r2.seconds / 4.0 * 100.0, 1) + " % of real time");
        write (r2.out, sr, "migrations_swarm_binaural.wav");

        auto r3 = render (p, layouts[18].get(), src, sr, 64);
        check (finite (r3.out), "Swarm 96 agents, dome 64: CPU " + juce::String (r3.seconds / 4.0 * 100.0, 1) + " % of real time");
    }

    // 6. Determinism: same result whatever the host block size
    {
        migr::Params p;
        p.swarmOn = true; p.agents = 40; p.formAroundYou = false; p.pathMode = migr::PathFigure8; p.speed = 7.0f; p.density = 0.6f;
        p.src[0].input = migr::kMaxInputs + 1;
        p.pitchJitter = 50.0f; p.swarmSource = migr::SrcGrains;
        std::vector<migr::PathPoint> pts { { -5, 5, 0 }, { 5, 5, 1 }, { 5, -5, 0 }, { -5, -5, -1 } };
        auto src = chirps (sr, 3.0);
        auto a = render (p, layouts[5].get(), src, sr, 8, 256, true);
        auto b = render (p, layouts[5].get(), src, sr, 8, 300, true);
        float diff = 0.0f;
        for (int c = 0; c < 8; ++c)
            for (int i = 0; i < a.out.getNumSamples(); ++i) diff = juce::jmax (diff, std::abs (a.out.getSample (c, i) - b.out.getSample (c, i)));
        check (diff == 0.0f, "Same output with 256- and 300-sample blocks (max difference " + juce::String (diff) + ")");

        p.swarmOn = false; single (p, 0.0f, 5.0f, migr::PathDrawn, 10.0f);
        auto d = render (p, layouts[5].get(), src, sr, 8, 256, true, &pts);
        check (finite (d.out) && peak (d.out) > 0.01f, "Drawn path plays");
        write (d.out, sr, "migrations_drawn_ring8.wav");
    }

    // 7. Room: reflections and reverb add a tail
    {
        migr::Params p;
        p.reflDb = -6.0f; p.revDb = -6.0f; p.roomDecay = 2.0f;
        single (p, 0.0f, 3.0f);
        juce::AudioBuffer<float> click (2, (int) (sr * 3));
        click.clear();
        click.setSample (0, 100, 0.8f); click.setSample (1, 100, 0.8f);
        auto r = render (p, layouts[0].get(), click, sr, 2);
        const float tail = rms (r.out, 0, (int) (0.3 * sr), (int) (0.5 * sr));
        check (tail > 1e-4f && finite (r.out), "Room: tail level after 300 ms " + juce::String (juce::Decibels::gainToDecibels (tail), 1) + " dB");
    }

    // 8. Several inputs: four tones on inputs 1-4, four sources in a circle formation around you.
    //    On a ring of 8 with channel 1 in front, slots at 0, 90, 180 and -90 degrees land on
    //    channels 1, 3, 5 and 7: each tone must come out mostly on its own channel.
    {
        migr::Params p;
        const float freqs[4] = { 220.0f, 330.0f, 550.0f, 770.0f };
        juce::AudioBuffer<float> in (4, (int) (sr * 2));
        for (int c = 0; c < 4; ++c)
        {
            for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (c, i, 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * freqs[c] * i / sr));
            p.src[(size_t) c].input = c + 1;
        }
        p.formation = migr::FormCircle; p.formAroundYou = true; p.formRadius = 4.0f; p.formRotate = 0.0f;
        p.reflDb = -60.0f; p.revDb = -60.0f; p.focus = 1.0f;
        auto ring = Spatial::build (5, true);
        auto r = render (p, ring.get(), in, sr, 8);
        auto goertzel = [&] (int ch, float f)
        {
            const int n0 = (int) sr, n = (int) sr / 2;
            const double w = juce::MathConstants<double>::twoPi * f / sr, k = 2.0 * std::cos (w);
            double s1 = 0, s2 = 0;
            for (int i = 0; i < n; ++i) { const double s0 = r.out.getSample (ch, n0 + i) + k * s1 - s2; s2 = s1; s1 = s0; }
            return std::sqrt (s1 * s1 + s2 * s2 - k * s1 * s2);
        };
        const int expect[4] = { 0, 2, 4, 6 };
        bool ok = finite (r.out);
        juce::String got;
        for (int c = 0; c < 4; ++c)
        {
            int best = 0; double bv = 0;
            for (int ch = 0; ch < 8; ++ch) { const double v = goertzel (ch, freqs[c]); if (v > bv) { bv = v; best = ch; } }
            got << (best + 1) << " ";
            if (best != expect[c]) ok = false;
        }
        check (ok, "4 inputs -> 4 sources in a circle: tones land on channels " + got + "(expected 1 3 5 7)");

        // a silent input does not take a place in the formation
        juce::AudioBuffer<float> two (4, in.getNumSamples());
        two.clear();
        two.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
        two.copyFrom (1, 0, in, 1, 0, in.getNumSamples());
        auto r2 = render (p, ring.get(), two, sr, 8);
        float e[8];
        for (int ch = 0; ch < 8; ++ch) e[ch] = rms (r2.out, ch, (int) sr, (int) sr / 2);
        check (e[0] > 4.0f * e[2] && e[4] > 4.0f * e[2], "2 of 4 inputs playing: the 2 sources spread to opposite sides (front and back)");
    }

    // 9. Stadium: 256 voices on 3 tiers plus the mass layer, from one sample
    {
        migr::Params p;
        p.src[0].input = migr::kMaxInputs + 1;
        p.swarmOn = true; p.swarmLayout = migr::LayoutStadium; p.agents = 256; p.mass = 0.7f; p.swell = 0.45f; p.wave = 0.3f;
        p.swarmSource = migr::SrcGrains; p.pitchJitter = 300.0f; p.timeSpreadMs = 2000.0f; p.density = 0.7f; p.grainMs = 600.0f;
        p.levelSpreadDb = 9.0f; p.swarmDb = 6.0f; p.roomSize = 60.0f; p.roomDecay = 2.4f; p.roomDamp = 0.65f; p.reflDb = -14.0f; p.revDb = -14.0f;
        auto src = chirps (sr, 6.0);
        auto r = render (p, layouts[1].get(), src, sr, 2);
        const float level = juce::Decibels::gainToDecibels (rms (r.out, 0, (int) (2 * sr), (int) (3 * sr)));
        check (finite (r.out) && level > -40.0f && peak (r.out) < 1.0f,
               "Stadium, binaural: level " + juce::String (level, 1) + " dB RMS, CPU " + juce::String (r.seconds / 6.0 * 100.0, 1) + " % of real time");
        write (r.out, sr, "migrations_stadium_binaural.wav");
        auto r2 = render (p, layouts[26].get(), src, sr, 64);
        check (finite (r2.out) && peak (r2.out) > 0.001f, "Stadium, 7th-order Ambisonics: CPU " + juce::String (r2.seconds / 6.0 * 100.0, 1) + " % of real time");
        p.mass = 0.0f;
        auto r3 = render (p, layouts[1].get(), src, sr, 2);
        const float noMass = juce::Decibels::gainToDecibels (rms (r3.out, 0, (int) (2 * sr), (int) (3 * sr)));
        check (level > noMass + 1.0f, "Mass layer adds " + juce::String (level - noMass, 1) + " dB of crowd");

        // in the stands the whole crowd keeps about the same level as from the pitch
        {
            migr::Params q = p; q.mass = 0.7f;
            q.listenerPos = 1;
            auto rs = render (q, layouts[1].get(), src, sr, 2);
            const float stands = juce::Decibels::gainToDecibels (rms (rs.out, 0, (int) (2 * sr), (int) (3 * sr)));
            check (finite (rs.out) && std::abs (stands - level) < 3.0f && peak (rs.out) < 1.0f,
                   "In the stands: " + juce::String (stands, 1) + " dB RMS (on the pitch " + juce::String (level, 1) + " dB)");
        }

        // the mass alone, from a source that is mostly silence (0.3 s of sound every 1.5 s): the roar
        // must stay continuous (reads skip silences) and smooth (long crossfades, no grain flutter)
        migr::Params m = p;
        m.agents = 1; m.mass = 1.0f; m.swell = 0.0f; m.wave = 0.0f; m.revDb = -60.0f; m.reflDb = -60.0f;
        juce::AudioBuffer<float> sparse (1, (int) (8.0 * sr));
        sparse.clear();
        juce::Random rnd (7);
        for (int i = 0; i < sparse.getNumSamples(); ++i)
            if (std::fmod ((double) i / sr, 1.5) < 0.3) sparse.setSample (0, i, (rnd.nextFloat() * 2.0f - 1.0f) * 0.3f);
        auto rm = render (m, layouts[1].get(), sparse, sr, 2);
        const int win = (int) (0.01 * sr), from = (int) (3 * sr), to = (int) (8 * sr);
        std::vector<float> env;
        for (int s0 = from; s0 + win <= to; s0 += win) env.push_back (juce::Decibels::gainToDecibels (rms (rm.out, 0, s0, win), -120.0f));
        float mean = 0; for (auto v : env) mean += v; mean /= (float) env.size();
        int holes = 0; float rough = 0;
        for (size_t k = 0; k < env.size(); ++k)
        {
            if (env[k] < mean - 20.0f) ++holes;
            if (k > 0) rough += std::abs (env[k] - env[k - 1]);
        }
        rough /= (float) (env.size() - 1);
        const float holePct = 100.0f * (float) holes / (float) env.size();
        check (finite (rm.out) && holePct < 1.0f && rough < 1.2f,
               "Mass from a mostly silent source: " + juce::String (holePct, 1) + " % of 10 ms windows in a hole, envelope roughness "
               + juce::String (rough, 2) + " dB per 10 ms");
        write (rm.out, sr, "migrations_mass_sparse_binaural.wav");
    }

    // 12. Modulation and extreme speeds
    {
        auto L = Spatial::build (1, false);
        auto src = chirps (sr, 4.0);
        auto one = [] (migr::Params& p)
        {
            p.src[0].input = 1; p.src[0].follow = false; p.src[0].az = 0; p.src[0].dist = 6;
            for (int i = 1; i < migr::kMaxSources; ++i) p.src[(size_t) i].input = 0;
        };
        // a 2 Hz sine on source 1 azimuth, 50 %: +-90 degrees, fast (not smoothed away)
        {
            migr::Params p; one (p);
            p.lfo[0].rate = 2.0f;
            p.mod[0] = { 1, migr::kModSrcBase + 0 * migr::numModSrcFields + migr::MSAz, 0.5f, 1.0f };
            float lo = 1e9f, hi = -1e9f;
            render (p, L.get(), src, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                if (t < 1.0) return;
                const float a = std::atan2 (e.viewSrc[0][0].load(), e.viewSrc[0][1].load()) * 57.2958f;
                lo = juce::jmin (lo, a); hi = juce::jmax (hi, a);
            });
            check (lo < -80.0f && hi > 80.0f, "LFO 1 (sine 2 Hz, 50 %) on source 1 azimuth swings it from " + juce::String (lo, 0) + " to " + juce::String (hi, 0) + " degrees");
        }
        // synced to the bar: 1 bar at 120 BPM = 2 s; a quarter bar in = the top of the sine
        {
            migr::Params p; one (p);
            p.lfo[0].sync = true; p.lfo[0].div = 5;
            p.mod[0] = { 1, migr::kModSrcBase + migr::MSAz, 0.5f, 1.0f };
            float at = 0.0f;
            render (p, L.get(), src, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                if (std::abs (t - 2.5) < 0.003) at = std::atan2 (e.viewSrc[0][0].load(), e.viewSrc[0][1].load()) * 57.2958f;
            });
            check (std::abs (at - 90.0f) < 6.0f, "LFO synced to 1 bar: a quarter of a bar in, azimuth " + juce::String (at, 1) + " degrees (expected 90)");
        }
        // all sources with phase spread: 4 sources in the formation ripple out of step
        {
            migr::Params p;
            for (int i = 0; i < 4; ++i) p.src[(size_t) i].input = i + 1;
            for (int i = 4; i < migr::kMaxSources; ++i) p.src[(size_t) i].input = 0;
            p.formRotate = 0.0f; p.formRadius = 8.0f;
            p.lfo[0].rate = 1.0f;
            p.mod[0] = { 1, migr::kModAllBase + migr::MSDist, 0.2f, 1.0f };   // +-4 m, a quarter turn apart
            float rmin = 1e9f, rmax = 0.0f, spreadNow = 0.0f;
            render (p, L.get(), src, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                if (t < 1.0) return;
                float r[4];
                for (int i = 0; i < 4; ++i) r[i] = std::hypot (e.viewSrc[(size_t) i][0].load(), e.viewSrc[(size_t) i][1].load());
                rmin = juce::jmin (rmin, r[0]); rmax = juce::jmax (rmax, r[0]);
                spreadNow = juce::jmax (spreadNow, *std::max_element (r, r + 4) - *std::min_element (r, r + 4));
            });
            check (rmin < 4.6f && rmax > 11.4f && spreadNow > 5.0f,
                   "All sources, distance, phase spread: radius " + juce::String (rmin, 1) + " to " + juce::String (rmax, 1)
                   + " m, sources out of step (up to " + juce::String (spreadNow, 1) + " m apart)");
        }
        // audio-rate rotation: 100 turns/s, no teleport fades (the sound never drops out)
        {
            migr::Params p;
            p.src[0].input = 1;
            for (int i = 1; i < migr::kMaxSources; ++i) p.src[(size_t) i].input = 0;
            p.formRotate = 100.0f; p.formRadius = 3.0f; p.doppler = false;
            juce::AudioBuffer<float> tone (1, (int) (2.0 * sr));
            for (int i = 0; i < tone.getNumSamples(); ++i) tone.setSample (0, i, 0.3f * std::sin (0.05f * (float) i));
            auto r = render (p, L.get(), tone, sr, 2);
            float minW = 1e9f;
            const int w = (int) (0.01 * sr);
            for (int s0 = (int) (0.5 * sr); s0 + w < (int) (2.0 * sr); s0 += w)
            {
                const float e = rms (r.out, 0, s0, w) + rms (r.out, 1, s0, w);
                minW = juce::jmin (minW, e);
            }
            check (finite (r.out) && juce::Decibels::gainToDecibels (minW) > -30.0f,
                   "Formation at 100 turns/s: no drop-outs (quietest 10 ms: " + juce::String (juce::Decibels::gainToDecibels (minW), 1) + " dB)");
        }
        // Doppler range: a pass-by at 1500 m/s stays within x0.25..x4 when Safe, goes beyond when Wild
        for (int wild = 0; wild < 2; ++wild)
        {
            migr::Params p; one (p);
            p.src[0].pathMode = migr::PathPassBy; p.src[0].speed = 1500.0f; p.src[0].dist = 3.0f; p.pathSize = 200.0f;
            p.dopplerRange = wild;
            float pmax = 0.0f, pmin = 100.0f;
            auto r = render (p, L.get(), src, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                if (t < 0.3) return;
                pmax = juce::jmax (pmax, e.viewSrcPitch[0].load()); pmin = juce::jmin (pmin, e.viewSrcPitch[0].load());
            });
            if (wild == 0) check (finite (r.out) && pmax <= 4.01f && pmin >= 0.249f, "Doppler Safe at 1500 m/s: pitch x" + juce::String (pmin, 2) + " to x" + juce::String (pmax, 2));
            else check (finite (r.out) && (pmax > 4.5f || pmin < 0.2f), "Doppler Wild at 1500 m/s: pitch x" + juce::String (pmin, 2) + " to x" + juce::String (pmax, 2));
        }
    }

    // 11. Gestures, tempo, manual speaker alignment, test noise
    {
        auto L = Spatial::build (1, false);
        auto src = chirps (sr, 6.0);
        auto oneSource = [] (migr::Params& p)
        {
            p.src[0].input = 1; p.src[0].follow = false; p.src[0].pathMode = migr::PathGesture;
            for (int i = 1; i < migr::kMaxSources; ++i) p.src[(size_t) i].input = 0;
            p.smoothingMs = 5.0f; p.gestSmooth = 0.0f;
        };
        // a straight line from 5 m left to 5 m right in front, recorded in 2 s (slow first, fast after)
        migr::Gesture g;
        for (int i = 0; i <= 100; ++i)
        {
            const float u = (float) i / 100.0f;
            g.pts.push_back ({ -5.0f + 10.0f * u, 6.0f, 0.0f, 2.0f * std::sqrt (u) });
        }
        g.durSec = 2.0f; g.beats = 4.0f; g.startPpq = 0.0; g.songAligned = true;
        auto withGesture = [&g] (migr::Engine& e) { e.setGesture (1, g); };

        // tied to the song: at 120 BPM, 4 beats = 1 bar = 2 s; half way in time = a quarter of the way in space
        {
            migr::Params p; oneSource (p);
            float xAtHalf = 99.0f, xAtEnd = 99.0f;
            render (p, L.get(), src, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                if (std::abs (t - 3.0) < 0.003) xAtHalf = e.viewSrc[0][0].load();      // 1.5 cycles: middle of the 2nd loop
                if (std::abs (t - 3.98) < 0.003) xAtEnd = e.viewSrc[0][0].load();
            }, withGesture);
            check (std::abs (xAtHalf - (-2.5f)) < 0.6f && xAtEnd > 4.0f,
                   "Gesture keeps its timing, tied to the bars: half way in time at x = " + juce::String (xAtHalf, 2)
                   + " m (expected -2.5), end at " + juce::String (xAtEnd, 2) + " m");
        }
        // snap: 5 beats long becomes 1 bar (4 beats); rate x2 plays it in half the time
        {
            migr::Params p; oneSource (p); p.gestRateIndex = 3;
            auto g2 = g; g2.beats = 5.0f;
            float x = 99.0f;
            render (p, L.get(), src, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                if (std::abs (t - 2.5) < 0.003) x = e.viewSrc[0][0].load();     // rate 2: cycles of 1 s; 2.5 s = middle
            }, [&g2] (migr::Engine& e) { e.setGesture (1, g2); });
            check (std::abs (x - (-2.5f)) < 0.6f, "Gesture snapped to 1 bar and played x2: half way at x = " + juce::String (x, 2) + " m");
        }
        // ping-pong goes back
        {
            migr::Params p; oneSource (p); p.gestPingPong = true;
            float x = 99.0f;
            render (p, L.get(), src, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                if (std::abs (t - 3.0) < 0.003) x = e.viewSrc[0][0].load();     // second pass, backwards, half way
            }, withGesture);
            check (std::abs (x - (-2.5f)) < 0.6f, "Gesture ping-pong comes back along the same way (x = " + juce::String (x, 2) + " m)");
        }
        // formation turn in bars: 1 turn per bar at 120 BPM = 1 turn every 2 s
        {
            migr::Params p;
            p.src[0].input = 1;
            for (int i = 1; i < migr::kMaxSources; ++i) p.src[(size_t) i].input = 0;
            p.formation = migr::FormCircle; p.formAroundYou = true; p.formRadius = 8.0f;
            p.sync = true; p.formTurnBars = 1; p.smoothingMs = 5.0f;
            float a0 = 0, a1 = 0;
            render (p, L.get(), src, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                auto ang = [&e] { return std::atan2 (e.viewSrc[0][0].load(), e.viewSrc[0][1].load()) * 57.2958f; };
                if (std::abs (t - 2.0) < 0.003) a0 = ang();
                if (std::abs (t - 2.5) < 0.003) a1 = ang();
            });
            float d = a1 - a0; d -= 360.0f * std::round (d / 360.0f);
            check (std::abs (std::abs (d) - 90.0f) < 8.0f, "Formation turns 1 time per bar: a quarter of a bar = " + juce::String (d, 1) + " degrees");
        }
        // manual delay and gain
        {
            std::vector<Spatial::Speaker> sp;
            for (int i = 0; i < 4; ++i) { Spatial::Speaker s; s.az = -135.0f + 90.0f * i; s.channel = i; s.distance = 1.0f + i; sp.push_back (s); }
            std::string err;
            auto Lauto = Spatial::buildCustom (sp, "auto", err);
            sp[1].delayMs = 2.5f; sp[2].delayMs = 0.0f; sp[0].delayMs = 0.0f; sp[3].delayMs = 0.0f; sp[1].trimDb = -6.0f;
            auto Lman = Spatial::buildCustom (sp, "manual", err);
            check (Lauto && Lman && std::abs (Lauto->channelDelaySec[0] - 3.0f / 343.0f) < 1e-5f
                   && std::abs (Lman->channelDelaySec[1] - 0.0025f) < 1e-6f && std::abs (Lman->channelGain[1] - 0.501f) < 0.01f
                   && Lman->channelGain[3] == 1.0f,
                   "Speaker alignment: automatic from distances, or manual delay and trim per speaker");
            auto back = Spatial::layoutToJson (sp, "x");
            std::vector<Spatial::Speaker> rd; std::string nm;
            check (Spatial::parseLayoutJson (back, rd, nm, err) && rd.size() == 4 && std::abs (rd[1].delayMs - 2.5f) < 1e-4f && rd[0].delayMs == 0.0f,
                   "Manual delays survive export and import");
        }
        // test noise on one output only
        {
            migr::Params p;
            for (auto& s : p.src) s.input = 0;
            auto L8 = Spatial::build (5, false);
            juce::AudioBuffer<float> silence (1, (int) (1.0 * sr)); silence.clear();
            auto r = render (p, L8.get(), silence, sr, 8, 256, true, nullptr, {}, [] (migr::Engine& e) { e.ping (3); });
            const float on = juce::Decibels::gainToDecibels (rms (r.out, 3, 2400, (int) (0.4 * sr)), -120.0f);
            float off = -120.0f;
            for (int c = 0; c < 8; ++c) if (c != 3) off = juce::jmax (off, juce::Decibels::gainToDecibels (rms (r.out, c, 0, (int) (0.9 * sr)), -120.0f));
            check (on > -26.0f && on < -18.0f && off < -90.0f, "Ping: test noise on output 4 at " + juce::String (on, 1) + " dB RMS, others silent");
        }
    }

    // 10. The swarm follows its sources: mixed (one flock) and per source (one flock each)
    {
        auto L = Spatial::build (1, false);
        auto two = chirps (sr, 10.0);          // inputs 1 and 2 both play
        auto setup = [] (migr::Params& p, int mode)
        {
            p.swarmOn = true; p.swarmMode = mode; p.agents = 64; p.spread = 4.0f;
            p.src[0].input = 1; p.src[1].input = 2;
            for (int i = 2; i < migr::kMaxSources; ++i) p.src[(size_t) i].input = 0;
            p.formation = migr::FormCircle; p.formAroundYou = true; p.formRadius = 12.0f; p.formRotate = 0.1f;   // 1 turn in 10 s
        };
        struct Acc { double d[2] {}, other[2] {}; int n = 0, cnt[2] {}, wrong = 0; };
        auto measure = [] (Acc& acc)
        {
            return [&acc] (const migr::Engine& e, double t)
            {
                if (t < 3.0 || std::fmod (t, 0.1) > 0.006) return;
                float c[2][3] {}; int n[2] {};
                for (int k = 0; k < migr::kMaxAgents; ++k)
                {
                    if (! e.viewAgentOn[(size_t) k].load()) continue;
                    const int s = e.viewAgentSrc[(size_t) k].load();
                    if (s < 0 || s > 1) { ++acc.wrong; continue; }
                    for (int q = 0; q < 3; ++q) c[s][q] += e.viewAgent[(size_t) k][q].load();
                    ++n[s];
                }
                for (int s = 0; s < 2; ++s)
                {
                    if (n[s] == 0) continue;
                    float dx = 0, dy = 0, ox = 0, oy = 0;
                    dx = c[s][0] / n[s] - e.viewSrc[(size_t) s][0].load(); dy = c[s][1] / n[s] - e.viewSrc[(size_t) s][1].load();
                    ox = c[s][0] / n[s] - e.viewSrc[(size_t) (1 - s)][0].load(); oy = c[s][1] / n[s] - e.viewSrc[(size_t) (1 - s)][1].load();
                    acc.d[s] += std::sqrt (dx * dx + dy * dy); acc.other[s] += std::sqrt (ox * ox + oy * oy);
                    acc.cnt[s] = n[s];
                }
                ++acc.n;
            };
        };

        // one source turning round you: the whole (mixed) swarm stays with it
        {
            migr::Params p; setup (p, migr::SwarmMixed); p.src[1].input = 0;
            Acc a; render (p, L.get(), two, sr, 2, 256, true, nullptr, measure (a));
            const double d = a.d[0] / juce::jmax (1, a.n);
            check (a.n > 10 && d < 4.0, "Mixed, one source turning round you at 12 m: the swarm stays with it (centre "
                   + juce::String (d, 1) + " m from the source on average)");
        }
        // two sources: mixed = one flock between them, each voice leaning to the source it copies
        {
            migr::Params p; setup (p, migr::SwarmMixed);
            Acc a; render (p, L.get(), two, sr, 2, 256, true, nullptr, measure (a));
            const double d0 = a.d[0] / juce::jmax (1, a.n), o0 = a.other[0] / juce::jmax (1, a.n);
            check (a.n > 10 && d0 < o0 && a.wrong == 0, "Mixed, two sources: voices copying source 1 sit closer to it ("
                   + juce::String (d0, 1) + " m) than to source 2 (" + juce::String (o0, 1) + " m)");
        }
        // per source: two flocks, each round its own source, following it
        {
            migr::Params p; setup (p, migr::SwarmPerSource);
            p.src[1].swarmShare = 0.333f;
            Acc a; render (p, L.get(), two, sr, 2, 256, true, nullptr, measure (a));
            const double d0 = a.d[0] / juce::jmax (1, a.n), d1 = a.d[1] / juce::jmax (1, a.n);
            check (a.n > 10 && d0 < 3.0 && d1 < 3.0 && a.wrong == 0,
                   "Per source: each swarm stays round its own moving source (" + juce::String (d0, 1) + " m and " + juce::String (d1, 1) + " m)");
            check (a.cnt[0] == 48 && a.cnt[1] == 16, "Per source: shares 100 % / 33 % give " + juce::String (a.cnt[0]) + " and "
                   + juce::String (a.cnt[1]) + " voices (expected 48 and 16)");
        }
        // stadium per source: source 1 fills the left stands, source 2 the right
        {
            migr::Params p; setup (p, migr::SwarmPerSource);
            p.swarmLayout = migr::LayoutStadium; p.agents = 200;
            int ok = 0, all = 0;
            render (p, L.get(), two, sr, 2, 256, true, nullptr, [&] (const migr::Engine& e, double t)
            {
                if (t < 2.0 || std::fmod (t, 0.5) > 0.006) return;
                for (int k = 0; k < migr::kMaxAgents; ++k)
                {
                    if (! e.viewAgentOn[(size_t) k].load()) continue;
                    const int s = e.viewAgentSrc[(size_t) k].load();
                    const float x = e.viewAgent[(size_t) k][0].load();
                    ++all; if ((s == 0 && x < 0.0f) || (s == 1 && x > 0.0f)) ++ok;
                }
            });
            check (all > 0 && ok == all, "Stadium per source: source 1 in the left stands, source 2 in the right (" + juce::String (ok) + "/" + juce::String (all) + ")");
        }
        // a source's swarm level
        {
            migr::Params p; setup (p, migr::SwarmPerSource); p.src[1].input = 0;
            auto r1 = render (p, L.get(), two, sr, 2);
            p.src[0].swarmDb = -12.0f;
            auto r2 = render (p, L.get(), two, sr, 2);
            const float diff = juce::Decibels::gainToDecibels (rms (r2.out, 0, (int) (3 * sr), (int) (5 * sr)) / rms (r1.out, 0, (int) (3 * sr), (int) (5 * sr)));
            check (std::abs (diff + 12.0f) < 1.5f, "Source swarm level -12 dB: swarm " + juce::String (diff, 1) + " dB");
        }
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
