#include "Whalesong.hpp"
#include <fstream>
#include <random>
#include <span>

namespace snakecraft::wild {
namespace {
using enum Shot;
using Script = std::span<const LineOfStory>;
constexpr LineOfStory One[] { { "Crownspire   /   First light",
                                  "The star that fell in your garden is tangled in the washing.",
                                  "It sneezes a hole in your best scarf.", Friends },
    { "Nori", "Sorry. That happens when I try to sing.", "Have you seen a whale as big as this whole hill?",
        Calf },
    { "You", "A blue one? She used to come when the bells rang.",
        "The Queen cut the ropes three winters ago.", Friends },
    { "Nori", "That's my mum. We sing four notes to find each other.",
        "I know the first three. The wind took the rest.", Calf },
    { "You", "Here's what's left of my scarf. Hold on to that end.", "We'll ask the Queen.", Friends } };
constexpr LineOfStory Two[] { { "Pip   /   Petalwick", "A skywhale! Has she come about the letters?",
                                  "I've got three whole winters of post for one little calf.", Village },
    { "Nori", "All for me?", "", Calf },
    { "Pip", "Unless you know another Nori with a freckle on her fin.",
        "I tied them to lanterns. You just missed the wind!", Village } };
constexpr LineOfStory Three[] { { "Skadi   /   Frostcoil", "Quiet. Put your chin to the ice.",
                                    "Hear the slow beat under your scales?", Citadel },
    { "Nori", "That's her! Why is she so far down?", "", Calf },
    { "Skadi", "It's an echo. We froze the harbour to stop the flood.",
        "Her call got caught in the ice with the fishing boats.", Citadel },
    { "You", "Stand back, Nori. I can feel where the ice is thin.", "", Friends } };
constexpr LineOfStory Four[] { { "South Sound   /   Midnight",
                                   "Over the water, a knot of cloud twists against the wind.",
                                   "Three red eyes blink open. A fourth looks straight at Nori.", Storm },
    { "Nori", "I know that sound. It's my own voice.", "The gale's been singing my last note over and over.",
        Calf },
    { "You", "Then we'll take it back. When the wave comes, jump.",
        "I'll break the knots. You listen for your note.", Friends } };
constexpr LineOfStory Five[] { { "Nori", "I hear her! But she's circling. She can't see the harbour.",
                                   "We have to get above the clouds.", Calf },
    { "You", "I have wings for gliding. That is a very long way up.", "", Friends },
    { "Nori", "Then take your end of the scarf. This time I'll pull.", "", Flight } };
constexpr LineOfStory Crown[] { { "Queen Saffron   /   Crownspire",
                                    "You tied the bell ropes back together? Oh, little one.",
                                    "The last time I rang that bell, the sea climbed the stairs.", Capital },
    { "Nori", "Mum would never hurt your town.", "", Calf },
    { "Queen Saffron", "She held the water back with her own two fins.",
        "I was afraid to call her into that storm again.", Capital },
    { "Queen Saffron", "Pip still sends a lantern out each winter, just in case.",
        "Go west. Ask him what came back.", Capital } };
constexpr LineOfStory Letters[] { { "A letter in violet ink",
                                      "Dear Nori, I've passed over your roof a hundred times.",
                                      "I can see the washing. I can't hear you.", Friends },
    { "A letter in violet ink", "If you ever forget the last note, try the trick we used",
        "when you were small. Put your chin to the floor.", Calf },
    { "Nori", "She used to hum through the floorboards to make me laugh.",
        "Where's the biggest floor on the island?", Calf },
    { "Pip", "Frostcoil. The whole harbour's one sheet of glass.", "And Nori? She signed every one of them.",
        Village } };
constexpr LineOfStory Ice[] { { "A voice under the ice",
                                  "One for the roof. Two for the sea. Three for the wind that",
                                  "carries me. Four for the little voice calling me...", Citadel },
    { "Nori", "Home. It ends on the word home.", "I thought I'd forgotten it. I was just scared to try.",
        Calf },
    { "Skadi", "The gale is feeding on that echo. Follow it south.",
        "Free the last note and the sky will open.", Citadel } };
constexpr LineOfStory Gale[] { { "Nori", "Home!", "", Calf },
    { "Across the water", "Something vast turns in the dark. The mountains answer.",
        "For the first time in three winters, it is utterly still.", Pod },
    { "Nori", "The low road goes over the houses. The high road is ours.", "Where should we meet her?",
        Friends } };
constexpr LineOfStory Low[] { { "Queen Saffron", "Open the shutters. Every window, every lantern.",
                                  "Let her see who she saved.", Capital },
    { "Nori", "Mum! Look at the town. They kept a light on for you.", "", Pod },
    { "One winter later", "On the night of the Lantern Post, the sea climbs one step.",
        "Two whales lean down to read a thousand letters.", Pod },
    { "Pip", "This one's for you. No stamp. Just a little blue freckle",
        "and a scarf that's been mended with starlight.", Friends } };
constexpr LineOfStory High[] { { "Above the last cloud",
                                   "No bells. No crowd. Just a blue fin, turning over to show",
                                   "a freckle in exactly the same place as Nori's.", Pod },
    { "Nori", "I did it, Mum. I sang the last note.", "", Calf },
    { "Mother", "I know. I felt it through the floor.", "", Pod },
    { "One winter later", "You wake to a familiar sneeze. There are two new holes",
        "in the washing and a very small whale in your garden.", Friends } };
constexpr std::array<Script, 5> Openers { One, Two, Three, Four, Five };
constexpr std::array<Script, 5> Replies { Crown, Letters, Ice, Gale, Low };
Script script(const Whalesong& s)
{
    if (s.scene == Scene::Intro) return Openers[s.chapter];
    if (s.chapter == 4 && s.highRoute) return High;
    return Replies[s.chapter];
}
Vec3 flat(Vec3 p)
{
    return { p.x, 0, p.z };
}
std::filesystem::path slot(const std::filesystem::path& dir)
{
    return dir / "whalesong.txt";
}
}
bool Songbook::save(const std::filesystem::path& dir) const
{
    auto tmp = slot(dir);
    tmp += ".tmp." + std::to_string(std::random_device { }());
    std::ofstream out(tmp);
    if (!out) return false;
    out << "WHALESONG_1 " << unlocked << ' ' << perfect << ' ' << endings << ' ' << highRoute << ' '
        << companion << ' ' << letters << '\n';
    out.close();
    std::error_code ec;
    if (out) {
        std::filesystem::rename(tmp, slot(dir), ec);
        if (!ec) return true;
    }
    std::filesystem::remove(tmp, ec);
    return false;
}
Songbook Songbook::load(const std::filesystem::path& dir)
{
    std::ifstream input(slot(dir));
    Songbook s;
    std::string tag;
    if (!(input >> tag >> s.unlocked >> s.perfect >> s.endings >> s.highRoute >> s.companion >> s.letters)
        || tag != "WHALESONG_1" || s.unlocked < 0 || s.unlocked >= int(Chapters.size()) || s.endings > 3
        || (s.endings && s.unlocked != 4) || s.perfect > 31 || s.letters > 31 || !(input >> std::ws).eof())
        return { };
    return s;
}

std::string_view Whalesong::melody() const
{
    if (flying() && highRoute) return "413214";
    return info().melody;
}
LineOfStory Whalesong::speech() const
{
    auto pages = script(*this);
    return pages[std::min(int(pages.size()) - 1, line)];
}
void Whalesong::turnPage()
{
    age = 0;
    if (++line < int(script(*this).size())) return;
    line = 0;
    if (scene == Scene::Intro)
        scene = Scene::Journey;
    else if (chapter == 3)
        scene = Scene::Choice;
    else
        scene = Scene::Finale;
}
void Whalesong::replay()
{
    scene = Scene::Listen;
    beat = .23f;
    listening = played = 0;
    lit = -1;
    flash = error = age = 0;
}
int Whalesong::listen(float dt)
{
    beat -= dt;
    if (beat > 0) return -1;
    auto tune = melody();
    if (listening == int(tune.size())) {
        scene = Scene::Echo;
        lit = -1;
        return -1;
    }
    beat += .62f;
    flash = .5f;
    return lit = tune[listening++] - '1';
}
bool Whalesong::strike(int note)
{
    if (scene != Scene::Echo || note < 0 || note > 3) return false;
    lit = note;
    flash = .38f;
    error = 0;
    if (melody()[played] - '1' != note) {
        ++missed;
        error = .64f;
        hint = true;
        return false;
    }
    if (++played == int(melody().size())) {
        scene = Scene::Reply;
        line = 0;
        age = 0;
    }
    return true;
}
void Whalesong::begin(Survival& game, int index, bool high)
{
    *this = Whalesong { };
    chapter = std::clamp(index, 0, 4);
    highRoute = high;
    auto add = [&](float x, float z) { path.push_back({ x, ground(x, z), z }); };
    switch (chapter) {
    case 0:
        add(0, 18);
        add(0, 11);
        add(0, 4);
        add(0, -3);
        add(0, -10);
        add(0, -17);
        break;
    case 1:
        add(0, -10);
        add(-6, -9);
        add(-13, -6);
        add(-15, 2);
        add(-21, 7);
        add(-28, 6);
        add(-33, 0);
        add(-32, -7);
        add(-29, -14);
        break;
    case 2:
        add(-18, 9);
        add(-8, 13);
        add(1, 11);
        add(10, 7);
        add(14, 0);
        add(19, -6);
        add(26, -3);
        break;
    case 3:
        add(26, 20);
        add(15, 24);
        add(4, 29);
        add(-8, 25);
        add(-4, 15);
        break;
    case 4:
        add(-4, 15);
        if (high) {
            add(-14, 22);
            add(-26, 16);
            add(-31, 3);
            add(-27, -13);
            add(-16, -25);
            add(-1, -31);
            add(17, -25);
            add(27, -13);
            add(29, 5);
            add(20, 17);
            add(6, 16);
        } else {
            add(-13, 10);
            add(-23, -4);
            add(-21, -14);
            add(-11, -19);
            add(0, -20);
            add(11, -14);
            add(20, -5);
            add(22, 9);
            add(17, 17);
            add(5, 22);
        }
        break;
    }
    game = Survival(1770 + chapter);
    game.elapsed = info().hour;
    game.realm.enemies.clear();
    game.stars.fill({ 0, 0, Radius * 4 });
    Vec3 start = path.front(), heading = normalized(flat(path[1] - start));
    auto behind = start - heading * 8;
    std::erase_if(game.nodes, [&](auto& n) {
        if (n.kind == Kind::Golden || n.kind == Kind::Apple) return true;
        if (flying()) return false;
        auto prev = behind;
        for (auto end : path) {
            Vec3 d = flat(end - prev), v = flat(n.pos - prev);
            float f = std::clamp(dot(d, v) / dot(d, d), 0.f, 1.f);
            if (length(v - d * f) < n.radius + 1.65f) return true;
            prev = end;
        }
        return false;
    });
    game.yaw = std::atan2(heading.x, -heading.z);
    game.body.front() = start + Vec3 { 0, HeadRadius, 0 };
    game.trail_.clear();
    for (int i = 0; i < 96; ++i)
        game.trail_.push_back(flat(start) - heading * (i * .121f));
    if (flying()) {
        game.lift_ = highRoute ? 12.f : 8.5f;
        game.body.front().y += game.lift_;
        for (auto& p : game.trail_)
            p.y = game.lift_;
    }
    game.followTrail(0);
    goal = 1;
}
float Whalesong::range(Vec3 p) const
{
    return length(flat(destination() - p));
}
float Whalesong::waveRadius() const
{
    return waveClock * 4.2f;
}
void Whalesong::step(Survival& g, float dt, Input in, bool follow)
{
    g.events.clear();
    if (scene != Scene::Journey || !(dt > 0) || !std::isfinite(dt)) return;
    if (!started && !(in.sprint || in.brake || in.turn || in.jump || in.dash || in.pulse || follow)) return;
    started = true;
    // Substeps keep dash pickups, steering assistance and shockwaves frame-rate independent.
    dt = std::min(1.f, dt);
    int count = int(std::ceil(dt * 120));
    dt /= count;
    for (int tick = 0; tick < count && scene == Scene::Journey; ++tick) {
        auto decay = [dt](float& v) { v = std::max(0.f, v - dt); };
        elapsed += dt;
        decay(stagger);
        decay(grace);
        decay(pulse);
        decay(cooldown);
        float gap = range(g.head());
        auto steer = in;
        if (follow && !in.turn) {
            auto delta = destination() - g.head();
            float angle = std::remainder(std::atan2(delta.x, -delta.z) - g.yaw, 2 * Pi);
            steer.turn = std::clamp(angle * 3.f, -1.f, 1.f);
            steer.brake |= std::abs(angle) > 1.f || (challenge() && gap < 3.35f);
        }
        if (chapter == 3) {
            waveClock = std::fmod(waveClock + dt, 3.7f);
            if (grace <= 0 && gap > 1.1f && std::abs(gap - waveRadius()) < .35f && g.lift_ < .65f
                && !g.dashRemaining && !pulse) {
                stagger = .52f;
                grace = 1.3f;
                struck = true;
                g.events.push_back(Event::Hit);
            }
        }
        if (in.pulse && cooldown <= 0 && stagger <= 0) {
            pulse = .48f;
            cooldown = .92f;
            origin = g.head();
            g.events.push_back(Event::Pulse);
        }
        steer.brake |= stagger > 0;
        g.hurt = 1;
        float height = (highRoute ? 12.f : 8.5f) + .5f * std::sin(elapsed * 1.7f) + (in.glide ? 3.f : 0);
        g.move(dt, steer, flying() ? height : 0.f);
        g.hurt = 0;
        g.stamina = 100;
        in.jump = in.pulse = in.dash = false;
        float reach = challenge() ? 5.7f : flying() ? 3.6f : 2.45f;
        if (challenge() && (pulse == 0 || range(origin) > reach)) continue;
        if (!challenge() && range(g.head()) > reach) continue;
        if ((chapter == 0 && g.airborne()) || (chapter == 1 && g.dashRemaining > 0)
            || (chapter == 2 && g.airborne()) || (chapter == 3 && goal + 1 == int(path.size()) && !struck)
            || (chapter == 4 && in.glide && g.lift_ > (highRoute ? 13.5f : 10.f)))
            letter = true;
        ++goal;
        waveClock = 0;
        grace = .75f;
        g.events.push_back(Event::Star);
        if (goal == int(path.size())) replay();
    }
}
}
