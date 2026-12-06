// One plain sentence per control: shown in the hint bar and read by screen readers.
#pragma once
#include <juce_core/juce_core.h>
#include <map>

namespace migrui
{
inline juce::String describe (const juce::String& id)
{
    static const std::map<juce::String, juce::String> d
    {
        { "az",            "Direction of the sound around you. 0 is in front, positive is to the right, 180 is behind." },
        { "el",            "Height of the sound. Positive is above you, negative below." },
        { "dist",          "How far away the sound is, in metres. Far sounds are quieter, darker and arrive later." },
        { "width",         "Makes the sound bigger: it spreads over this angle instead of coming from one point." },
        { "focus",         "How sharp the direction is. Low focus makes the sound come from everywhere." },
        { "nearField",     "Adds low end when the sound comes closer than one metre, like a voice close to your ear." },
        { "leadOn",        "With the swarm on: also play your sound itself at the centre of the swarm." },
        { "leadDb",        "Level of your sound itself (the lead)." },
        { "pathMode",      "How the sound moves: Free (you place it), around you, passing by, a figure 8, wandering, or along a path you draw." },
        { "speed",         "Speed along the path, in metres per second. Faster movement gives a stronger Doppler effect." },
        { "pathSize",      "Size of the path in metres: length of a pass-by, size of the figure 8 or of the wandering area." },
        { "smoothing",     "How softly the sound follows your moves. Longer is smoother and slower." },
        { "reverse",       "Travels the path the other way." },
        { "sync",          "Locks one trip along the path to the song tempo. While the song plays, the movement repeats exactly." },
        { "syncDiv",       "How long one trip along the path takes when Sync is on." },
        { "loopDrawn",     "On: the drawn path is a closed loop. Off: it goes to the end and comes back." },
        { "doppler",       "Pitch goes up when the sound comes towards you and down when it goes away, like a passing car." },
        { "dopplerAmount", "How strong the Doppler effect is. 100 % is physically correct; less keeps the movement with less pitch change." },
        { "airAbs",        "Far sounds lose their highs, like in real air." },
        { "distLaw",       "How fast the level drops with distance. 1 is natural; 0 keeps the level whatever the distance." },
        { "occlusion",     "As if something stood between you and the sound: quieter and muffled." },
        { "roomSize",      "Size of the virtual room, in metres. Sets when the reflections arrive." },
        { "roomDecay",     "How long the room keeps ringing, in seconds." },
        { "roomDamp",      "Soft walls absorb the highs: high damping is dark, low damping is bright." },
        { "reflDb",        "Level of the first reflections from the walls, floor and ceiling. They help place the sound." },
        { "revDb",         "Level of the diffuse room tail." },
        { "swarmOn",       "Turns the swarm on: many copies of your sound fly around like a flock, a crowd or insects." },
        { "agents",        "How many sounds are in the swarm, up to 256." },
        { "spread",        "Size of the swarm, in metres." },
        { "swarmSpeed",    "How fast the members of the swarm fly." },
        { "cohesion",      "How much the members stay together." },
        { "separation",    "How much each member keeps its distance from the others." },
        { "alignment",     "How much the members fly in the same direction. High values make them move like one flock." },
        { "wander",        "Adds free, unpredictable movement to each member." },
        { "attract",       "How strongly the swarm follows its centre (the lead's position and path)." },
        { "height",        "0 keeps the swarm on one level, 100 % lets it spread up and down." },
        { "pitchJitter",   "Each member is detuned by up to this many cents. Small values thicken, large values scatter." },
        { "timeSpread",    "Each member plays your sound a little later, up to this time: copies stop sounding identical." },
        { "levelSpread",   "Some members are quieter than others, by up to this many dB." },
        { "density",       "How many members are sounding at a given moment. Low density gives sparse calls and drops." },
        { "grainMs",       "Length of each call or grain, when Density is below 100 % or the source is Grains." },
        { "swarmSource",   "Live input: each member plays your sound as it comes. Grains: members pick short pieces from the last seconds." },
        { "agentDoppler",  "Each member gets its own Doppler pitch as it flies. Off saves some CPU." },
        { "seed",          "Picks a different fixed swarm. The same seed always behaves the same." },
        { "swarmDb",       "Level of the whole swarm. It is already balanced for the number of members." },
        { "output",        "Output format: stereo, binaural for headphones, rings, 5.1 to 9.1.6, domes, Ambisonics up to 7th order (64 channels), or your own layout." },
        { "frontCentre",   "Rings and domes: on, channel 1 is straight ahead; off, channels 1 and 2 are either side of the front." },
        { "lfe",           "Surround formats: also send the low end of everything to the LFE channel." },
        { "outDb",         "Output level, before the safety stage." },
        { "ceiling",       "The output never goes above this peak level." },
        { "softClip",      "Rounds off peaks near the ceiling instead of cutting them hard." },
        { "dcBlock",       "Removes inaudible offset that can harm speakers." },
        { "muteMismatch",  "If the track has fewer channels than the format needs, stay silent instead of playing only the first channels." },
        { "fadeIn",        "Fades in over 0.3 s when the plugin starts or after a panic, so nothing pops." },
        { "cpuGuard",      "When the plugin uses more than this share of the time it has, the swarm plays fewer members until things calm down." },
        { "autoThin",      "Lets the CPU guard reduce the number of swarm members. Off: the swarm always plays every member." },
        { "scene",         "The scene seen from above. You are in the middle, front is up. Drag to move the sound, scroll for distance, Alt-drag for height." },
        { "elevation",     "The scene seen from the side. Drag up or down to set the height of the sound." },
        { "panic",         "Fades every output to silence, clears the room and the swarm, then fades back in." },
        { "meters",        "Level of each output channel." },
    };
    auto it = d.find (id);
    return it != d.end() ? it->second : juce::String();
}
} // namespace migrui
