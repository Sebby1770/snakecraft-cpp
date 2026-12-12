#include "Audio.hpp"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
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

enum class Wave { Flute, Bell, Bass, Noise };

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
        phase += step;
        step += slide;
        if (phase >= kTau) {
            phase -= kTau;
        }

        float tone = 0.0f;
        switch (wave) {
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
            noise = 1664525u * noise + 1013904223u;
            tone = static_cast<float>(noise >> 8) / 8388608.0f - 1.0f;
            break;
        }

        const float decay = wave == Wave::Flute ? 1 - progress * progress
                                                 : (1 - progress) * (1 - progress);
        return tone * gain * attack * decay;
    }
};

// Bounded, independent voice pools keep rapid mining from cutting off music.
// The audio callback never allocates or waits for the renderer.
struct Voices {
    std::array<Voice, 20> voices {};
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

} // namespace

struct Audio::Mixer {
    SDL_AudioDeviceID device = 0;
    std::atomic<bool> music { true }, effects { true }, paused { false };
    Voices track, sfx;
    float musicGain = 0, effectsGain = 1;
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
        switch (cue) {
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
        }
    }

    static void SDLCALL render(void* userdata, Uint8* stream, int length)
    {
        auto& mixer = *static_cast<Mixer*>(userdata);
        auto* out = reinterpret_cast<float*>(stream);
        const float musicTarget = !mixer.music ? 0.0f : mixer.paused ? 0.32f : 1.0f;
        const float effectsTarget = mixer.effects ? 1.0f : 0.0f;
        const int frames = length / (2 * sizeof(float));
        for (int i = 0; i < frames; ++i) {
            float left = 0, right = 0;
            if (mixer.framesLeft == 0) {
                mixer.sequence();
            }
            --mixer.framesLeft;
            // Smooth setting changes and reach true silence on mute.
            mixer.musicGain += std::clamp(musicTarget - mixer.musicGain, -0.0004f, 0.0004f);
            mixer.effectsGain += std::clamp(effectsTarget - mixer.effectsGain, -0.004f, 0.004f);
            mixer.track.mix(left, right, mixer.musicGain);
            mixer.sfx.mix(left, right, mixer.effectsGain);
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

void Audio::play(Cue cue)
{
    if (available() && mixer_->effects) {
        SDL_LockAudioDevice(mixer_->device);
        mixer_->cue(cue);
        SDL_UnlockAudioDevice(mixer_->device);
    }
}

} // namespace snakecraft
