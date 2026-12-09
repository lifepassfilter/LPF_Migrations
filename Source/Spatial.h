// Migrations (Life Pass Filter) — output formats from stereo to 64 channels.
//
// Directions are in degrees: azimuth 0 = front, positive = clockwise (to the right);
// elevation positive = up. Positions are in metres: x = right, y = front, z = up.
//
// A Layout is built once on the message thread and never changed afterwards, so the
// audio thread can read it without locks. Panning goes to "pan buses":
//  - speaker layouts (stereo, rings, beds, domes, custom): one bus per output channel;
//  - Ambisonics (AmbiX: ACN order, SN3D normalisation, orders 1 to 7): one bus per component;
//  - binaural: one bus per virtual speaker; the engine renders those through a head model.
#pragma once

#include <vector>
#include <string>
#include <memory>

namespace Spatial
{
    constexpr int maxChannels = 64;      // output channels
    constexpr int maxBuses    = 64;      // pan buses (binaural uses fewer)
    constexpr int maxSparse   = 16;      // non-zero gains in a sparse (VBAP) pan

    enum class Kind { stereo, binaural, speakers, ambisonics };

    struct Speaker
    {
        float az = 0.0f, el = 0.0f;
        bool  lfe = false;
        bool  imaginary = false;      // custom layouts: a virtual speaker whose signal is shared out
        int   channel = 0;            // output channel (0-based)
        float distance = 1.0f;        // metres (custom layouts: delay / gain compensation)
        float trimDb = 0.0f;
        float delayMs = -1.0f;        // custom layouts, manual compensation: this delay (< 0: automatic from distances)
        std::string name;
    };

    struct SparseGains
    {
        int   n = 0;
        int   idx[maxSparse] {};
        float g[maxSparse] {};
    };

    struct Layout
    {
        Kind kind = Kind::stereo;
        std::string name;
        int outChannels = 2;          // channels written to the host
        int buses = 2;                // pan buses
        int order = 0;                // Ambisonics

        // speaker layouts (and the binaural virtual speakers): bus b feeds channel busChannel[b]
        std::vector<Speaker> speakers;        // real (non-LFE, non-imaginary) speakers, one per bus
        std::vector<int> busChannel;
        int lfeChannel = -1;
        bool flat = true;                     // no height: pairwise panning around the circle

        // per output channel (custom layouts): delay and gain alignment
        std::vector<float> channelDelaySec, channelGain;

        // VBAP groups over the real speakers plus hidden virtual ones (zenith / nadir / imaginary)
        struct Group { int idx[3]; int n; float inv[9]; };
        std::vector<Group> groups;
        struct Virtual { std::vector<int> share; };   // virtual point -> real speakers sharing its signal
        std::vector<Virtual> virtuals;                // index = point - speakers.size()

        // Direction gains onto the pan buses, focus 1 = sharp, 0 = diffuse (everywhere).
        void gains (float az, float el, float focus, float* busGains) const;
        // Sparse version (speaker layouts and binaural only): at most maxSparse buses.
        void sparse (float az, float el, SparseGains&, int& groupHint) const;
        bool isSparse() const { return kind != Kind::ambisonics; }
        // Diffuse gain for each bus (equal energy everywhere).
        void diffuse (float* busGains) const;

        std::string channelOrder() const;     // human readable list, for the UI
    };

    // ---- Output choices (the "output" parameter) --------------------------------------------
    extern const char* const outputNames[];
    constexpr int numOutputChoices = 28;
    constexpr int outputCustom = numOutputChoices - 1;
    int channelsFor (int outputChoice);           // 0 for Custom (depends on the file)

    // Builds a layout. Call on the message thread (3D layouts triangulate, which takes a moment).
    std::shared_ptr<const Layout> build (int outputChoice, bool frontCentre);
    // Custom layout from speakers (channel numbers in Speaker::channel). Returns null and fills
    // `error` when the list is not usable.
    std::shared_ptr<const Layout> buildCustom (const std::vector<Speaker>&, const std::string& name, std::string& error);
    // Parses a layout file: Migrations JSON ({"speakers":[{"az","el","lfe","distance","trim","channel"}]})
    // or an IEM AllRADecoder / SimpleDecoder layout ({"LoudspeakerLayout":{"Loudspeakers":[...]}}).
    bool parseLayoutJson (const std::string& text, std::vector<Speaker>&, std::string& name, std::string& error);
    std::string layoutToJson (const std::vector<Speaker>&, const std::string& name);

    // Real spherical harmonics, AmbiX (ACN / SN3D), up to `order` (<= 7): (order+1)^2 values.
    void sphericalHarmonics (int order, float az, float el, float* out);

    // Evenly spread directions on the sphere (Fibonacci spiral).
    std::vector<Speaker> fibonacciSphere (int n, float minEl = -90.0f);

    // Helpers
    void toDirection (float x, float y, float z, float& az, float& el, float& dist);
    void toXYZ (float az, float el, float dist, float& x, float& y, float& z);
}
