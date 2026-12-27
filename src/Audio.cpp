#include "Audio.hpp"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <numbers>

namespace snakecraft {
namespace {

constexpr int kRate = 48000;
constexpr int kFramesPerMs = kRate / 1000;
constexpr float kTau = std::numbers::pi_v<float> * 2.0f;

// A 90-second loop. Each bar has a bass note, four harp strings and eight
// melody slots in MIDI pitch numbers. Zero rests, -1 extends the prior note.
struct Chord {
    int bass;
    std::array<int, 4> harp;
};

struct Bar {
    Chord chord;
    std::array<int, 8> melody;
};

constexpr Chord C { 36, { 55, 60, 64, 74 } };
constexpr Chord COverE { 40, { 55, 60, 64, 72 } };
constexpr Chord Dm { 38, { 57, 60, 65, 74 } };
constexpr Chord Em { 40, { 55, 59, 62, 71 } };
constexpr Chord F { 41, { 57, 60, 64, 72 } };
constexpr Chord G { 43, { 55, 59, 62, 69 } };
constexpr Chord GOverB { 35, { 55, 59, 62, 67 } };
constexpr Chord Am { 45, { 57, 60, 64, 67 } };
constexpr Chord Bb { 34, { 53, 58, 62, 69 } };

constexpr Bar kScore[] {
    { F,      { 69, -1, 72, 76, -1, 74, 72,  0 } },
    { COverE, { 67, -1, 64,  0, 67, -1, 72,  0 } },
    { Dm,     { 69, -1, 65,  0, 69, 72, 74, -1 } },
    { G,      { 71, -1, -1,  0,  0, 67, 69, 71 } },
    { C,      { 72, -1, 74, 76, -1, 79, 76,  0 } },
    { GOverB, { 74, -1, 71, 67, -1,  0, 64, 67 } },
    { Am,     { 69, -1, -1,  0, 72, 71, 69, 67 } },
    { C,      { 64, -1, -1, -1,  0,  0, 67,  0 } },

    { F,      { 65, 69, 72,  0, 76, -1, 72, 69 } },
    { Em,     { 67, -1, 71, 72, -1, 71, 67,  0 } },
    { Bb,     { 65, 69, 70,  0, 74, -1, 72, 70 } },
    { G,      { 71, -1, 67, -1,  0,  0, 69, 71 } },
    { Am,     { 72, -1, 76, 79, -1, 76, 72,  0 } },
    { Em,     { 71, -1, 74, 79, -1, 74, 71,  0 } },
    { Dm,     { 74, -1, 72, 69,  0, 65, 64, 65 } },
    { G,      { 67, -1, -1, -1,  0,  0,  0,  0 } },

    { Am,     {  0,  0,  0,  0, 64, 67, 69, -1 } },
    { Em,     { 71, -1, -1, -1,  0,  0,  0,  0 } },
    { F,      {  0,  0,  0,  0, 65, 69, 72, -1 } },
    { C,      { 76, -1, -1, -1, -1,  0,  0,  0 } },
    { Dm,     {  0,  0,  0,  0, 74, -1, 69, 72 } },
    { Am,     { 71, -1, 69, -1, -1,  0,  0,  0 } },
    { Bb,     { 70, -1, 69, 65, -1, 62, 65, 69 } },
    { G,      { 67, -1, -1, -1,  0, 71, 74,  0 } },

    { F,      { 76, -1, -1, 74, 72, -1, 69, -1 } },
    { Em,     { 67, -1, 64,  0,  0, 71, 74, 76 } },
    { Dm,     { 74, -1, 72, 69, -1,  0, 65, 69 } },
    { G,      { 71, -1, -1,  0,  0,  0, 67, 71 } },
    { Am,     { 72, -1, 76, 79, -1, -1, 76, 72 } },
    { GOverB, { 74, -1, 71, 67, -1,  0,  0,  0 } },
    { F,      { 69, 72, 76,  0, 74, -1, 72, 69 } },
    { C,      { 72, -1, -1, -1, -1,  0,  0,  0 } }
};

// Survival uses a slower 96-second theme, with a quieter second pass.
constexpr Bar kWilderness[] {
    { C,      { 67, -1, 72,  0, 76, -1, -1,  0 } },
    { GOverB, {  0, 79, 74, -1,  0,  0, 71,  0 } },
    { Am,     { 72, -1, -1, 69, 67, -1, 64, -1 } },
    { F,      { 65, -1, -1, -1,  0,  0,  0,  0 } },
    { Dm,     {  0,  0, 65, 69, 74, -1, 72, -1 } },
    { Am,     { 69, -1, -1,  0,  0, 64, 67,  0 } },
    { F,      { 69, -1, 72, -1, 76, -1, 74, 72 } },
    { G,      { 74, -1, -1, -1, -1,  0,  0,  0 } },

    { C,      { 76, -1, -1, 72, 79, -1,  0,  0 } },
    { Em,     {  0, 74, 71, -1, 67, -1, -1,  0 } },
    { Am,     { 69, -1, 72, 76, -1,  0, 79, -1 } },
    { F,      { 77, -1, -1,  0,  0, 76, 72,  0 } },
    { Dm,     { 74, -1, -1, 69, 65, -1,  0,  0 } },
    { F,      {  0,  0, 69, 72, 76, -1, 74, -1 } },
    { G,      { 71, -1, 67, -1,  0,  0, 74, -1 } },
    { C,      { 72, -1, -1, -1,  0,  0,  0,  0 } }
};

enum class Wave { Flute, Bell, Bass, Noise, Air, Whistle, Howl, Rustle, Glass, Horn, Pad, Bow, Lute, Pipe, HandDrum };

float whiteNoise(std::uint32_t& state)
{
    state = 1664525u * state + 1013904223u;
    return static_cast<float>(state >> 8) / 8388608.0f - 1.0f;
}

float phaseStep(int pitch)
{
    return (440.0f * kTau / kRate) * std::exp2((pitch - 69) / 12.0f);
}

struct Voice {
    Wave wave;
    int age, length;
    float phase, step, slide, gain, pan;

    float sample(std::uint32_t& noise)
    {
        const float progress = static_cast<float>(age) / length;
        const float attack = std::min(1.0f, age / 180.0f);
        ++age;
        if (wave == Wave::Rustle) {
            // Use the pitch sweep as a moving low-pass cutoff for the breeze.
            phase += std::min(step, 1.0f) * (whiteNoise(noise) - phase);
        } else if (wave == Wave::Howl) {
            // Climb into the call, then let the pitch waver and fall away.
            const float vibrato = 0.013f * std::sin(age * (5.5f * kTau / kRate));
            phase += step * (0.58f + std::min(0.5f, 2.5f * progress) - 0.31f * progress + vibrato);
        } else {
            phase += step;
        }
        step += slide;
        if (phase >= kTau) {
            phase -= kTau;
        }

        float tone = 0.0f;
        switch (wave) {
        case Wave::Lute: {
            // The fingernail and upper partials die out before the soundboard.
            const float edge = 1.f / (1.f + .00036f * age);
            const float drift = age * (kTau * .55f / kRate);
            tone = .60f * std::sin(phase) + .19f * std::sin(2 * phase + drift)
                + edge * (.22f * std::sin(3 * phase) + .11f * std::sin(5 * phase + drift)
                    + .06f * std::sin(7 * phase) + .04f * edge * whiteNoise(noise));
            break;
        }
        case Wave::Pipe: {
            // A soft scoop at the start of a breath, with vibrato on held notes.
            const float air = std::min(1.f, age / 2340.f) * std::min(1.f, (1 - progress) * 4);
            const float vibrato = std::min(1.f, age / 16500.f) * std::sin(age * (5.1f * kTau / kRate));
            const float reed = phase + .31f * vibrato + .62f * (1 - air);
            tone = .76f * std::sin(reed) + .14f * std::sin(2 * reed)
                + .08f * air * std::sin(3 * reed) + .012f * whiteNoise(noise);
            return tone * gain * air;
        }
        case Wave::HandDrum: {
            // A struck skin relaxes rapidly. Its inharmonic modes need
            // unwrapped phase, otherwise every turn introduces a click.
            const float t = age * step;
            const float ring = t + 2.4f * t / (t + 4);
            const float tap = 1.f / (1.f + .0018f * age);
            tone = .72f * std::sin(ring) + .16f * std::sin(1.59f * ring)
                + tap * (.36f * std::sin(2.14f * ring) + .26f * whiteNoise(noise));
            break;
        }
        case Wave::Bow: {
            // Rosin on the attack, then a pair of slowly beating strings.
            float swell = std::min(1.f, age / 1824.f) * std::min(1.f, (1 - progress) * 5);
            float drift = age * (kTau * .72f / kRate);
            float bend = .15f * std::sin(age * (5.2f * kTau / kRate));
            float bow = phase + bend;
            tone = .61f * std::sin(bow) + .14f * std::sin(bow + drift)
                + .14f * std::sin(2 * bow - drift) + .073f * std::sin(3 * bow)
                + .036f * (1 - progress) * std::sin(5 * bow);
            return tone * gain * swell;
        }
        case Wave::Pad: {
            // Slow attack and a slight opposing phase drift between partials.
            float bloom = std::sin(progress * kTau * .5f);
            tone = .64f * std::sin(phase) + .22f * std::sin(phase + 4 * progress)
                + .14f * std::sin(2 * phase - 5 * progress);
            return tone * gain * bloom * bloom;
        }
        case Wave::Horn: {
            // A breathy attack blooms into a bright brass overtone.
            float swell = std::min(1.f, age / 3300.f) * std::min(1.f, (1 - progress) * 3);
            tone = .61f * std::sin(phase) + .25f * std::sin(2 * phase)
                + .14f * swell * std::sin(3 * phase);
            return tone * gain * swell;
        }
        case Wave::Glass:
            // A struck glass overtone softens into a sine as the note rings.
            tone = std::sin(phase + .63f * (1 - progress) * std::sin(3 * phase));
            break;
        case Wave::Flute:
            tone = 0.8f * std::sin(phase) + 0.2f * std::sin(3 * phase);
            break;
        case Wave::Bell:
            tone = 0.68f * std::sin(phase) + 0.22f * std::sin(2 * phase) + 0.1f * std::sin(4 * phase);
            break;
        case Wave::Bass:
            tone = 0.9f * std::sin(phase) - 0.1f * std::sin(3 * phase);
            break;
        case Wave::Noise:
            tone = whiteNoise(noise);
            break;
        case Wave::Air:
        case Wave::Howl:
            tone = 0.8f * std::sin(phase) + 0.16f * std::sin(2 * phase) + 0.04f * std::sin(3 * phase);
            return tone * gain * std::sin(progress * kTau / 2);
        case Wave::Whistle:
            return std::sin(phase) * gain * std::sin(progress * kTau / 2);
        case Wave::Rustle:
            return phase * gain * std::sin(progress * kTau / 2);
        }

        const float decay = wave == Wave::Flute ? 1 - progress * progress
                                                 : (1 - progress) * (1 - progress);
        return tone * gain * attack * decay;
    }
};

// Bounded, independent voice pools keep rapid mining from cutting off music.
// The audio callback never allocates or waits for the renderer.
template<std::size_t Capacity>
struct Voices {
    std::array<Voice, Capacity> voices {};
    std::size_t cursor = 0;
    std::uint32_t noise = 1;

    void note(Wave wave, int pitch, int ms, float gain,
              int delayMs = 0, float pan = 0, int endPitch = 0)
    {
        const float step = phaseStep(pitch);
        const int length = ms * kFramesPerMs;
        const float slide = endPitch ? (phaseStep(endPitch) - step) / length : 0;
        voices[cursor] = { wave, -delayMs * kFramesPerMs, length, 0, step, slide, gain, pan };
        cursor = (cursor + 1) % voices.size();
    }

    void mix(float& left, float& right, float volume)
    {
        for (auto& voice : voices) {
            if (voice.age < 0) {
                ++voice.age;
            } else if (voice.age < voice.length) {
                const float sample = voice.sample(noise) * volume;
                left += sample * (1 - voice.pan);
                right += sample * (1 + voice.pan);
            }
        }
    }
};

struct Wind {
    float high = 0, low = 0;

    float sample(float noise, float gust)
    {
        // Subtract two low-pass filters for soft, band-limited rustling.
        high += (0.045f + 0.025f * gust) * (noise - high);
        low += 0.009f * (high - low);
        return (high - low) * (0.058f + 0.032f * gust);
    }
};

// Six slow pulses to a bar. The little upward sixth at the end of the first
// phrase returns in the bass register at the wreck, then in glass at the city.
struct Ocean {
    Voices<40> music;
    Voices<12> bubbles;
    int step = 0, frames = 0, zone = 0, bubbleFrames = kRate;
    std::uint32_t seed = 377;
    float west = 0, east = 0;

    void sequence(int target)
    {
        struct Measure {
            Chord chord;
            std::array<int, 6> melody;
        };
        constexpr Measure score[] {
            { F,      { 72,  0, 69, 76,  0,  0 } },
            { COverE, { 74,  0,  0, 67,  0, 69 } },
            { Dm,     { 65,  0, 69, 72,  0, 74 } },
            { G,      { 67,  0,  0, 76,  0,  0 } },
            { Am,     { 72,  0, 69, 79,  0,  0 } },
            { Em,     { 76,  0, 74, 71,  0,  0 } },
            { F,      { 69,  0, 72,  0, 67, 69 } },
            { C,      { 64,  0,  0,  0,  0,  0 } },
            { Dm,     {  0,  0, 65, 72, 74,  0 } },
            { Am,     { 76,  0,  0, 72,  0,  0 } },
            { F,      {  0,  0, 69, 76, 77,  0 } },
            { G,      { 79,  0, 74,  0,  0,  0 } },
            { F,      { 72,  0, 69, 76,  0,  0 } },
            { Em,     { 74,  0, 71, 67,  0, 64 } },
            { Dm,     { 65,  0,  0, 74,  0, 69 } },
            { G,      { 67,  0,  0,  0,  0,  0 } },
        };
        constexpr int phrase = 6 * std::size(score);
        const auto& bar = score[(step % phrase) / 6];
        const auto& strings = bar.chord.harp;
        int beat = step % 6;
        if (!beat && target >= 0) zone = target;
        bool reprise = step >= phrase;
        int ms = zone == 0 ? 326 : zone == 1 ? 414 : 362;

        if (!beat) {
            music.note(Wave::Bass, bar.chord.bass, 7 * ms, .087f);
            music.note(Wave::Air, strings[0], 8 * ms, .039f, 0, -.38f);
            music.note(Wave::Air, strings[2], 7 * ms, .027f, ms / 2, .38f);
        }
        constexpr int order[] { 0, 1, 2, 3, 2, 1 };
        if (zone != 1 || beat % 2 == 0) {
            int string = order[reprise ? 5 - beat : beat];
            music.note(Wave::Bell, strings[string], 4 * ms, .032f, 25, beat % 2 ? .53f : -.53f);
        }
        if (int note = bar.melody[beat]) {
            if (zone == 1 || reprise) note -= 12;
            music.note(Wave::Glass, note, 6 * ms, .076f, 0, -.16f);
            music.note(Wave::Whistle, note, 4 * ms, .031f, ms * 3 / 2, .48f);
            if (zone == 2) music.note(Wave::Glass, note + 12, 5 * ms, .022f, ms * 3, -.46f);
        }
        step = (step + 1) % (phrase * 2);
        frames = ms * kFramesPerMs;
    }

    void mix(float& left, float& right, int target, float score, float effects)
    {
        if (frames == 0) sequence(target);
        --frames;
        music.mix(left, right, score);
        // Low-pass the current to a murmur. Little groups of air bubbles
        // drift from one side of the listener to the other.
        west += .009f * (whiteNoise(seed) - west);
        east += .009f * (whiteNoise(seed) - east);
        left += west * .087f * effects;
        right += east * .087f * effects;
        if (--bubbleFrames <= 0) {
            int pitch = 59 + int(8 * whiteNoise(seed));
            float pan = .72f * whiteNoise(seed);
            for (int i = 0; i < 5; ++i) {
                int p = pitch + 4 * i;
                bubbles.note(Wave::Whistle, p, 64 - 6 * i, .022f - i * .003f,
                    i * (99 + int(21 * whiteNoise(seed))), pan * (1 - .35f * i), p + 9);
            }
            bubbleFrames = int(kRate * (3.4f + 1.9f * whiteNoise(seed)));
        }
        bubbles.mix(left, right, effects);
    }
};

// The opening fifth rises into a wide horn call. Keep the same phrase in
// flight and combat, changing the rhythm and harmony on the next downbeat.
struct SkyScore {
    Voices<48> music;
    Wind west, east;
    std::uint32_t seed = 9181;
    int step = 0, frames = 0, mode = 0;
    float gust = 0, targetGust = 0;

    void sequence(int target)
    {
        constexpr Bar score[] {
            { C,      { 60, -1, 67, 72, -1, -1, 76, 74 } },
            { GOverB, { 71, -1, -1, 67, 74, -1,  0, 67 } },
            { Am,     { 69, -1, 72, 76, -1, 79, 76, -1 } },
            { F,      { 77, -1, -1, -1, 76, 72, 69,  0 } },
            { Dm,     { 62, -1, 69, 74, -1, -1, 77, 76 } },
            { Am,     { 72, -1, -1, 69, 76, -1, 74, 72 } },
            { F,      { 69, -1, 72, 77, -1, 76, 74, -1 } },
            { G,      { 71, -1, -1, -1,  0, 67, 69, 71 } },

            { Am,     { 72, -1, -1, 71, 69, -1, 64,  0 } },
            { Em,     {  0,  0, 67, 71, 76, -1, 74, 71 } },
            { F,      { 69, -1, -1, 67, 65, -1, 60,  0 } },
            { COverE, {  0,  0, 64, 67, 72, -1, -1,  0 } },
            { Bb,     { 70, -1, 65, 62, -1, -1, 65, 69 } },
            { F,      { 72, -1, 69, 65, -1, -1, 69, 72 } },
            { Dm,     { 74, -1, -1, 69, 77, -1, -1, 72 } },
            { G,      { 74, -1, -1, -1, -1,  0,  0,  0 } },

            { C,      { 67, -1, 74, 79, -1, -1, 76, 74 } },
            { GOverB, { 71, -1, -1, 67, 74, -1, 76, 79 } },
            { Am,     { 81, -1, -1, 79, 76, -1, 74, 72 } },
            { F,      { 77, -1, -1, -1, -1,  0, 76, 72 } },
            { Dm,     { 74, -1, 69, 65, -1, 69, 72, 74 } },
            { G,      { 71, -1, 67, 74, -1, -1, 71, 67 } },
            { C,      { 72, -1, -1, -1, 67, -1, 64, -1 } },
            { G,      { 62, -1, -1, -1,  0,  0,  0, 55 } }
        };
        constexpr int phrase = 8 * std::size(score);
        const auto& bar = score[(step % phrase) / 8];
        const int beat = step % 8;
        const bool reprise = step >= phrase;
        if (!beat && target >= 0) mode = target;
        const int ms = mode == 0 ? 275 : mode == 1 ? 224 : 194;
        // D major opens out into D minor for the dragon's approach.
        const auto pitch = [this](int note) {
            int degree = note % 12;
            return note + 2 - (mode == 2 && (degree == 4 || degree == 9 || degree == 11));
        };
        const int bass = pitch(bar.chord.bass);
        const auto& harp = bar.chord.harp;
        if (!beat) {
            targetGust = whiteNoise(seed) * .6f + mode * .18f;
            music.note(Wave::Bass, bass, 8 * ms, .111f);
            music.note(Wave::Air, pitch(harp[0]), 9 * ms, .044f, 0, -.44f);
            music.note(Wave::Air, pitch(harp[2]), 8 * ms, .031f, ms / 2, .44f);
        }
        constexpr int pattern[] { 0, 1, 2, 3, 1, 2, 0, 1 };
        int string = pattern[reprise ? 7 - beat : beat];
        music.note(Wave::Bell, pitch(harp[string]), 3 * ms, .044f, 15, beat % 2 ? .46f : -.46f);
        if (bar.melody[beat] > 0) {
            int slots = 1;
            while (beat + slots < 8 && bar.melody[beat + slots] == -1) ++slots;
            const int lead = pitch(bar.melody[beat]);
            music.note(Wave::Horn, lead - 12, slots * ms + 62, mode == 2 ? .104f : .082f, 0, -.15f);
            music.note(reprise ? Wave::Glass : Wave::Whistle, lead, slots * ms + 164, .046f, 38, .24f);
            if (slots >= 2) music.note(Wave::Air, lead, ms * 2, .019f, ms * 2, .52f);
        }
        if (mode > 0) {
            if (beat == 0 || beat == 3 || beat == 6 || (mode == 2 && beat == 5)) {
                music.note(Wave::Bass, 51, 235, .15f, 0, 0, 24);
                music.note(Wave::Rustle, 87, 145, .096f, 0, -.17f, 42);
            }
            music.note(Wave::Horn, bass + (beat % 2 ? 12 : 0), ms - 25, .072f, 0, .22f);
            if (mode == 2 && beat % 2)
                music.note(Wave::Bass, bass, ms / 2, .111f, ms / 2, -.22f);
        }
        step = (step + 1) % (2 * phrase);
        frames = ms * kFramesPerMs;
    }

    void mix(float& left, float& right, int target, float score, float effects)
    {
        if (!frames) sequence(target);
        --frames;
        music.mix(left, right, score);
        gust += .00003f * (targetGust - gust);
        left += west.sample(whiteNoise(seed), gust) * effects;
        right += east.sample(whiteNoise(seed), gust) * effects;
    }
};

// Fire's horn call, a glass rondo for ice, the storm's uneven 3+3+2
// accents, and a pentatonic answer from the jade dragon.
constexpr Chord A7 { 33, { 55, 61, 64, 69 } };
constexpr Chord B7 { 35, { 57, 59, 63, 66 } };
constexpr Bar kDragonMusic[4][8] {
    {
        { Dm,     { 62, 69, 74, -1, -1, 77, 76, -1 } },
        { Bb,     { 74, -1, 70, 65, -1, 69, 70, 72 } },
        { F,      { 69, -1, -1, 72, 77, -1, 81, 79 } },
        { C,      { 76, -1, 72, -1, 67, -1,  0, 69 } },
        { Dm,     { 74, -1, 77, 81, -1, 79, 77, 76 } },
        { Bb,     { 77, -1, -1, 74, 70, -1, 65, -1 } },
        { G,      { 67, 71, 74, -1, 76, -1, 74, 71 } },
        { A7,     { 73, -1, -1, 69, -1, 67, 64, 61 } }
    }, {
        { F,      {  0, 76, 79, 81, -1, 83, 81, -1 } },
        { G,      { 79, -1, -1,  0, 74, 76, 71, -1 } },
        { Em,     {  0, 71, 74, 76, -1, 79, 76, -1 } },
        { Am,     { 72, -1, -1,  0, 69, -1, 76, 79 } },
        { F,      { 81, -1, 83, 84, -1, -1, 83, 81 } },
        { COverE, { 79, -1, -1, 76, 72, -1, 67, -1 } },
        { Dm,     { 65, 69, 72, 74, -1, 77, 81, 77 } },
        { G,      { 79, -1, 74, -1, 71, -1,  0,  0 } }
    }, {
        { Em,     { 76, -1, 71, 67, -1, 66, 64, -1 } },
        { F,      { 65, -1, 69, 72, -1, 77, 76, 72 } },
        { Dm,     { 74, -1, 69, 65, -1, 64, 62, -1 } },
        { B7,     { 63, -1, 66, 71, -1, 69, 66, 63 } },
        { Em,     { 64, 71, 76, 79, -1, 78, 76, 74 } },
        { C,      { 72, -1, -1, 67, -1, 64, 67, -1 } },
        { F,      { 69, -1, 72, 77, -1, -1, 79, 77 } },
        { B7,     { 75, -1, 71, 66, -1, 63,  0, 71 } }
    }, {
        { C,      { 67, 72, 76, -1, 79, -1, -1,  0 } },
        { Am,     { 81, -1, 79, 76, 72, -1, -1, 69 } },
        { F,      { 65, 72, 77, -1, 81, -1, 84, 81 } },
        { G,      { 79, -1, 74, -1, -1,  0, 76, 79 } },
        { Am,     { 81, -1, 84, 81, 79, -1, 76, -1 } },
        { F,      { 77, -1, 76, 72, 69, -1, 65, 69 } },
        { G,      { 67, -1, 74, 79, -1, 76, 74, -1 } },
        { C,      { 72, -1, -1, -1,  0,  0, 64, 67 } }
    }
};

struct DragonScore {
    Voices<48> orchestra;
    int kind = -1, step = 0, frames = 0;
    float blend = 0, intensity = 0;

    // Fixed delay lines with cross feedback give the soloist space. The
    // return is part of the music bus, so muting it also silences the echo.
    std::array<float, 12347> west {};
    std::array<float, 17443> east {};
    std::size_t i = 0, j = 0, history = 0;

    void sequence()
    {
        const int beat = step % 8;
        const auto& bar = kDragonMusic[kind][step / 8 % 8];
        const auto& harp = bar.chord.harp;
        const int bass = bar.chord.bass;
        const bool reprise = step >= 64;
        const float drive = std::clamp((intensity - .13f) * 1.45f, 0.f, 1.f);
        constexpr int tempo[] { 285, 319, 253, 302 };
        int ms = tempo[kind] - int(75 * intensity);
        if (!beat) {
            orchestra.note(Wave::Bass, bass, 8 * ms, .108f);
            orchestra.note(Wave::Bow, harp[0] - 12, 8 * ms, .051f, 0, -.33f);
            orchestra.note(Wave::Pad, harp[1], 11 * ms, .073f, 0, .37f);
            orchestra.note(Wave::Air, harp[2], 9 * ms, .036f, 48, -.45f);
        }

        // Reverse the ostinato and let a high voice answer on the second pass.
        constexpr int pattern[] { 0, 2, 1, 3, 2, 1, 3, 1 };
        int note = harp[pattern[reprise ? 7 - beat : beat]];
        const float pan = beat % 2 ? .44f : -.44f;
        orchestra.note(kind == 1 ? Wave::Glass : Wave::Bell, note, 4 * ms, .047f, 8, pan);
        if (reprise && (beat == 1 || beat == 5))
            orchestra.note(Wave::Air, note + 12, 3 * ms, .026f, ms / 2, -pan);
        int lead = bar.melody[beat];
        if (lead > 0) {
            int slots = 1;
            while (beat + slots < 8 && bar.melody[beat + slots] == -1) ++slots;
            constexpr Wave solo[] { Wave::Horn, Wave::Glass, Wave::Bow, Wave::Air };
            int duration = ms * slots;
            orchestra.note(solo[kind], kind == 0 ? lead - 12 : lead, duration + (kind == 1 ? 431 : 47),
                .088f, 0, -.11f);
            orchestra.note(kind == 0 ? Wave::Bow : Wave::Horn, kind == 0 ? lead : lead - 12,
                duration + 87, .045f, 19, .20f);
            if (slots > 1) orchestra.note(Wave::Bell, lead, duration + 173, .028f, ms, .48f);
        }

        if (drive > 0) {
            bool strike = beat == 0 || beat == (kind == 2 ? 3 : 4) || beat == 6;
            if (strike) {
                orchestra.note(Wave::Bass, 49, 245, .156f * drive, 0, 0, 26);
                orchestra.note(Wave::Rustle, 87, 152, .084f * drive, 0, pan, 52);
            }
            orchestra.note(Wave::Horn, bass + (beat % 2 ? 12 : 0), ms - 12, .097f * drive, 0, -.16f);
            if (intensity > .58f) {
                orchestra.note(Wave::Bell, harp[beat % 4], ms + 70, .037f * drive, ms / 2, -pan);
                if (beat == 2 || beat == 7)
                    orchestra.note(Wave::Bass, 55, 156, .107f * drive, ms / 2, .21f, 31);
            }
        }
        frames = ms * kFramesPerMs;
        step = (step + 1) % 128;
    }

    void mix(float& left, float& right, int target, float energy, float gain)
    {
        // Fade to the underlying score before swapping a dragon's entire voice
        // bank. This also makes fast browsing and returning to flight click-free.
        if (!blend && kind != target) {
            kind = target;
            step = frames = 0;
            history = 0;
            orchestra = {};
            intensity = energy;
        }
        if (kind < 0) return;
        blend = kind == target ? std::min(1.f, blend + .000091f) : std::max(0.f, blend - .000149f);
        intensity += std::clamp(energy - intensity, -.00008f, .00008f);
        if (!frames) sequence();
        --frames;
        float a = 0, b = 0;
        orchestra.mix(a, b, 1);
        // Wait until old echoes have been replaced instead of clearing
        // the full delay lines on the audio thread during a theme change.
        float l = history >= west.size() ? west[i] : 0;
        float r = history >= east.size() ? east[j] : 0;
        if (history < east.size()) ++history;
        west[i] = .27f * b + .34f * r;
        east[j] = .27f * a + .34f * l;
        i = (i + 1) % west.size();
        j = (j + 1) % east.size();
        left += (a + l) * gain * blend;
        right += (b + r) * gain * blend;
    }
};

// The reed calls across four groups of three. Keep one clock as the player
// crosses borders so that the local instruments can answer mid-phrase.
struct WildheartScore {
    struct Measure {
        Chord chord;
        std::array<int, 12> tune;
    };
    static constexpr Chord d { 38, { 57, 62, 66, 76 } }, a { 33, { 52, 57, 61, 69 } },
        bm { 35, { 54, 59, 62, 69 } }, fs { 42, { 57, 61, 66, 73 } };
    static constexpr Measure song[] {
        { d,  { 69, -1, 74, 76, -1, 78, 76, -1, 74, -1, -1,  0 } },
        { bm, { 71, -1, -1,  0, 69, 66, 62, -1, -1,  0,  0,  0 } },
        { G,  { 67, -1, 71, 74, -1, 76, 74, -1, 71, 69, -1, 67 } },
        { a,  { 69, -1, -1, -1, -1,  0,  0,  0,  0, 64, 66, 69 } },
        { d,  { 74, -1, -1, 78, -1, 81, 78, -1, 76, 74, -1, 69 } },
        { fs, { 73, -1, -1, 69, -1, 66, 64, -1, -1,  0,  0,  0 } },
        { G,  { 62, 67, 69, 71, -1, -1, 74, -1, -1, 71, -1, 67 } },
        { d,  { 66, -1, 64, 62, -1, -1, -1, -1,  0,  0,  0,  0 } },

        { bm, {  0,  0, 66, 71, -1, 73, 74, -1, -1, -1, 73, 71 } },
        { fs, { 69, -1, -1, -1, -1,  0, 66, -1, 69, 73, -1,  0 } },
        { G,  { 74, -1, -1, 71, 69, 67, 62, -1, -1,  0,  0,  0 } },
        { Em, {  0,  0, 64, 67, -1, 71, 76, -1, -1, -1, -1,  0 } },
        { bm, { 74, -1, 76, 78, -1, 81, 83, -1, -1, 81, -1, 78 } },
        { G,  { 79, -1, 78, 76, -1, 74, 71, -1, -1,  0,  0,  0 } },
        { Em, { 67, -1, 71, 76, -1, -1, 74, -1, 71, 69, -1, 67 } },
        { a,  { 64, -1, -1, 61, -1, 64, 69, -1, -1, -1, -1,  0 } },

        { G,  {  0,  0,  0,  0,  0,  0, 74, -1, 71, 69, -1, 67 } },
        { d,  { 66, -1, -1, -1, -1,  0,  0,  0,  0,  0,  0,  0 } },
        { Em, {  0,  0,  0,  0,  0,  0, 71, -1, 67, 64, -1, 62 } },
        { bm, { 66, -1, -1, -1, 69, 71, 74, -1, -1,  0,  0,  0 } },
        { G,  { 71, -1, 74, 76, -1, 79, 78, -1, -1, 76, -1, 74 } },
        { d,  { 69, -1, -1, 66, -1, 69, 74, -1, -1,  0,  0,  0 } },
        { a,  { 73, -1, 74, 76, -1, 81, 76, -1, 73, 69, -1, 64 } },
        { d,  { 66, -1, 69, 74, -1, -1, -1, -1,  0,  0,  0,  0 } }
    };

    // Biomes in FrontierNames order. A different instrument and register
    // pick up the last few notes of the pipe melody in each landscape.
    struct Answer {
        Wave voice;
        int octave, tempo;
    };
    static constexpr Answer answers[] {
        { Wave::Lute, 0, 272 }, { Wave::Horn, -12, 251 }, { Wave::Glass, 0, 288 },
        { Wave::Bow, -12, 242 }, { Wave::Pipe, -12, 285 }, { Wave::Bell, 12, 265 },
        { Wave::Whistle, 0, 252 }, { Wave::Lute, -12, 259 }, { Wave::Air, 0, 278 },
        { Wave::Bow, 0, 291 }, { Wave::Glass, 12, 270 }, { Wave::Horn, 0, 248 }
    };

    Voices<48> band;
    int step = 0, frames = 0, biome = 0;
    float blend = 0, tension = 0;
    bool minor = false;

    void sequence(float night)
    {
        constexpr int phrase = 12 * std::size(song);
        const int beat = step % 12;
        const bool reprise = step >= phrase;
        const auto& bar = song[step % phrase / 12];
        const auto& answer = answers[biome];
        const int ms = answer.tempo - int(91 * tension + 7 * night);
        const float chase = std::clamp(2 * tension - .85f, 0.f, 1.f);
        // Lower the third, sixth and seventh together on the downbeat,
        // retaining the leading tone on the dominant for the return to D.
        if (!beat) minor = night > .53f || tension > .62f;
        auto pitch = [&](int note) {
            int pc = note % 12;
            return note - (minor && (pc == 6 || pc == 11 || (pc == 1 && bar.chord.bass != a.bass)));
        };
        const int bass = pitch(bar.chord.bass);
        const auto& strings = bar.chord.harp;
        const float pan = reprise ? -.39f : .39f;
        if (!beat) {
            band.note(Wave::Lute, bass, 10 * ms, .139f);
            band.note(Wave::Pad, pitch(strings[0]), 13 * ms, .059f, 0, -pan);
            band.note(Wave::Pad, pitch(strings[2]), 14 * ms, .055f, 33, pan);
            if (minor) band.note(Wave::Bow, bass, 12 * ms, .06f, 22, -.08f);
        }
        constexpr int picking[] { -1, 0, -1, 2, 1, -1, 0, -1, 3, 1, -1, 2 };
        const int string = picking[reprise ? 11 - beat : beat];
        if (string >= 0)
            band.note(Wave::Lute, pitch(strings[string]), 6 * ms, .073f, beat % 3 ? 11 : 0, beat % 2 ? pan : -pan);
        if (beat == 6) band.note(Wave::Lute, bass + 12, 6 * ms, .089f, 15, -.1f);

        if (bar.tune[beat] > 0) {
            int slots = 1;
            while (beat + slots < 12 && bar.tune[beat + slots] < 0) ++slots;
            const int lead = pitch(bar.tune[beat]), duration = ms * slots + 65;
            const bool low = minor || (reprise && step / 12 % 4 < 2);
            band.note(Wave::Pipe, low ? lead - 12 : lead, duration, low ? .079f : .062f, 16, -.13f);
            if (slots > 1 || beat >= 8)
                band.note(answer.voice, lead + answer.octave, duration + ms, .031f, ms + 32, pan);
            if (chase > 0) band.note(Wave::Horn, lead, duration, .073f * chase, 8, .13f);
        }

        const float pulse = .18f + .6f * tension + .22f * night;
        if (!beat || beat == 6 || (beat == 5 && minor)) {
            band.note(Wave::HandDrum, beat == 5 ? 45 : 38, 394, .17f * pulse);
            band.note(Wave::Rustle, 83, 117, .08f * pulse, 0, pan, 51);
        }
        if (beat == 3 || beat == 10) {
            band.note(Wave::HandDrum, 56, 166, .096f * pulse, 11, -pan);
            band.note(Wave::HandDrum, 61, 104, .048f * pulse, ms / 2, pan);
        }
        if (chase > 0) {
            band.note(Wave::Bow, bass + (beat % 3 ? 12 : 0), ms - 7, .105f * chase, 0, -.21f);
            if (beat % 3 == 2 || beat == 9) {
                band.note(Wave::HandDrum, beat < 9 ? 44 : 49, 226, .135f * chase, 0, .17f);
                band.note(Wave::Rustle, 88, 107, .13f * chase, ms / 2, -pan, 65);
            }
        }
        frames = ms * kFramesPerMs;
        step = (step + 1) % (2 * phrase);
    }

    void mix(float& left, float& right, int region, float danger, float night, float volume)
    {
        if (!blend) {
            if (region < 0) return;
            step = frames = 0;
            tension = danger;
            band = {};
        }
        blend = region >= 0 ? std::min(1.f, blend + .000062f) : std::max(0.f, blend - .000062f);
        if (!frames) {
            if (region >= 0) biome = region;
            tension += std::clamp(danger - tension, -.09f, .25f);
            sequence(night);
        }
        --frames;
        band.mix(left, right, volume * blend);
    }
};

// A 6/8 waltz. The answering phrase and the ostinato trade sides in the
// reprise. Each encounter adds a layer without interrupting the melody.
struct ConstellationScore {
    struct Measure {
        Chord harmony;
        std::array<int, 6> melody;
    };
    Voices<52> voices;
    int pulse = 0, frames = 0, mode = 0;

    void sequence(int target)
    {
        constexpr Chord eb { 39, { 58, 63, 67, 74 } }, ab { 44, { 56, 60, 63, 67 } };
        constexpr Chord cm { 36, { 55, 60, 63, 70 } }, bb { 34, { 53, 58, 62, 65 } };
        constexpr Chord fm { 41, { 56, 60, 65, 72 } }, gm { 43, { 55, 58, 62, 65 } };
        constexpr Chord db { 37, { 56, 61, 65, 72 } }, g7 { 43, { 55, 59, 62, 65 } };
        constexpr Measure theme[] {
            { eb, { 67, -1, 70, 77, 75, -1 } }, { ab, { 72, -1, -1, -1, 68, 70 } },
            { cm, { 67, -1, 70, 75, 74, 70 } }, { bb, { 65, -1, -1, -1, -1,  0 } },
            { fm, { 68, -1, 72, 79, 77, -1 } }, { gm, { 74, -1, -1, 70, -1, 67 } },
            { ab, { 68, 70, 72, 75, -1, 77 } }, { bb, { 74, -1, -1, -1,  0, 70 } },

            { cm, { 79, -1, -1, 75, 74, 70 } }, { ab, { 72, -1, -1, 67, -1, 68 } },
            { eb, { 70, -1, 75, 77, -1, 79 } }, { bb, { 74, -1, -1, -1,  0, 65 } },
            { db, { 68, -1, 73, 77, -1, 75 } }, { ab, { 72, -1, 68, 63, -1, -1 } },
            { fm, { 65, -1, 68, 72, -1, 75 } }, { g7, { 71, -1, -1, -1, -1, 67 } },

            { cm, { 63, -1, 67, 74, 72, -1 } }, { ab, { 68, -1, -1, -1, 67, 65 } },
            { bb, { 62, -1, 65, 72, 70, -1 } }, { eb, { 67, -1, -1, -1,  0, 63 } },
            { ab, { 72, -1, 70, 68, -1, 67 } }, { fm, { 65, -1, 68, 72, -1, 75 } },
            { bb, { 74, 72, 70, 65, -1, 67 } }, { eb, { 63, -1, -1, -1, -1,  0 } }
        };
        constexpr int phrase = 6 * std::size(theme);
        const auto& bar = theme[(pulse % phrase) / 6];
        bool reprise = pulse >= phrase;
        int beat = pulse % 6;
        if (target >= 0 && beat % 3 == 0) mode = target;
        int ms = mode == 2 ? 168 : mode == 1 ? 201 : 251;
        const auto& notes = bar.harmony.harp;
        int bass = bar.harmony.bass;
        float pan = reprise ? -.48f : .48f;
        if (beat == 0) {
            voices.note(Wave::Bass, bass, 7 * ms, .107f);
            voices.note(Wave::Pad, notes[1], 8 * ms, .042f, 0, -pan);
            voices.note(Wave::Pad, notes[2], 8 * ms, .045f, ms / 2, pan);
            voices.note(Wave::Pad, notes[0] - 12, 7 * ms, .044f, 0, .08f);
        }
        constexpr int arc[] { 0, 2, 3, 1, 3, 2 };
        int pitch = notes[arc[reprise ? 5 - beat : beat]];
        voices.note(Wave::Glass, pitch, 4 * ms, .047f, 0, beat % 2 ? pan : -pan);
        if (beat == 1 || beat == 4 || mode > 0)
            voices.note(Wave::Bell, pitch + 12, 2 * ms, .026f, ms / 2, beat % 2 ? -pan : pan);
        int lead = bar.melody[beat];
        if (lead > 0) {
            int slots = 1;
            while (beat + slots < 6 && bar.melody[beat + slots] < 0) ++slots;
            voices.note(reprise ? Wave::Air : Wave::Whistle, lead, slots * ms + 125, .071f, 0, -.09f);
            voices.note(Wave::Glass, lead, slots * ms + 420, .062f, 8, .1f);
            voices.note(Wave::Whistle, lead, ms * 2, .019f, ms * 2, pan);
            if (mode == 2 || reprise)
                voices.note(Wave::Horn, lead - 12, slots * ms + 90, .077f, 14, -.17f);
        }
        if (mode) {
            if (beat % 3 == 0 || (mode == 2 && beat == 5)) {
                voices.note(Wave::Bass, 54, 235, .167f, 0, 0, 25);
                voices.note(Wave::Rustle, 88, 146, .112f, 0, -.18f, 56);
            }
            if (beat % 3 == 2)
                voices.note(Wave::Noise, 0, 104, .029f, 0, .28f);
            voices.note(Wave::Bass, bass + 12, ms - 16, .083f, ms / 2, -.14f);
            if (mode == 2)
                voices.note(Wave::Horn, bass + (beat % 2 ? 12 : 0), ms, .104f, 0, .19f);
        }
        pulse = (pulse + 1) % (2 * phrase);
        frames = ms * kFramesPerMs;
    }

    void mix(float& left, float& right, int target, float gain)
    {
        if (!frames) sequence(target);
        --frames;
        voices.mix(left, right, gain);
    }
};

struct Outdoors {
    Voices<32> music;
    Voices<12> wildlife;
    Wind west, east;
    std::uint32_t seed = 1087;
    int step = 0, slotFrames = 0;
    int birdFrames = kRate, cricketFrames = kRate / 3, gustFrames = 0;
    float gust = 0, gustTarget = 0;
    bool minor = false;

    // A faster arpeggio and syncopated rhythm take over on the race courses.
    void raceBar()
    {
        constexpr int roots[] = { 50, 45, 47, 43, 50, 45, 43, 45 };
        constexpr int riff[] = { 0, 7, 12, 14, 19, 14, 12, 7 };
        constexpr int tune[] = { 78, 0, 76, 74, 81, 0, 78, 0, 76, 0, 73, 0, 69, 0, 0, 0, 71, 73, 74, 0, 78, 0,
            81, 0, 83, 0, 81, 78, 79, 0, 76, 0 };
        int beat = step % 8, root = roots[(step / 8) % 8];
        if (beat % 2 == 0) {
            music.note(Wave::Bass, root - 12, 196, .113f);
            music.note(Wave::Bass, 53, 105, .15f, 0, 0, 22);
        } else
            music.note(Wave::Noise, 0, 55, .024f, 0, .2f);
        if (beat % 4 == 2) music.note(Wave::Rustle, 78, 117, .12f, 0, 0, 52);
        music.note(Wave::Bell, root + riff[beat], 343, .064f, 0, beat % 2 ? .3f : -.3f);
        int note = tune[step % 32];
        if (note) {
            music.note(Wave::Flute, note, 275, .086f, 0, -.13f);
            music.note(Wave::Air, note, 213, .026f, 330, .45f);
        }
        slotFrames = kFramesPerMs * 194;
        step = (step + 1) % 64;
    }

    void lullaby()
    {
        constexpr int roots[] { 48, 45, 41, 43, 48, 41, 45, 43 };
        constexpr int motif[] { 72, 0, 79, 0, 76, 0, 0, 0, 72, 0, 0, 0, 69, 0, 0, 0, 77, 0, 76, 0, 72, 0, 69,
            0, 67, 0, 0, 0, 0, 0, 0, 0, 72, 0, 79, 0, 76, 0, 0, 0, 81, 0, 0, 0, 79, 0, 0, 0, 76, 0, 74, 0, 72,
            0, 69, 0, 74, 0, 0, 0, 0, 0, 0, 0 };
        int i = step % 64, root = roots[i / 8], beat = i % 8;
        if (!beat) {
            music.note(Wave::Bass, root, 2810, .066f);
            music.note(Wave::Air, root + 7, 2740, .041f, 80, .33f);
        }
        if (motif[i]) {
            music.note(Wave::Flute, motif[i], beat == 0 ? 1120 : 806, .066f, 0, -.21f);
            music.note(Wave::Bell, motif[i], 1710, .039f, 110, .24f);
        }
        if (beat % 2)
            music.note(Wave::Bell, root + (beat == 3 ? 19 : 12), 1150, .037f, 0, beat == 3 ? .43f : -.45f);
        step = (i + 1) % 64;
        slotFrames = kFramesPerMs * 350;
    }

    void sequence(float darkness)
    {
        constexpr int slotMs = 375;
        constexpr int phrase = 8 * std::size(kWilderness);
        const bool reprise = step >= phrase;
        const int beat = step % 8;
        const Bar& bar = kWilderness[(step % phrase) / 8];

        // Change key at a bar line so sustained notes resolve naturally.
        if (beat == 0) {
            minor = darkness >= 0.5f;
        }
        const auto pitch = [this](int midi) {
            const int degree = midi % 12;
            return midi - (minor && (degree == 4 || degree == 9 || degree == 11));
        };
        if (beat == 0) {
            music.note(Wave::Bass, pitch(bar.chord.bass), 2900, 0.08f);
            music.note(Wave::Air, pitch(bar.chord.harp[0]), 2900, 0.031f, 0, -0.31f);
            music.note(Wave::Air, pitch(bar.chord.harp[2]), 2790, 0.025f, 95, 0.31f);
        }
        constexpr int strings[] { 0, -1, 1, 2, -1, 1, 3, -1 };
        const int string = strings[reprise ? 7 - beat : beat];
        if (string >= 0) {
            music.note(Wave::Bell, pitch(bar.chord.harp[string]), 1250, 0.047f, 0, beat % 2 ? 0.4f : -0.4f);
        }
        const bool instrumental = reprise && (step / 8) % 4 == 3;
        if (bar.melody[beat] > 0 && !instrumental) {
            int slots = 1;
            while (beat + slots < 8 && bar.melody[beat + slots] == -1) {
                ++slots;
            }
            const int lead = pitch(bar.melody[beat]) - (minor ? 12 : 0);
            const float volume = reprise ? 0.042f : 0.061f;
            music.note(reprise ? Wave::Bell : Wave::Air, lead, slots * slotMs, volume, 0, -0.1f);
            music.note(Wave::Whistle, lead, slots * slotMs + 110, volume * 0.23f, 560, 0.45f);
        }
        if ((beat == 0 || beat == 4) && darkness > 0.1f) {
            music.note(Wave::Bass, 43, 240, 0.09f * darkness, 0, 0, 26);
            music.note(Wave::Bass, 40, 175, 0.05f * darkness, 235, 0, 28);
        }
        slotFrames = kFramesPerMs * slotMs;
        step = (step + 1) % (phrase * 2);
    }

    void ambience(float& left, float& right, float darkness, float volume)
    {
        if (--gustFrames <= 0) {
            gustFrames = kRate * 2;
            gustTarget = whiteNoise(seed);
        }
        gust += (gustTarget - gust) * 0.00002f;
        const float level = volume * (1 + 0.22f * darkness);
        left += west.sample(whiteNoise(seed), gust) * level;
        right += east.sample(whiteNoise(seed), gust) * level;

        if (--birdFrames <= 0) {
            const int pitch = 92 + static_cast<int>(4 * whiteNoise(seed));
            const float pan = 0.65f * whiteNoise(seed);
            const float gain = 0.018f * (1 - darkness);
            if (whiteNoise(seed) > 0) {
                wildlife.note(Wave::Whistle, pitch, 145, gain, 0, pan, pitch + 6);
                wildlife.note(Wave::Whistle, pitch + 5, 95, gain * 0.7f, 174, pan, pitch + 1);
                wildlife.note(Wave::Whistle, pitch + 2, 110, gain * 0.5f, 360, pan, pitch + 5);
            } else {
                wildlife.note(Wave::Whistle, pitch + 4, 175, gain, 0, pan, pitch);
                wildlife.note(Wave::Whistle, pitch, 88, gain * 0.8f, 215, pan, pitch - 1);
                wildlife.note(Wave::Whistle, pitch + 7, 155, gain * 0.45f, 760, -pan, pitch + 3);
            }
            birdFrames = static_cast<int>(kRate * (6 + 3 * whiteNoise(seed)));
        }
        if (--cricketFrames <= 0) {
            const int pitch = 106 + static_cast<int>(2 * whiteNoise(seed));
            const float pan = 0.7f * whiteNoise(seed);
            for (int i = 0; i < 4; ++i) {
                wildlife.note(Wave::Whistle, pitch, 23, 0.006f * darkness, i * 41, pan, pitch - 1);
            }
            cricketFrames = static_cast<int>(kRate * (0.7f + 0.35f * whiteNoise(seed)));
        }
        wildlife.mix(left, right, volume);
    }
};

} // namespace

struct Audio::Mixer {
    SDL_AudioDeviceID device = 0;
    std::atomic<bool> music { true }, effects { true }, paused { false };
    std::atomic<bool> wilderness { false };
    std::atomic<bool> story{false};
    std::atomic<bool> concert { false };
    std::atomic<bool> racing { false };
    std::atomic<float> night { 0 };
    Voices<20> track;
    Voices<40> sfx; // Leave room for long, fading calls alongside rapid actions.
    Outdoors outdoors;
    ConstellationScore cosmos;
    std::atomic<int> cosmosMode { -1 };
    float cosmosMix = 0;
    WildheartScore wildheart;
    std::atomic<int> heartBiome { -1 };
    std::atomic<float> heartTension { 0 };
    DragonScore dragon;
    std::atomic<int> dragonKind { -1 };
    std::atomic<float> dragonEnergy { 0 };
    SkyScore sky;
    std::atomic<int> skyMode { -1 };
    float skyMix = 0;
    Ocean ocean;
    std::atomic<int> zone { -1 };
    float oceanMix = 0;
    float musicGain = 0, effectsGain = 1;
    float wildernessMix = 0, darkness = 0, ambienceGain = 0;
    int step = 0, framesLeft = 0;

    void sequence()
    {
        // Eight-bar phrases, with a lower doubling on the first phrase's reprise.
        constexpr std::array sections { 0, 8, 16, 0, 24 };
        constexpr int stepsPerSection = 8 * 8;
        constexpr int loopLength = stepsPerSection * sections.size();
        constexpr int harp[] { 0, 2, 1, 3, 2, 0, 1, 2 };
        const int section = step / stepsPerSection;
        const int beat = step % 8;
        const Bar& bar = kScore[sections[section] + (step / 8) % 8];
        const bool bridge = section == 2;

        if (beat == 0 || beat == 4) {
            const int bass = bar.chord.bass + (beat == 4 ? 12 : 0);
            track.note(Wave::Bass, bass, 1040, 0.11f);
        }
        if (!bridge || beat % 2 == 0) {
            const int string = harp[section == 3 ? 7 - beat : beat];
            track.note(Wave::Bell, bar.chord.harp[string], 770, 0.054f, 0, beat % 2 ? 0.32f : -0.32f);
        }
        // Bring in the drums after four bars, then drop out for the last bar.
        if (!bridge && step >= 4 * 8 && step < loopLength - 8) {
            if (beat == 0 || beat == 5) {
                track.note(Wave::Bass, 47, 135, 0.11f, 0, 0, 24);
            }
            if (beat % 4 == 2) {
                track.note(Wave::Noise, 0, 90, 0.041f);
            } else if (beat % 2 == 1) {
                track.note(Wave::Noise, 0, 40, 0.016f, 0, 0.25f);
            }
        }

        const int pitch = bar.melody[beat];
        if (pitch > 0) {
            int slots = 1;
            while (beat + slots < 8 && bar.melody[beat + slots] == -1) {
                ++slots;
            }
            const int ms = 281 * slots - 18;
            track.note(bridge ? Wave::Bell : Wave::Flute, pitch, ms, 0.082f, 0, -0.08f);
            track.note(Wave::Bell, pitch, ms + 230, 0.024f, 420, 0.34f);
            if (section == 3) {
                track.note(Wave::Bell, pitch - 12, ms, 0.043f, 0, 0.12f);
            }
        }

        // Light swing. Each pair of eighths spans exactly 27,000 frames.
        framesLeft = beat % 2 ? 12600 : 14400;
        step = (step + 1) % loopLength;
    }

    void cue(Cue cue)
    {
        auto chime = [&](int pitch, int delay = 0, int ms = 320) {
            sfx.note(Wave::Bell, pitch, ms, 0.19f, delay);
        };
        // Match the call and victory fanfare to each theme's tonic.
        constexpr int transpose[] { 0, 3, 2, -2 };
        int shift = transpose[std::max(0, dragonKind.load())];
        switch (cue) {
        case Cue::DragonCall:
            // A deep double reed growl with a high, answering cry.
            sfx.note(Wave::Bass, 46, 1140, .14f, 0, 0, 27);
            sfx.note(Wave::Howl, 55 + shift, 1230, .139f, 0, -.22f, 40 + shift);
            sfx.note(Wave::Howl, 62 + shift, 1340, .106f, 65, .22f, 47 + shift);
            sfx.note(Wave::Rustle, 82, 1020, .23f, 55, .08f, 43);
            sfx.note(Wave::Howl, 74 + shift, 780, .058f, 427, -.29f, 55 + shift);
            break;
        case Cue::DragonHit:
            sfx.note(Wave::Bass, 62, 230, .197f, 0, 0, 24);
            sfx.note(Wave::Rustle, 102, 139, .195f, 0, .23f, 47);
            sfx.note(Wave::Glass, 81, 398, .118f, 13, -.24f);
            sfx.note(Wave::Glass, 88, 345, .09f, 57, .23f);
            break;
        case Cue::DragonDodge:
            sfx.note(Wave::Rustle, 53, 263, .256f, 0, -.58f, 101);
            sfx.note(Wave::Rustle, 101, 318, .232f, 109, .58f, 53);
            sfx.note(Wave::Whistle, 64, 189, .072f, 21, -.24f, 81);
            sfx.note(Wave::Glass, 86, 302, .073f, 152, .35f);
            break;
        case Cue::DragonFree: {
            constexpr int flight[] { 62, 69, 74, 78, 81, 86 };
            for (int n = 0; n < 6; ++n)
                sfx.note(Wave::Glass, flight[n] + shift, 984, .109f, n * 114, n % 2 ? .37f : -.37f);
            sfx.note(Wave::Horn, 50 + shift, 1203, .11f, 24, -.15f);
            sfx.note(Wave::Bow, 57 + shift, 1385, .088f, 183, .19f);
            sfx.note(Wave::Air, 74 + shift, 1129, .065f, 430, .15f);
            break;
        }
        case Cue::Loop:
            sfx.note(Wave::Glass, 75, 364, .125f, 0, -.42f);
            sfx.note(Wave::Glass, 79, 395, .104f, 57, -.18f);
            sfx.note(Wave::Glass, 82, 441, .091f, 107, .22f);
            sfx.note(Wave::Glass, 87, 584, .092f, 166, .39f);
            sfx.note(Wave::Whistle, 63, 215, .08f, 0, 0, 75);
            break;
        case Cue::Orbit:
            sfx.note(Wave::Rustle, 64, 810, .21f, 5, -.45f, 92);
            sfx.note(Wave::Rustle, 78, 763, .19f, 81, .45f, 95);
            sfx.note(Wave::Air, 39, 811, .12f, 0, -.12f, 63);
            sfx.note(Wave::Pad, 70, 1064, .092f, 330, -.41f);
            sfx.note(Wave::Pad, 75, 1124, .093f, 353, .38f);
            sfx.note(Wave::Glass, 82, 717, .11f, 513, .13f);
            break;
        case Cue::NovaBurst:
            sfx.note(Wave::Bass, 59, 464, .237f, 0, 0, 26);
            sfx.note(Wave::Rustle, 98, 583, .33f, 0, -.26f, 54);
            sfx.note(Wave::Rustle, 96, 663, .29f, 14, .26f, 41);
            sfx.note(Wave::Horn, 48, 955, .097f, 63, -.24f, 36);
            sfx.note(Wave::Horn, 55, 888, .097f, 102, .24f, 43);
            sfx.note(Wave::Glass, 75, 741, .084f, 244, .38f);
            break;
        case Cue::Launch:
            sfx.note(Wave::Rustle, 52, 550, .21f, 0, -.51f, 92);
            sfx.note(Wave::Rustle, 55, 565, .2f, 50, .51f, 89);
            sfx.note(Wave::Horn, 50, 840, .146f);
            sfx.note(Wave::Glass, 69, 605, .12f, 115, -.28f);
            sfx.note(Wave::Glass, 74, 795, .135f, 240, .28f);
            break;
        case Cue::Firebolt:
            sfx.note(Wave::Bass, 68, 146, .153f, 0, 0, 29);
            sfx.note(Wave::Rustle, 94, 235, .218f, 0, -.15f, 46);
            sfx.note(Wave::Air, 72, 159, .085f, 17, .19f, 45);
            break;
        case Cue::Roar:
            sfx.note(Wave::Bass, 44, 1110, .18f, 0, 0, 25);
            sfx.note(Wave::Howl, 50, 1710, .151f, 0, -.31f, 31);
            sfx.note(Wave::Howl, 56, 1540, .119f, 57, .31f, 36);
            sfx.note(Wave::Rustle, 74, 1400, .283f, 60, 0, 54);
            sfx.note(Wave::Howl, 62, 1280, .083f, 216, .15f, 40);
            break;
        case Cue::Sonar:
            sfx.note(Wave::Air, 51, 320, .14f, 0, 0, 36);
            for (int i = 0; i < 3; ++i)
                sfx.note(Wave::Glass, 79, 780, .16f / (1 + i * 3), i * 227, i % 2 ? .34f : -.22f);
            break;
        case Cue::Bubble:
            for (int i = 0; i < 4; ++i)
                sfx.note(Wave::Whistle, 57 + i * 6, 86, .113f, i * 68, i % 2 ? -.19f : .19f, 70 + i * 6);
            break;
        case Cue::Rescue:
            sfx.note(Wave::Glass, 72, 850, .16f, 0, -.25f);
            sfx.note(Wave::Glass, 76, 840, .14f, 115, .25f);
            sfx.note(Wave::Glass, 81, 1230, .16f, 261);
            sfx.note(Wave::Air, 67, 940, .093f, 185, .18f);
            break;
        case Cue::Select:
            chime(76, 0, 85);
            break;
        case Cue::Start:
            chime(60);
            chime(67, 65);
            chime(72, 130);
            chime(76, 195, 540);
            break;
        case Cue::Bite:
            sfx.note(Wave::Bell, 68, 90, 0.2f, 0, 0, 76);
            chime(79, 65, 180);
            break;
        case Cue::Gold:
            chime(79);
            chime(84, 60);
            chime(88, 120);
            chime(91, 180, 520);
            break;
        case Cue::Poison:
            sfx.note(Wave::Flute, 69, 280, 0.17f, 0, 0, 43);
            sfx.note(Wave::Flute, 66, 280, 0.1f, 50, 0, 42);
            break;
        case Cue::Mine:
            sfx.note(Wave::Noise, 0, 84, 0.13f);
            sfx.note(Wave::Bass, 61, 110, 0.19f, 0, 0, 34);
            sfx.note(Wave::Bell, 85, 100, 0.06f, 12);
            break;
        case Cue::Build:
            sfx.note(Wave::Bass, 50, 135, 0.22f, 0, 0, 38);
            chime(62, 50, 125);
            break;
        case Cue::Hit:
            sfx.note(Wave::Noise, 0, 175, 0.14f);
            sfx.note(Wave::Flute, 55, 300, 0.22f, 0, 0, 30);
            break;
        case Cue::Shield:
            sfx.note(Wave::Bell, 62, 185, 0.14f, 0, 0, 81);
            chime(81, 110, 500);
            chime(88, 165, 620);
            break;
        case Cue::Quest:
            chime(72);
            chime(76, 95);
            chime(79, 190);
            chime(84, 380, 660);
            chime(79, 380, 610);
            break;
        case Cue::Undo:
            sfx.note(Wave::Flute, 74, 140, 0.13f, 0, 0, 62);
            sfx.note(Wave::Flute, 69, 150, 0.1f, 85, 0, 57);
            break;
        case Cue::Over:
            chime(67);
            chime(64, 170);
            chime(59, 340);
            chime(57, 560, 950);
            break;
        case Cue::Save:
            chime(72);
            chime(79, 105);
            break;
        case Cue::Error:
            chime(56, 0, 100);
            chime(52, 90, 140);
            break;
        case Cue::Jump:
            sfx.note(Wave::Noise, 0, 80, 0.045f);
            sfx.note(Wave::Bass, 39, 110, 0.14f, 0, 0, 30);
            sfx.note(Wave::Air, 50, 150, 0.082f, 12, 0, 68);
            break;
        case Cue::Fire:
            sfx.note(Wave::Bass, 34, 480, 0.16f, 0, 0, 45);
            sfx.note(Wave::Noise, 0, 590, 0.042f);
            sfx.note(Wave::Noise, 0, 56, 0.09f, 95, -0.32f);
            sfx.note(Wave::Noise, 0, 42, 0.055f, 272, 0.27f);
            sfx.note(Wave::Bell, 67, 560, 0.075f, 150);
            break;
        case Cue::Howl:
            sfx.note(Wave::Howl, 67, 1840, 0.09f, 0, -0.42f);
            sfx.note(Wave::Howl, 67, 1910, 0.031f, 276, 0.42f);
            break;
        case Cue::Hurt:
            sfx.note(Wave::Noise, 0, 130, 0.11f);
            sfx.note(Wave::Bass, 53, 280, 0.21f, 0, 0, 27);
            sfx.note(Wave::Flute, 49, 240, 0.115f, 38, 0, 36);
            break;
        case Cue::Victory:
            sfx.note(Wave::Bass, 48, 1460, 0.13f);
            sfx.note(Wave::Air, 67, 1570, 0.085f, 140, -0.35f);
            sfx.note(Wave::Air, 76, 1400, 0.065f, 300, 0.35f);
            chime(60, 0, 660);
            chime(67, 140, 650);
            chime(72, 280, 590);
            chime(76, 420, 530);
            chime(79, 560, 530);
            chime(84, 840, 1050);
            break;
        case Cue::Pulse:
            sfx.note(Wave::Bass, 69, 310, .26f, 0, 0, 29);
            sfx.note(Wave::Rustle, 83, 245, .15f, 12, -.36f, 48);
            sfx.note(Wave::Air, 56, 390, .09f, 38, .32f, 81);
            break;
        case Cue::Danger:
            sfx.note(Wave::Rustle, 72, 330, .135f, 0, 0, 81);
            sfx.note(Wave::Bass, 50, 170, .17f, 0, 0, 37);
            sfx.note(Wave::Bass, 50, 144, .15f, 148, 0, 37);
            break;
        case Cue::Evolve:
            for(int i=0;i<8;++i){
                static constexpr int run[]={55,62,67,71,74,79,83,86};
                sfx.note(Wave::Bell,run[i],610,.112f,i*74,i%2?.38f:-.38f);
            }
            sfx.note(Wave::Air, 55, 900, .115f, 20, 0, 67);
            break;
        case Cue::Town:
            sfx.note(Wave::Bell,60,860,.11f,0,-.25f);
            sfx.note(Wave::Bell,67,735,.11f,112,.25f);
            sfx.note(Wave::Flute,72,453,.092f,241);
            break;
        case Cue::Coins:
            chime(91,0,118);
            chime(96,91,294);
            break;
        case Cue::Boss:
            sfx.note(Wave::Bass, 42, 1110, .21f, 0, 0, 29);
            sfx.note(Wave::Rustle, 57, 805, .25f, 110, -.27f, 74);
            sfx.note(Wave::Air, 51, 1540, .14f, 81, .33f, 36);
            break;
        case Cue::CountIn:
            sfx.note(Wave::Bell, 77, 110, .078f);
            sfx.note(Wave::Noise, 46, 38, .027f);
            break;
        case Cue::Downbeat:
            sfx.note(Wave::Bass, 46, 270, .15f, 0, 0, 36);
            sfx.note(Wave::Pad, 55, 930, .039f, 0, -.17f);
            sfx.note(Wave::Pad, 64, 870, .034f, 0, .17f);
            break;
        case Cue::Upbeat:
            sfx.note(Wave::Rustle, 73, 96, .041f, 0, .29f);
            sfx.note(Wave::Bass, 43, 172, .081f);
            break;
        case Cue::LowBell: case Cue::MidBell: case Cue::HighBell: case Cue::SkyBell:{
            constexpr int notes[]{72,76,79,81};
            int pitch=notes[int(cue)-int(Cue::LowBell)];
            chime(pitch, 0, 1210);
            sfx.note(Wave::Flute, pitch - 12, 757, .089f, 0, -.15f);
            sfx.note(Wave::Air, pitch, 1350, .07f, 120, .3f);
            break;
        }
        case Cue::Whale:
            sfx.note(Wave::Air, 53, 1820, .12f, 0, -.24f, 67);
            sfx.note(Wave::Flute, 65, 1320, .086f, 230, .22f, 57);
            sfx.note(Wave::Bell, 79, 1280, .046f, 560, .25f);
            break;
        case Cue::Dash:
            sfx.note(Wave::Rustle, 69, 330, .22f, 0, -.44f, 91);
            sfx.note(Wave::Whistle, 65, 180, .082f, 0, .36f, 85);
            sfx.note(Wave::Air, 61, 282, .063f, 32, .26f, 40);
            break;
        case Cue::Perfect:
            chime(93, 110, 420);
            [[fallthrough]];
        case Cue::Gate:
            chime(78, 0, 138);
            chime(85, 53, 268);
            break;
        case Cue::Frenzy:
            for (int j = 0; j < 8; ++j)
                chime(62 + j * 3, j * 49, 243);
            break;
        case Cue::Glide:
            // Two wings opening outwards, with a soft harmonic riding the gust.
            sfx.note(Wave::Rustle, 61, 310, 0.15f, 0, -0.52f, 91);
            sfx.note(Wave::Rustle, 65, 355, 0.145f, 24, 0.52f, 88);
            sfx.note(Wave::Air, 55, 230, 0.055f, 0, 0, 67);
            sfx.note(Wave::Whistle, 74, 360, 0.028f, 80);
            break;
        case Cue::Star:
            sfx.note(Wave::Bell, 79, 305, 0.16f, 0, -0.2f);
            sfx.note(Wave::Whistle, 79, 90, 0.048f, 15, 0, 86);
            sfx.note(Wave::Bell, 86, 275, 0.12f, 82, 0.26f);
            sfx.note(Wave::Bell, 84, 515, 0.15f, 165);
            sfx.note(Wave::Air, 72, 390, 0.055f, 175);
            break;
        case Cue::Hatch:
            // The third star can sound at the same instant. Let it ring before
            // the shell cracks and the hatchling answers in two little chirps.
            sfx.note(Wave::Noise, 0, 42, 0.075f, 265, -0.2f);
            sfx.note(Wave::Bass, 59, 125, 0.15f, 285, 0, 39);
            sfx.note(Wave::Rustle, 84, 205, 0.12f, 300, 0.28f, 63);
            sfx.note(Wave::Air, 67, 645, 0.08f, 320, -0.2f);
            sfx.note(Wave::Air, 72, 675, 0.07f, 345, 0.2f);
            sfx.note(Wave::Whistle, 80, 120, 0.10f, 415, -0.14f, 91);
            sfx.note(Wave::Whistle, 87, 155, 0.095f, 625, 0.16f, 94);
            sfx.note(Wave::Bell, 91, 425, 0.085f, 765, 0.12f);
            break;
        case Cue::Unlock:
            sfx.note(Wave::Rustle, 90, 112, 0.17f, 0, -0.25f, 65);
            sfx.note(Wave::Bell, 64, 255, 0.16f);
            sfx.note(Wave::Bell, 67, 305, 0.15f, 70, -0.2f);
            sfx.note(Wave::Bell, 76, 610, 0.16f, 160, 0.2f);
            sfx.note(Wave::Air, 72, 420, 0.08f, 165);
            break;
        case Cue::Photo:
            // Shutter snap, spring return and a quieter mechanical tail.
            sfx.note(Wave::Noise, 0, 28, 0.14f);
            sfx.note(Wave::Bass, 68, 35, 0.18f, 0, 0, 43);
            sfx.note(Wave::Noise, 0, 36, 0.11f, 63);
            sfx.note(Wave::Bass, 60, 55, 0.15f, 65, 0, 37);
            sfx.note(Wave::Rustle, 87, 75, 0.09f, 71, 0, 60);
            break;
        }
    }

    static void SDLCALL render(void* userdata, Uint8* stream, int length)
    {
        auto& mixer = *static_cast<Mixer*>(userdata);
        auto* out = reinterpret_cast<float*>(stream);
        const float ambienceTarget = mixer.paused ? 0.32f : 1.0f;
        const float musicTarget = mixer.music && !mixer.concert ? ambienceTarget : 0.0f;
        const float effectsTarget = mixer.effects ? 1.0f : 0.0f;
        const float wildernessTarget = mixer.wilderness ? 1.0f : 0.0f;
        const int cosmosMode = mixer.cosmosMode;
        const float cosmosTarget = cosmosMode >= 0 ? 1.f : 0.f;
        const int skyMode = mixer.skyMode;
        const int heartBiome = mixer.heartBiome;
        const float heartTension = mixer.heartTension;
        const int dragonKind = mixer.dragonKind;
        const float dragonEnergy = mixer.dragonEnergy;
        const float skyTarget = skyMode >= 0 ? 1.f : 0.f;
        const int zone = mixer.zone;
        const float oceanTarget = zone >= 0 ? 1.f : 0.f;
        const float nightTarget = mixer.night;
        if (wildernessTarget > 0 && mixer.wildernessMix == 0) {
            mixer.outdoors = {};
            mixer.darkness = nightTarget;
        }
        const int frames = length / (2 * sizeof(float));
        for (int i = 0; i < frames; ++i) {
            float left = 0, right = 0;
            // Smooth setting changes and reach true silence on mute.
            mixer.musicGain += std::clamp(musicTarget - mixer.musicGain, -0.0004f, 0.0004f);
            mixer.effectsGain += std::clamp(effectsTarget - mixer.effectsGain, -0.004f, 0.004f);
            mixer.wildernessMix += std::clamp(wildernessTarget - mixer.wildernessMix, -0.00005f, 0.00005f);
            mixer.oceanMix += std::clamp(oceanTarget - mixer.oceanMix, -.00005f, .00005f);
            mixer.cosmosMix += std::clamp(cosmosTarget - mixer.cosmosMix, -.00005f, .00005f);
            mixer.skyMix += std::clamp(skyTarget - mixer.skyMix, -.00005f, .00005f);
            if (mixer.skyMix > 0 || mixer.oceanMix > 0 || mixer.wildernessMix > 0)
                mixer.ambienceGain += std::clamp(ambienceTarget - mixer.ambienceGain, -0.0004f, 0.0004f);
            mixer.dragon.mix(left, right, dragonKind, dragonEnergy, mixer.musicGain);
            const float landScore = mixer.musicGain * (1 - mixer.dragon.blend);
            mixer.wildheart.mix(left, right, heartBiome, heartTension, nightTarget, landScore);
            const float worldGain = landScore * (1 - mixer.wildheart.blend);
            if (mixer.cosmosMix > 0)
                mixer.cosmos.mix(left, right, cosmosMode, worldGain * mixer.cosmosMix);
            const float sky = mixer.skyMix * (1 - mixer.cosmosMix);
            if (sky > 0) {
                mixer.sky.mix(left, right, skyMode, worldGain * sky,
                    mixer.effectsGain * mixer.ambienceGain * sky);
            }
            const float below = (1 - mixer.skyMix) * (1 - mixer.cosmosMix);
            const float ocean = mixer.oceanMix * below;
            if (ocean > 0) {
                mixer.ocean.mix(left, right, zone, worldGain * ocean,
                    mixer.effectsGain * mixer.ambienceGain * ocean);
            }
            float land = (1 - mixer.oceanMix) * below;
            if (land > 0 && mixer.wildernessMix < 1) {
                if (mixer.framesLeft == 0) {
                    mixer.sequence();
                }
                --mixer.framesLeft;
                mixer.track.mix(left, right, land * worldGain * (1 - mixer.wildernessMix));
            }
            if (land > 0 && mixer.wildernessMix > 0) {
                mixer.darkness += std::clamp(nightTarget - mixer.darkness, -0.00002f, 0.00002f);
                if (mixer.outdoors.slotFrames == 0) {
                    if (mixer.story)
                        mixer.outdoors.lullaby();
                    else if (mixer.racing)
                        mixer.outdoors.raceBar();
                    else
                        mixer.outdoors.sequence(mixer.darkness);
                }
                --mixer.outdoors.slotFrames;
                mixer.outdoors.music.mix(left, right, land * worldGain * mixer.wildernessMix);
                mixer.outdoors.ambience(left, right, mixer.darkness,
                    land * mixer.ambienceGain * mixer.effectsGain * mixer.wildernessMix);
            }
            mixer.sfx.mix(left, right, mixer.effectsGain);
            if (mixer.dragon.blend > 0 || mixer.wildheart.blend > 0) {
                // Both pilots can strike on the same beat. Round only loud
                // peaks, with identical gain in each channel to retain panning.
                float peak = std::max(std::abs(left), std::abs(right));
                if (peak > .78f) {
                    float excess = peak - .78f;
                    float trim = (.78f + .21f * excess / (.21f + excess)) / peak;
                    left *= trim;
                    right *= trim;
                }
            }
            *out++ = std::clamp(left, -1.0f, 1.0f);
            *out++ = std::clamp(right, -1.0f, 1.0f);
        }
    }
};

Audio::Audio()
    : mixer_(std::make_unique<Mixer>())
{
    if (!SDL_WasInit(SDL_INIT_AUDIO)) {
        return;
    }
    SDL_AudioSpec format {};
    format.freq = kRate;
    format.format = AUDIO_F32SYS;
    format.channels = 2;
    format.samples = 512;
    format.callback = Mixer::render;
    format.userdata = mixer_.get();
    mixer_->device = SDL_OpenAudioDevice(nullptr, 0, &format, nullptr, 0);
    if (available()) {
        SDL_PauseAudioDevice(mixer_->device, 0);
    }
}

Audio::~Audio()
{
    if (available()) {
        SDL_CloseAudioDevice(mixer_->device);
    }
}

bool Audio::available() const { return mixer_->device != 0; }
void Audio::setMusic(bool enabled) { mixer_->music = enabled; }
void Audio::setEffects(bool enabled) { mixer_->effects = enabled; }
void Audio::setPaused(bool paused) { mixer_->paused = paused; }
void Audio::setWilderness(bool enabled) { mixer_->wilderness = enabled; }
void Audio::setConcert(bool enabled) { mixer_->concert = enabled; }
void Audio::setStory(bool enabled){mixer_->story=enabled;}
void Audio::setRacing(bool enabled) { mixer_->racing = enabled; }
void Audio::setCosmos(int mode) { mixer_->cosmosMode = std::clamp(mode, -1, 2); }
void Audio::setSky(int mode) { mixer_->skyMode = std::clamp(mode, -1, 2); }
void Audio::setDragon(int kind, float intensity)
{
    mixer_->dragonEnergy = std::isfinite(intensity) ? std::clamp(intensity, 0.f, 1.f) : 0.f;
    mixer_->dragonKind = kind >= 0 && kind < 4 ? kind : -1;
}
void Audio::setWildheart(int biome, float tension)
{
    mixer_->heartTension = std::isfinite(tension) ? std::clamp(tension, 0.f, 1.f) : 0.f;
    mixer_->heartBiome = biome >= 0 && biome < 12 ? biome : -1;
}
void Audio::setOcean(int zone) { mixer_->zone = std::clamp(zone, -1, 2); }
void Audio::setNight(float darkness)
{
    mixer_->night = std::isfinite(darkness) ? std::clamp(darkness, 0.0f, 1.0f) : 0.0f;
}

void Audio::play(Cue cue)
{
    if (available() && mixer_->effects) {
        SDL_LockAudioDevice(mixer_->device);
        mixer_->cue(cue);
        SDL_UnlockAudioDevice(mixer_->device);
    }
}

} // namespace snakecraft
