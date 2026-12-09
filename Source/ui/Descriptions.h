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
        { "az",            "Direction of the formation centre's path around you, when the centre is on the path. 0 is in front, positive is to the right." },
        { "el",            "Height of the formation centre's path. Positive is above you, negative below." },
        { "dist",          "Distance of the formation centre's path, in metres." },
        { "srcin",         "Which input this source plays: one input, a stereo pair, or the mix of all inputs. Off frees the source." },
        { "srclvl",        "Level of this source." },
        { "srcmute",       "Silences this source." },
        { "srcsolo",       "Plays only the soloed sources." },
        { "srcfollow",     "On: the source takes its place in the formation. Off: it uses its own position and path below." },
        { "srcoff",        "Turns this source's place in the formation around the centre, in degrees. You can also drag it in the scene." },
        { "srcwidth",      "Makes the source bigger: it spreads over this angle (a stereo pair: left and right this far apart)." },
        { "srcaz",         "Direction of this source when it does not follow the formation. 0 is in front, positive is to the right." },
        { "srcel",         "Height of this source when it does not follow the formation." },
        { "srcdist",       "Distance of this source when it does not follow the formation, in metres." },
        { "srcpath",       "How this source moves when it does not follow the formation: placed, around you, passing by, figure 8, wandering or drawn." },
        { "srcspeed",      "Speed of this source along its own path, in metres per second." },
        { "formation",     "How the sources move together: a circle, a line, a grid, a random swarm, or Off (each source on its own)." },
        { "formCentre",    "Around you: the formation is centred on you. On the path: its centre follows the path set below." },
        { "formRadius",    "Size of the formation, in metres." },
        { "formRotate",    "How fast the formation turns, in turns per second. Negative turns the other way." },
        { "formSpread",    "Circle: 100 % shares the whole circle, less gathers the sources on an arc in front. Line and grid: how wide." },
        { "formHeight",    "Tilts the formation up or down, as seen from its centre." },
        { "formWobble",    "Adds a slow, free drift to each source's place." },
        { "swarmLayout",   "Flock: agents fly around the formation centre. Stadium: agents sit on the tiers of a stadium around you." },
        { "stadiumSize",   "Length of the stadium, in metres. Bigger stadiums sound wider, later and darker." },
        { "tiers",         "How many rows of stands rise around the pitch." },
        { "listenerPos",   "Where you are: on the pitch, in the middle, or in the stands, among the crowd." },
        { "mass",          "Adds thousands more people as a diffuse roar: long overlapping readings of the input, taken where it has sound." },
        { "swell",         "The crowd rises and falls by itself, slowly." },
        { "swellSec",      "How long a swell of the crowd takes, in seconds." },
        { "wave",          "A wave of excitement runs round the stadium, once every 8 seconds." },
        { "chant",         "Share of the crowd that sings together: less detune and delay, more unison." },
        { "focus",         "How sharp the direction is. Low focus makes the sound come from everywhere." },
        { "nearField",     "Adds low end when the sound comes closer than one metre, like a voice close to your ear." },
        { "leadOn",        "With the swarm on: also hear the sources themselves, not only the swarm." },
        { "leadDb",        "Level of the sources themselves (the formation). It does not change the swarm: you hear it when Hear the sources is on, or with the swarm off." },
        { "pathMode",      "How the formation centre moves when it is on the path: placed, around you, passing by, figure 8, wandering, drawn, or a gesture you record with the mouse." },
        { "speed",         "Speed along the path, in metres per second. Faster movement gives a stronger Doppler effect." },
        { "pathSize",      "Size of the path in metres: length of a pass-by, size of the figure 8 or of the wandering area." },
        { "smoothing",     "How softly the sound follows your moves. Longer is smoother and slower." },
        { "reverse",       "Travels the path the other way." },
        { "sync",          "Speeds in bars instead of metres per second: paths and the formation turn follow the host tempo and repeat exactly with the song." },
        { "syncDiv",       "How many bars one trip along the path takes, when speeds are in bars." },
        { "formTurnBars",  "One turn of the formation every N bars, when speeds are in bars (Reverse turns the other way). Off: no turn." },
        { "gestStart",     "When a recording starts: as soon as you click, or when the host starts playing (the gesture is then tied to the song position)." },
        { "gestLoop",      "Plays the gesture again and again. Off: it plays once and stays at its end." },
        { "gestPingPong",  "Plays the gesture forwards, then backwards." },
        { "gestSnap",      "Stretches the gesture to a whole number of bars, so it loops on the bar line." },
        { "gestSmooth",    "Smooths the small shakes of the hand." },
        { "gestRate",      "Plays the gesture faster or slower than it was recorded." },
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
        { "swarmSource",   "How each voice of the swarm reads your sources. Live: everyone says the same words, slightly late and detuned. Grains: each voice picks another moment of the last seconds, so they say different words (crowd)." },
        { "agentDoppler",  "Each member gets its own Doppler pitch as it flies. Off saves some CPU." },
        { "swarmMode",     "Mixed: one flock that mixes all the sources and follows them, each voice leaning towards the source it copies. Per source: each source has its own swarm round it (or its own part of the stands)." },
        { "srcswShare",    "How many of the swarm's voices copy this source (per source: the size of its swarm, or of its part of the stands)." },
        { "srcswDb",       "Level of this source's voices in the swarm." },
        { "dopplerRange",  "Safe keeps the Doppler pitch between x0.25 and x4. Wild lets it go from x0.05 to x20: extreme glides and fold-overs at very high speeds (the limiter still protects the output)." },
        { "lfo_shape",     "The LFO's wave: sine, triangle, saws, square, random steps (sample and hold) or a smooth random drift." },
        { "lfo_rate",      "How fast the LFO turns, from 0.01 Hz (very slow) to 150 Hz (audio rate: the movement becomes a texture)." },
        { "lfo_sync",      "Locks the LFO to the host tempo; its length is then set in bars." },
        { "lfo_div",       "How long one LFO cycle lasts, in bars, when synced." },
        { "lfo_phase",     "Where in its cycle the LFO starts." },
        { "lfo_smooth",    "Rounds off the LFO's corners and jumps (square, random steps)." },
        { "lfo_rand",      "Makes the LFO's speed and depth wander a little, so it never repeats exactly." },
        { "lfo_bi",        "Bipolar: the LFO swings both ways around the setting. Off: it only adds." },
        { "lfo_retrig",    "Starts the LFO from its phase every time the host starts playing." },
        { "mod_lfo",       "Which LFO drives this slot (Off: the slot does nothing)." },
        { "mod_dest",      "What the slot moves: formation, centre path, swarm, sound, one source, or all the sources at once." },
        { "mod_amt",       "How much the LFO moves the destination: 100 % is its full swing (180 degrees for an azimuth, 20 m for a distance...). Negative turns it upside down." },
        { "mod_spread",    "For all sources: each source gets the LFO a little later, so they move one after the other (100 %: spread over one whole cycle)." },
        { "seed",          "Fixes the random draw of the swarm: places, delays, detunes, who speaks when. Same seed, same crowd at every render; change it for another variant." },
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
        { "scene",         "The scene seen from above. You are in the middle, front is up. Click a numbered source to select it, drag to move it, scroll for distance, Alt-drag for height." },
        { "elevation",     "The scene seen from the side. Drag up or down to set the height of the sound." },
        { "panic",         "Fades every output to silence, clears the room and the swarm, then fades back in." },
        { "meters",        "Level of each output channel." },
    };
    // per-source parameters ("s3lvl") share one sentence ("srclvl")
    juce::String key = id;
    if (id.length() > 2 && id[0] == 's' && juce::CharacterFunctions::isDigit (id[1]))
    {
        int k = 1;
        while (k < id.length() && juce::CharacterFunctions::isDigit (id[k])) ++k;
        key = "src" + id.substring (k);
    }
    // LFO and matrix parameters ("lfo3rate", "mod12amt") share one sentence per field
    for (auto prefix : { "lfo", "mod" })
        if (id.startsWith (prefix) && id.length() > 3 && juce::CharacterFunctions::isDigit (id[3]))
        {
            int k = 3;
            while (k < id.length() && juce::CharacterFunctions::isDigit (id[k])) ++k;
            key = juce::String (prefix) + "_" + id.substring (k);
        }
    auto it = d.find (key);
    return it != d.end() ? it->second : juce::String();
}
} // namespace migrui
