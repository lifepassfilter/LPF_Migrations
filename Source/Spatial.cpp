#include "Spatial.h"

#include <juce_core/juce_core.h>
#include <cmath>
#include <algorithm>
#include <set>
#include <array>
#include <cstdio>

namespace Spatial
{
    const char* const outputNames[] = {
        "Stereo", "Binaural (headphones)",
        "Ring 4", "Ring 5", "Ring 6", "Ring 8", "Ring 12", "Ring 16", "Ring 24", "Ring 32", "Ring 48", "Ring 64",
        "5.1", "7.1", "5.1.4", "7.1.4", "9.1.6",
        "Dome 16 / 8 / 4 (28 ch)", "Dome 32 / 20 / 12 (64 ch)", "Sphere 64",
        "Ambisonics 1st order (4 ch)", "Ambisonics 2nd order (9 ch)", "Ambisonics 3rd order (16 ch)",
        "Ambisonics 4th order (25 ch)", "Ambisonics 5th order (36 ch)", "Ambisonics 6th order (49 ch)",
        "Ambisonics 7th order (64 ch)",
        "Custom layout (file)"
    };

    static constexpr int ringSizes[] = { 4, 5, 6, 8, 12, 16, 24, 32, 48, 64 };
    static constexpr float pi = 3.14159265358979f;
    static float rad (float d) { return d * pi / 180.0f; }
    static float deg (float r) { return r * 180.0f / pi; }

    int channelsFor (int c)
    {
        if (c <= 1) return 2;
        if (c <= 11) return ringSizes[c - 2];
        static constexpr int beds[] = { 6, 8, 10, 12, 16 };
        if (c <= 16) return beds[c - 12];
        if (c == 17) return 28;
        if (c <= 19) return 64;
        if (c <= 26) { const int o = c - 19; return (o + 1) * (o + 1); }
        return 0;
    }

    void toDirection (float x, float y, float z, float& az, float& el, float& dist)
    {
        const float h = std::sqrt (x * x + y * y);
        dist = std::sqrt (h * h + z * z);
        az = (h > 1e-6f) ? deg (std::atan2 (x, y)) : 0.0f;
        el = (dist > 1e-6f) ? deg (std::atan2 (z, h)) : 0.0f;
    }

    void toXYZ (float az, float el, float dist, float& x, float& y, float& z)
    {
        x = dist * std::cos (rad (el)) * std::sin (rad (az));
        y = dist * std::cos (rad (el)) * std::cos (rad (az));
        z = dist * std::sin (rad (el));
    }

    struct V3 { float x, y, z; };
    static V3 dirVec (float az, float el) { V3 v; toXYZ (az, el, 1.0f, v.x, v.y, v.z); return v; }
    static V3 sub (V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    static V3 cross (V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    static float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    static bool invert3 (const V3& a, const V3& b, const V3& c, float* inv)
    {
        // columns are speaker vectors: gains = inv * direction
        const float m[9] = { a.x, b.x, c.x, a.y, b.y, c.y, a.z, b.z, c.z };
        const float det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]);
        if (std::abs (det) < 1e-6f) return false;
        const float d = 1.0f / det;
        inv[0] = (m[4] * m[8] - m[5] * m[7]) * d; inv[1] = (m[2] * m[7] - m[1] * m[8]) * d; inv[2] = (m[1] * m[5] - m[2] * m[4]) * d;
        inv[3] = (m[5] * m[6] - m[3] * m[8]) * d; inv[4] = (m[0] * m[8] - m[2] * m[6]) * d; inv[5] = (m[2] * m[3] - m[0] * m[5]) * d;
        inv[6] = (m[3] * m[7] - m[4] * m[6]) * d; inv[7] = (m[1] * m[6] - m[0] * m[7]) * d; inv[8] = (m[0] * m[4] - m[1] * m[3]) * d;
        return true;
    }

    std::vector<Speaker> fibonacciSphere (int n, float minEl)
    {
        std::vector<Speaker> v;
        const float golden = pi * (3.0f - std::sqrt (5.0f));
        const float zMin = std::sin (rad (minEl));
        for (int i = 0; i < n; ++i)
        {
            const float z = 1.0f - (1.0f - zMin) * ((float) i + 0.5f) / (float) n;
            const float r = std::sqrt (juce::jmax (0.0f, 1.0f - z * z));
            const float th = golden * (float) i;
            Speaker s;
            float d;
            toDirection (r * std::sin (th), r * std::cos (th), z, s.az, s.el, d);
            s.channel = i;
            s.name = std::to_string (i + 1);
            v.push_back (s);
        }
        return v;
    }

    //==========================================================================
    // Triangulation: convex hull of the speaker directions (+ hidden virtual points).
    // Points get a tiny deterministic nudge so that coplanar groups (rings at the same
    // height) split into proper triangles instead of overlapping ones.
    static void triangulate (Layout& L, const std::vector<V3>& pts)
    {
        const int n = (int) pts.size();
        std::vector<V3> pp (pts);
        for (int i = 0; i < n; ++i)
        {
            const float a = 1e-3f * std::sin ((float) i * 12.9898f + 1.0f), b = 1e-3f * std::cos ((float) i * 78.233f + 2.0f);
            pp[(size_t) i].x += a; pp[(size_t) i].y += b; pp[(size_t) i].z += a * b * 100.0f;
            const float len = std::sqrt (dot (pp[(size_t) i], pp[(size_t) i]));
            pp[(size_t) i] = { pp[(size_t) i].x / len, pp[(size_t) i].y / len, pp[(size_t) i].z / len };
        }
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
                for (int k = j + 1; k < n; ++k)
                {
                    const V3 a = pp[(size_t) i], b = pp[(size_t) j], c = pp[(size_t) k];
                    V3 nrm = cross (sub (b, a), sub (c, a));
                    float side = 0.0f;   // which side the other points are on
                    bool face = true;
                    for (int m = 0; m < n && face; ++m)
                    {
                        if (m == i || m == j || m == k) continue;
                        const float s = dot (nrm, sub (pp[(size_t) m], a));
                        if (std::abs (s) < 1e-9f) continue;
                        if (side == 0.0f) side = s;
                        else if ((s > 0) != (side > 0)) face = false;
                    }
                    if (! face) continue;
                    Layout::Group g { { i, j, k }, 3, {} };
                    if (! invert3 (pts[(size_t) i], pts[(size_t) j], pts[(size_t) k], g.inv)) continue;
                    L.groups.push_back (g);
                }
    }

    static void finishSpeakerLayout (Layout& L)
    {
        const int ns = (int) L.speakers.size();
        L.buses = ns;
        bool height = false, below = false;
        float maxEl = -90.0f;
        for (auto& s : L.speakers)
        {
            if (std::abs (s.el) > 5.0f) height = true;
            if (s.el < -15.0f) below = true;
            maxEl = juce::jmax (maxEl, s.el);
        }
        L.flat = ! height;
        if (L.flat)
        {
            // pairs of neighbours around the circle (skipping gaps wider than 180 degrees)
            std::vector<int> order ((size_t) ns);
            for (int i = 0; i < ns; ++i) order[(size_t) i] = i;
            std::sort (order.begin(), order.end(), [&] (int a, int b) { return L.speakers[(size_t) a].az < L.speakers[(size_t) b].az; });
            for (int k = 0; k < ns && ns > 1; ++k)
            {
                const int a = order[(size_t) k], b = order[(size_t) ((k + 1) % ns)];
                float span = L.speakers[(size_t) b].az - L.speakers[(size_t) a].az;
                if (span <= 0.0f) span += 360.0f;
                if (span >= 179.9f && ns > 2) continue;
                const V3 va = dirVec (L.speakers[(size_t) a].az, 0), vb = dirVec (L.speakers[(size_t) b].az, 0);
                const float det = va.x * vb.y - va.y * vb.x;
                if (std::abs (det) < 1e-6f) continue;
                Layout::Group g { { a, b, -1 }, 2, {} };
                g.inv[0] = vb.y / det;  g.inv[1] = -vb.x / det;
                g.inv[2] = -va.y / det; g.inv[3] = va.x / det;
                L.groups.push_back (g);
            }
            return;
        }

        std::vector<V3> pts;
        for (auto& s : L.speakers) pts.push_back (dirVec (s.az, s.el));
        L.virtuals.clear();
        if (maxEl < 70.0f) { pts.push_back ({ 0.0f, 0.0f, 1.0f });  L.virtuals.push_back ({}); }
        if (! below)       { pts.push_back ({ 0.0f, 0.0f, -1.0f }); L.virtuals.push_back ({}); }
        triangulate (L, pts);
    }

    // After triangulation: each virtual point shares its signal with the real speakers it touches.
    static void shareVirtuals (Layout& L)
    {
        const int ns = (int) L.speakers.size();
        for (int v = 0; v < (int) L.virtuals.size(); ++v)
        {
            std::set<int> nb;
            for (auto& g : L.groups)
            {
                bool has = false;
                for (int k = 0; k < g.n; ++k) if (g.idx[k] == ns + v) has = true;
                if (! has) continue;
                for (int k = 0; k < g.n; ++k) if (g.idx[k] < ns) nb.insert (g.idx[k]);
            }
            L.virtuals[(size_t) v].share.assign (nb.begin(), nb.end());
        }
    }

    static bool hasBelow (const Layout& L)
    {
        for (auto& s : L.speakers) if (s.el < -15.0f) return true;
        return false;
    }

    //==========================================================================
    // Panning
    // Raw VBAP gains over real + virtual points (unnormalised); returns group used.
    static int vbap (const Layout& L, V3 d, float* raw, int& hint)
    {
        auto solve = [&] (const Layout::Group& g, float* out)
        {
            if (g.n == 2)
            {
                out[0] = g.inv[0] * d.x + g.inv[1] * d.y;
                out[1] = g.inv[2] * d.x + g.inv[3] * d.y;
                out[2] = 0.0f;
            }
            else
            {
                out[0] = g.inv[0] * d.x + g.inv[1] * d.y + g.inv[2] * d.z;
                out[1] = g.inv[3] * d.x + g.inv[4] * d.y + g.inv[5] * d.z;
                out[2] = g.inv[6] * d.x + g.inv[7] * d.y + g.inv[8] * d.z;
            }
            return juce::jmin (out[0], out[1], g.n == 2 ? out[1] : out[2]);
        };
        const int ng = (int) L.groups.size();
        if (ng == 0) return -1;
        float t[3];
        if (hint >= 0 && hint < ng && solve (L.groups[(size_t) hint], t) >= -1e-4f)
        {
            for (int k = 0; k < 3; ++k) raw[k] = juce::jmax (0.0f, t[k]);
            return hint;
        }
        int best = 0;
        float bestMin = -1e9f;
        for (int gi = 0; gi < ng; ++gi)
        {
            const float m = solve (L.groups[(size_t) gi], t);
            if (m >= -1e-4f) { best = gi; bestMin = m; break; }
            if (m > bestMin) { bestMin = m; best = gi; }
        }
        solve (L.groups[(size_t) best], t);
        for (int k = 0; k < 3; ++k) raw[k] = juce::jmax (0.0f, t[k]);
        hint = best;
        return best;
    }

    static V3 panDirection (const Layout& L, float az, float el)
    {
        if (L.kind == Kind::speakers && ! L.flat && ! hasBelow (L)) el = juce::jmax (el, 0.0f);
        return dirVec (az, el);
    }

    void Layout::diffuse (float* g) const
    {
        if (kind == Kind::ambisonics)
        {
            for (int b = 0; b < buses; ++b) g[b] = 0.0f;
            g[0] = 1.0f;
            return;
        }
        const float v = 1.0f / std::sqrt ((float) juce::jmax (1, buses));
        for (int b = 0; b < buses; ++b) g[b] = v;
    }

    void Layout::sparse (float az, float el, SparseGains& s, int& hint) const
    {
        s.n = 0;
        if (kind == Kind::ambisonics) return;
        if (kind == Kind::stereo)
        {
            const float p = juce::jlimit (-1.0f, 1.0f, std::sin (rad (az)) * std::cos (rad (el)));
            const float a = (p + 1.0f) * pi * 0.25f;
            s.n = 2; s.idx[0] = 0; s.idx[1] = 1; s.g[0] = std::cos (a); s.g[1] = std::sin (a);
            return;
        }
        const V3 d = panDirection (*this, az, el);
        float raw[3];
        const int gi = vbap (*this, flat ? V3 { d.x, d.y, 0.0f } : d, raw, hint);
        if (gi < 0) return;
        const auto& g = groups[(size_t) gi];
        const int ns = (int) speakers.size();
        float e = 0.0f;
        for (int k = 0; k < g.n; ++k) e += raw[k] * raw[k];
        const float norm = e > 1e-12f ? 1.0f / std::sqrt (e) : 0.0f;

        auto add = [&s] (int idx, float energy)
        {
            for (int i = 0; i < s.n; ++i) if (s.idx[i] == idx) { s.g[i] = std::sqrt (s.g[i] * s.g[i] + energy); return true; }
            if (s.n >= maxSparse) return false;
            s.idx[s.n] = idx; s.g[s.n] = std::sqrt (energy); ++s.n;
            return true;
        };
        float lost = 0.0f;
        for (int k = 0; k < g.n; ++k)
        {
            const float gk = raw[k] * norm;
            const int p = g.idx[k];
            if (p < ns) { add (p, gk * gk); continue; }
            const auto& share = virtuals[(size_t) (p - ns)].share;
            if (share.empty() || (int) share.size() > maxSparse - 3) { lost += gk * gk; continue; }
            const float each = gk * gk / (float) share.size();
            for (int r : share) if (! add (r, each)) lost += each;
        }
        if (lost > 0.0f)
        {
            // give the energy of a virtual point we could not share out to the real speakers present
            float have = 0.0f;
            for (int i = 0; i < s.n; ++i) have += s.g[i] * s.g[i];
            if (have > 1e-9f)
            {
                const float k = std::sqrt ((have + lost) / have);
                for (int i = 0; i < s.n; ++i) s.g[i] *= k;
            }
        }
        // flat layouts: sound overhead (or below) spreads to every speaker
        if (flat && kind == Kind::speakers)
        {
            const float w = std::abs (std::sin (rad (el)));
            if (w > 0.001f)
            {
                SparseGains dir = s;
                s.n = 0;
                const float diff = w * w / (float) juce::jmax (1, ns);
                const float a = 1.0f - w * w;
                float e2[maxBuses];
                int order[maxBuses];
                for (int i = 0; i < ns; ++i) { e2[i] = diff; order[i] = i; }
                for (int i = 0; i < dir.n; ++i) e2[dir.idx[i]] += a * dir.g[i] * dir.g[i];
                // keep the biggest maxSparse contributions (no allocation: runs on the audio thread)
                std::partial_sort (order, order + juce::jmin (ns, maxSparse), order + ns,
                                   [&] (int x, int y) { return e2[x] > e2[y]; });
                float kept = 0.0f;
                for (int i = 0; i < juce::jmin (ns, maxSparse); ++i) kept += e2[order[i]];
                const float sc = kept > 1e-9f ? 1.0f / kept : 0.0f;
                for (int i = 0; i < juce::jmin (ns, maxSparse); ++i)
                {
                    s.idx[s.n] = order[i];
                    s.g[s.n] = std::sqrt (e2[order[i]] * sc);
                    ++s.n;
                }
            }
        }
    }

    void Layout::gains (float az, float el, float focus, float* out) const
    {
        focus = juce::jlimit (0.0f, 1.0f, focus);
        if (kind == Kind::ambisonics)
        {
            sphericalHarmonics (order, az, el, out);
            for (int b = 1; b < buses; ++b) out[b] *= focus;
            return;
        }
        for (int b = 0; b < buses; ++b) out[b] = 0.0f;
        SparseGains s;
        int hint = -1;
        // full precision for single sources: no limit on shared virtual points
        if (kind == Kind::speakers && ! flat && ! virtuals.empty())
        {
            const V3 d = panDirection (*this, az, el);
            float raw[3];
            const int gi = vbap (*this, d, raw, hint);
            if (gi >= 0)
            {
                const auto& g = groups[(size_t) gi];
                const int ns = (int) speakers.size();
                float e = 0.0f;
                for (int k = 0; k < g.n; ++k) e += raw[k] * raw[k];
                const float norm = e > 1e-12f ? 1.0f / std::sqrt (e) : 0.0f;
                float e2[maxBuses] {};
                for (int k = 0; k < g.n; ++k)
                {
                    const float gk = raw[k] * norm;
                    const int p = g.idx[k];
                    if (p < ns) e2[p] += gk * gk;
                    else
                    {
                        const auto& share = virtuals[(size_t) (p - ns)].share;
                        for (int r : share) e2[r] += gk * gk / (float) share.size();
                    }
                }
                for (int b = 0; b < ns; ++b) out[b] = std::sqrt (e2[b]);
            }
        }
        else
        {
            sparse (az, el, s, hint);
            for (int i = 0; i < s.n; ++i) out[s.idx[i]] = s.g[i];
        }
        if (focus < 0.999f)
        {
            const float diff = 1.0f / (float) juce::jmax (1, buses);
            for (int b = 0; b < buses; ++b)
                out[b] = std::sqrt (focus * out[b] * out[b] + (1.0f - focus) * diff);
        }
    }

    std::string Layout::channelOrder() const
    {
        if (kind == Kind::ambisonics) return "AmbiX: ACN channel order, SN3D normalisation.\nChannel 1 = W, 2 = Y, 3 = Z, 4 = X, then higher orders.";
        if (kind == Kind::binaural)   return "1 = left ear, 2 = right ear";
        // named speakers (stereo, surround, custom names): list them
        bool numbered = true;
        for (size_t i = 0; i < speakers.size(); ++i)
            if (speakers[i].name != std::to_string (busChannel[i] + 1)) numbered = false;
        auto fmt = [] (float v) { char b[32]; std::snprintf (b, sizeof b, "%.1f", v); return std::string (b); };
        std::string s;
        if (! numbered)
        {
            std::vector<std::string> names ((size_t) outChannels, "-");
            for (size_t i = 0; i < speakers.size(); ++i)
                if (busChannel[i] >= 0 && busChannel[i] < outChannels) names[(size_t) busChannel[i]] = speakers[i].name;
            if (lfeChannel >= 0 && lfeChannel < outChannels) names[(size_t) lfeChannel] = "LFE";
            for (int c = 0; c < outChannels; ++c) s += std::to_string (c + 1) + " " + names[(size_t) c] + (c + 1 < outChannels ? "   " : "");
            return s;
        }
        // numbered rings: one line per height ring
        size_t i = 0;
        while (i < speakers.size())
        {
            size_t j = i;
            while (j + 1 < speakers.size() && std::abs (speakers[j + 1].el - speakers[i].el) < 1.0f && busChannel[j + 1] == busChannel[j] + 1) ++j;
            s += "Channels " + std::to_string (busChannel[i] + 1) + " to " + std::to_string (busChannel[j] + 1)
               + ": height " + fmt (speakers[i].el) + ", from " + fmt (speakers[i].az) + " clockwise\n";
            i = j + 1;
            if (s.size() > 900) { s += "..."; break; }
        }
        return s;
    }

    //==========================================================================
    void sphericalHarmonics (int order, float azDeg, float elDeg, float* out)
    {
        order = juce::jlimit (0, 7, order);
        const double phi = -rad (azDeg);           // AmbiX azimuth: counter-clockwise
        const double x = std::sin ((double) rad (elDeg)), c = std::cos ((double) rad (elDeg));
        double P[8][8] {};
        for (int m = 0; m <= order; ++m)
        {
            double pmm = 1.0;                       // (2m-1)!! c^m, no Condon-Shortley phase
            for (int k = 1; k <= m; ++k) pmm *= (2.0 * k - 1.0) * c;
            P[m][m] = pmm;
            if (m + 1 <= order) P[m + 1][m] = x * (2.0 * m + 1.0) * pmm;
            for (int l = m + 2; l <= order; ++l)
                P[l][m] = ((2.0 * l - 1.0) * x * P[l - 1][m] - (l + m - 1.0) * P[l - 2][m]) / (double) (l - m);
        }
        static const std::array<double, 16> fact = [] { std::array<double, 16> f {}; f[0] = 1.0; for (int i = 1; i < 16; ++i) f[(size_t) i] = f[(size_t) i - 1] * i; return f; }();
        for (int l = 0; l <= order; ++l)
            for (int m = -l; m <= l; ++m)
            {
                const int am = std::abs (m);
                const double N = std::sqrt ((am == 0 ? 1.0 : 2.0) * fact[(size_t) (l - am)] / fact[(size_t) (l + am)]);
                const double trig = m >= 0 ? std::cos (am * phi) : std::sin (am * phi);
                out[l * (l + 1) + m] = (float) (N * P[l][am] * trig);
            }
    }

    //==========================================================================
    static std::vector<Speaker> ring (int n, bool frontCentre, float el = 0.0f, int firstChannel = 0)
    {
        std::vector<Speaker> v;
        for (int k = 0; k < n; ++k)
        {
            Speaker s;
            // channel 1 straight ahead, or the first pair either side of the front; clockwise
            float a = frontCentre ? 360.0f * (float) k / (float) n : 360.0f * ((float) k - 0.5f) / (float) n;
            a = std::fmod (a + 540.0f, 360.0f) - 180.0f;
            s.az = a; s.el = el; s.channel = firstChannel + k;
            s.name = std::to_string (firstChannel + k + 1);
            v.push_back (s);
        }
        return v;
    }

    static std::vector<Speaker> bed (int preset, int& lfe)
    {
        struct D { const char* n; float az, el; };
        std::vector<D> d { { "L", -30, 0 }, { "R", 30, 0 }, { "C", 0, 0 }, { "LFE", 0, 0 } };
        const bool sevenOne = preset == 1 || preset == 3 || preset == 4;
        if (sevenOne) { d.push_back ({ "Lss", -90, 0 }); d.push_back ({ "Rss", 90, 0 }); d.push_back ({ "Lrs", -150, 0 }); d.push_back ({ "Rrs", 150, 0 }); }
        else          { d.push_back ({ "Ls", -110, 0 }); d.push_back ({ "Rs", 110, 0 }); }
        if (preset == 4) { d.push_back ({ "Lw", -60, 0 }); d.push_back ({ "Rw", 60, 0 }); }
        if (preset >= 2)
        {
            d.push_back ({ "Ltf", -45, 45 }); d.push_back ({ "Rtf", 45, 45 });
            if (preset == 4) { d.push_back ({ "Ltm", -90, 45 }); d.push_back ({ "Rtm", 90, 45 }); }
            d.push_back ({ "Ltr", -135, 45 }); d.push_back ({ "Rtr", 135, 45 });
        }
        std::vector<Speaker> v;
        lfe = -1;
        for (int i = 0; i < (int) d.size(); ++i)
        {
            if (std::string (d[(size_t) i].n) == "LFE") { lfe = i; continue; }
            Speaker s; s.az = d[(size_t) i].az; s.el = d[(size_t) i].el; s.channel = i; s.name = d[(size_t) i].n;
            v.push_back (s);
        }
        return v;
    }

    static std::shared_ptr<Layout> fromSpeakers (Kind kind, const std::string& name, std::vector<Speaker> sp, int outCh, int lfe)
    {
        auto L = std::make_shared<Layout>();
        L->kind = kind; L->name = name; L->outChannels = outCh; L->lfeChannel = lfe;
        L->speakers = std::move (sp);
        for (auto& s : L->speakers) L->busChannel.push_back (s.channel);
        finishSpeakerLayout (*L);
        shareVirtuals (*L);
        L->channelDelaySec.assign ((size_t) outCh, 0.0f);
        L->channelGain.assign ((size_t) outCh, 1.0f);
        return L;
    }

    std::shared_ptr<const Layout> build (int c, bool frontCentre)
    {
        c = juce::jlimit (0, numOutputChoices - 1, c);
        const std::string name = outputNames[c];
        if (c == 0)
        {
            auto L = std::make_shared<Layout>();
            L->kind = Kind::stereo; L->name = name; L->outChannels = 2; L->buses = 2;
            Speaker l; l.az = -30; l.channel = 0; l.name = "L";
            Speaker r; r.az = 30;  r.channel = 1; r.name = "R";
            L->speakers = { l, r }; L->busChannel = { 0, 1 };
            L->channelDelaySec.assign (2, 0.0f); L->channelGain.assign (2, 1.0f);
            return L;
        }
        if (c == 1)
        {
            auto sp = fibonacciSphere (32);
            auto L = fromSpeakers (Kind::binaural, name, sp, 2, -1);
            for (auto& b : L->busChannel) b = -1;   // virtual speakers: rendered by the head model
            return L;
        }
        if (c <= 11)
        {
            const int n = ringSizes[c - 2];
            return fromSpeakers (Kind::speakers, name, ring (n, frontCentre), n, -1);
        }
        if (c <= 16)
        {
            int lfe = -1;
            auto sp = bed (c - 12, lfe);
            return fromSpeakers (Kind::speakers, name, sp, channelsFor (c), lfe);
        }
        if (c == 17 || c == 18)
        {
            const int n0 = c == 17 ? 16 : 32, n1 = c == 17 ? 8 : 20, n2 = c == 17 ? 4 : 12;
            const float e1 = c == 17 ? 35.0f : 30.0f, e2 = c == 17 ? 65.0f : 60.0f;
            auto sp = ring (n0, frontCentre, 0.0f, 0);
            auto r1 = ring (n1, frontCentre, e1, n0);
            auto r2 = ring (n2, frontCentre, e2, n0 + n1);
            sp.insert (sp.end(), r1.begin(), r1.end());
            sp.insert (sp.end(), r2.begin(), r2.end());
            return fromSpeakers (Kind::speakers, name, sp, n0 + n1 + n2, -1);
        }
        if (c == 19) return fromSpeakers (Kind::speakers, name, fibonacciSphere (64), 64, -1);
        if (c <= 26)
        {
            auto L = std::make_shared<Layout>();
            L->kind = Kind::ambisonics; L->name = name; L->order = c - 19;
            L->buses = L->outChannels = (L->order + 1) * (L->order + 1);
            L->channelDelaySec.assign ((size_t) L->outChannels, 0.0f);
            L->channelGain.assign ((size_t) L->outChannels, 1.0f);
            return L;
        }
        return {};   // custom: buildCustom
    }

    std::shared_ptr<const Layout> buildCustom (const std::vector<Speaker>& in, const std::string& name, std::string& error)
    {
        std::vector<Speaker> real, imag;
        int lfe = -1, maxCh = -1;
        std::set<int> used;
        for (auto s : in)
        {
            if (! std::isfinite (s.az) || ! std::isfinite (s.el) || ! std::isfinite (s.distance) || ! std::isfinite (s.trimDb))
            { error = "A speaker has an invalid number."; return {}; }
            s.el = juce::jlimit (-90.0f, 90.0f, s.el);
            s.az = std::fmod (s.az + 540.0f, 360.0f) - 180.0f;
            s.distance = juce::jlimit (0.1f, 100.0f, s.distance);
            s.trimDb = juce::jlimit (-24.0f, 12.0f, s.trimDb);
            if (! std::isfinite (s.delayMs)) s.delayMs = -1.0f;
            if (s.delayMs >= 0.0f) s.delayMs = juce::jmin (300.0f, s.delayMs);
            if (s.imaginary) { imag.push_back (s); continue; }
            if (s.channel < 0 || s.channel >= maxChannels) { error = "Channel numbers must be between 1 and 64."; return {}; }
            if (! used.insert (s.channel).second) { error = "Two speakers use channel " + std::to_string (s.channel + 1) + "."; return {}; }
            maxCh = juce::jmax (maxCh, s.channel);
            if (s.lfe) { lfe = s.channel; continue; }
            if (s.name.empty()) s.name = std::to_string (s.channel + 1);
            real.push_back (s);
        }
        if (real.size() < 2) { error = "A layout needs at least 2 speakers (LFE and imaginary ones not counted)."; return {}; }
        if (imag.size() > 8) { error = "At most 8 imaginary speakers."; return {}; }

        auto L = std::make_shared<Layout>();
        L->kind = Kind::speakers; L->name = name.empty() ? "Custom" : name;
        L->outChannels = maxCh + 1; L->lfeChannel = lfe;
        L->speakers = real;
        for (auto& s : real) L->busChannel.push_back (s.channel);

        // imaginary speakers become virtual points (like the automatic zenith / nadir ones)
        bool height = false;
        for (auto& s : real) if (std::abs (s.el) > 5.0f) height = true;
        if (! imag.empty() && ! height)
        {
            // a flat layout with imaginary speakers is still flat: ignore them
            imag.clear();
        }
        if (imag.empty()) finishSpeakerLayout (*L);
        else
        {
            L->flat = false;
            L->buses = (int) real.size();
            std::vector<V3> pts;
            for (auto& s : real) pts.push_back (dirVec (s.az, s.el));
            for (auto& s : imag) { pts.push_back (dirVec (s.az, s.el)); L->virtuals.push_back ({}); }
            bool hasTop = false, hasBottom = false;
            for (auto& s : in) { if (s.el >= 70.0f) hasTop = true; if (s.el <= -15.0f) hasBottom = true; }
            if (! hasTop)    { pts.push_back ({ 0, 0, 1 });  L->virtuals.push_back ({}); }
            if (! hasBottom) { pts.push_back ({ 0, 0, -1 }); L->virtuals.push_back ({}); }
            triangulate (*L, pts);
        }
        shareVirtuals (*L);
        if (L->groups.empty()) { error = "Could not find speaker groups for this layout."; return {}; }

        // delay / gain alignment: automatic (to the farthest speaker) or manual (the delay and trim
        // given for each speaker, as soon as one speaker has a delay)
        bool manual = false;
        for (auto& s : real) if (s.delayMs >= 0.0f) manual = true;
        float far = 0.0f;
        for (auto& s : real) far = juce::jmax (far, s.distance);
        L->channelDelaySec.assign ((size_t) L->outChannels, 0.0f);
        L->channelGain.assign ((size_t) L->outChannels, 1.0f);
        for (auto& s : real)
        {
            const float trim = std::pow (10.0f, s.trimDb / 20.0f);
            if (manual)
            {
                L->channelDelaySec[(size_t) s.channel] = juce::jmax (0.0f, s.delayMs) * 0.001f;
                L->channelGain[(size_t) s.channel] = trim;
            }
            else
            {
                L->channelDelaySec[(size_t) s.channel] = (far - s.distance) / 343.0f;
                L->channelGain[(size_t) s.channel] = s.distance / far * trim;
            }
        }
        return L;
    }

    //==========================================================================
    bool parseLayoutJson (const std::string& text, std::vector<Speaker>& out, std::string& name, std::string& error)
    {
        out.clear();
        if (text.size() > 1000000) { error = "The file is too big for a speaker layout."; return false; }
        juce::var root;
        auto res = juce::JSON::parse (juce::String (text), root);
        if (res.failed()) { error = "Not a JSON file: " + res.getErrorMessage().toStdString(); return false; }

        auto num = [] (const juce::var& v, const char* k, float def)
        {
            const auto x = v.getProperty (k, def);
            return (x.isDouble() || x.isInt() || x.isInt64()) ? (float) (double) x : def;
        };
        juce::var list;
        bool iem = false;
        if (auto* o = root.getDynamicObject())
        {
            name = root.getProperty ("name", "").toString().substring (0, 60).toStdString();
            if (o->hasProperty ("speakers")) list = root["speakers"];
            else if (o->hasProperty ("LoudspeakerLayout"))
            {
                iem = true;
                auto ll = root["LoudspeakerLayout"];
                if (name.empty()) name = ll.getProperty ("Name", "").toString().substring (0, 60).toStdString();
                list = ll["Loudspeakers"];
            }
        }
        if (! list.isArray()) { error = "No speaker list found (expected \"speakers\" or IEM \"LoudspeakerLayout\")."; return false; }
        if (list.size() > 80) { error = "Too many speakers (64 at most, plus 8 imaginary)."; return false; }
        for (int i = 0; i < list.size(); ++i)
        {
            const auto& v = list[i];
            Speaker s;
            if (iem)
            {
                s.az = -num (v, "Azimuth", 0.0f);          // IEM: counter-clockwise
                s.el = num (v, "Elevation", 0.0f);
                s.distance = num (v, "Radius", 1.0f);
                s.imaginary = (bool) v.getProperty ("IsImaginary", false);
                s.channel = (int) num (v, "Channel", (float) (i + 1)) - 1;
                const float gain = num (v, "Gain", 1.0f);
                s.trimDb = gain > 0.0f ? 20.0f * std::log10 (gain) : 0.0f;
            }
            else
            {
                s.az = num (v, "az", 0.0f);
                s.el = num (v, "el", 0.0f);
                s.distance = num (v, "distance", 1.0f);
                s.trimDb = num (v, "trim", 0.0f);
                s.lfe = (bool) v.getProperty ("lfe", false);
                s.imaginary = (bool) v.getProperty ("imaginary", false);
                s.channel = (int) num (v, "channel", (float) (i + 1)) - 1;
                s.delayMs = num (v, "delay_ms", -1.0f);
                s.name = v.getProperty ("name", "").toString().substring (0, 20).toStdString();
            }
            out.push_back (s);
        }
        return true;
    }

    std::string layoutToJson (const std::vector<Speaker>& sp, const std::string& name)
    {
        juce::Array<juce::var> arr;
        for (auto& s : sp)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("channel", s.channel + 1);
            o->setProperty ("az", s.az); o->setProperty ("el", s.el);
            o->setProperty ("distance", s.distance); o->setProperty ("trim", s.trimDb);
            if (s.lfe) o->setProperty ("lfe", true);
            if (s.imaginary) o->setProperty ("imaginary", true);
            if (s.delayMs >= 0.0f) o->setProperty ("delay_ms", s.delayMs);
            if (! s.name.empty()) o->setProperty ("name", juce::String (s.name));
            arr.add (juce::var (o));
        }
        auto* root = new juce::DynamicObject();
        root->setProperty ("name", juce::String (name));
        root->setProperty ("speakers", arr);
        return juce::JSON::toString (juce::var (root)).toStdString();
    }
}
