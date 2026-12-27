#pragma once
#include "FrontierLand.hpp"
#include <bitset>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace snakecraft::wild {
constexpr int WildCols = 96, WildRows = 72, DistrictCount = WildCols * WildRows;
constexpr float SunCycle = 360;
constexpr int DenLimit = 64, StockLimit = 999;
constexpr auto HeartFile = "wildheart.txt";
constexpr std::array<const char*, 10> BeastNames { "Sun hare", "Bristle boar", "Moon deer", "Dusk wolf",
    "Scorpion", "Bog toad", "Thornjaw", "Ashclaw", "Silkmoon", "Crowncoil" };
constexpr std::array<unsigned, 4> SigilTone { 0x63ffac, 0xff8740, 0xd09aff, 0xffdb68 };
constexpr std::array<const char*, 4> BreedNames { "Hatchling", "Ember asp", "Ice python", "Storm viper" };
constexpr std::array<const char*, 10> StockNames { "Berries", "Dew", "Wood", "Stone", "Herbs", "Eggs",
    "Amber", "Meat", "Scales", "Stew" };
enum class WeatherFront { Clear, Rain, Heat, Frost, Storm };
enum class Trail { Quest, Food, Water, Wood, Stone, Herb, Eggs, Amber, Den, Market, Hunt, Marker };
constexpr std::array<const char*, 12> TrailNames { "Story", "Food", "Water", "Timber", "Stone", "Herbs",
    "Eggs", "Amber", "Den", "Trading post", "Hunt", "Marker" };
enum class HeartCue {
    Gather,
    Strike,
    Coil,
    Venom,
    Attack,
    Kill,
    Hurt,
    Build,
    Camp,
    Buy,
    Evolve,
    Rank,
    Down,
    Rescue,
    Boss,
    Victory,
    NewDay,
    Error
};
enum class WildRecipe {
    Fire,
    Shelter,
    Garden,
    Cook,
    Remedy,
    Feed,
    Rest,
    Fangs,
    Armor,
    Flask,
    Ember,
    Ice,
    Storm,
    Rations,
    Tools,
    Count
};
constexpr std::array<const char*, int(WildRecipe::Count)> ProjectNames { "Light a campfire", "Build a lodge",
    "Grow a garden", "Cook two stews", "Make a poultice", "Stoke the fire", "Sleep until dawn",
    "Sharpen fangs", "Harden scales", "Weave a flask", "Ember asp", "Ice python", "Storm viper",
    "Buy provisions", "Buy materials" };
struct WildKeys {
    bool holdBite = false, holdSpit = false;
    bool left = false, right = false, go = false, brake = false, fast = false, guide = false, coil = false,
         bite = false, spit = false;
};
struct WildPilot {
    Vec3 p;
    float yaw = 0, speed = 0, health = 100, hunger = 76, thirst = 72, warmth = 96, stamina = 100, venom = 100;
    float hurt = 0, down = 0, bite = 0, spit = 0, squeeze = 0, grace = 0;
    int xp = 0, form = 0, fallen = 0;
    bool coiled = false;
    std::vector<Vec3> body;
    Trail trail = Trail::Quest;
    Vec3 marker;
    int level() const { return std::min(20, 1 + xp / 35); }
};
struct Beast {
    Vec3 p, home;
    float yaw = 0, life = 0, hp = 0, warning = 0, rush = 0, rest = 0, flash = 0, slow = 0;
    int kind = 0, site = -1, target = -1;
    bool boss() const { return kind >= 6; }
    bool hunter() const { return kind >= 3; }
    float size() const;
};
struct Forage {
    Vec3 p;
    int item, id;
};
struct Den {
    Vec3 p;
    int level = 1;
    float fuel = 240, crop = 0;
};
struct FangShot {
    Vec3 p;
    float yaw, time;
    int owner;
};
struct Waypoint {
    Vec3 p;
    std::string label;
};
struct HeartEvent {
    HeartCue cue;
    int pilot;
    std::string text;
};
struct Plan {
    std::array<int, 10> cost { };
    std::string benefit, blocked;
    bool ready() const { return blocked.empty(); }
};
Vec3 frontierWrap(Vec3 p);
Vec3 frontierDelta(Vec3 from, Vec3 to);
float frontierDistance(Vec3 a, Vec3 b);
Vec3 frontierSurface(Vec3 p, float rise = 0);
int districtAt(Vec3 p);
int districtId(int x, int z);
Vec3 districtCenter(int id);
int districtSite(int id); // -2 wilderness, -1 trading post, 0..3 boss shrine
std::string districtName(int id);
std::vector<Forage> forageAround(Vec3 p, float radius);
int animalFor(int biome, bool predator);

constexpr std::array<const char*, 12> CompanionNames { "Sprig", "Mango", "Flurry", "Coal", "Ripple", "Luna",
    "Pearl", "Bramble", "Iris", "Wisp", "Shale", "Pounce" };
constexpr std::array<int, 12> Offerings { 0, 1, 7, 3, 4, 5, 6, 2, 0, 9, 8, 7 };
constexpr std::array<const char*, 4> CompanionGifts { "Slower hunger", "Slower thirst", "Warmer scales",
    "Stronger venom" };
constexpr std::array<const char*, 12> OfferingText { "a berry", "a drop of dew", "a cut of meat", "a stone",
    "an herb", "an egg", "a piece of amber", "a log", "a berry", "a bowl of stew", "a scale",
    "a cut of meat" };
inline Vec3 clutchAt(int id)
{
    return districtCenter(id) + Vec3 { 17, 0, -14 };
}
struct Wildheart {
    explicit Wildheart(int party = 1);
    int players = 1;
    bool started = false, second = false;
    double age = 0;
    unsigned hatched = 0;
    std::array<int, 2> companion { -1, -1 };
    bool aided(int i, int group) const { return companion[i] >= 0 && companion[i] % 4 == group; }
    int clutchSite(int i, int biome) const;
    bool hatch(int i, int biome);
    int kills = 0, harvested = 0, drinks = 0, opened = 0;
    unsigned sigils = 0, breeds = 0;
    std::array<int, 10> bag { };
    std::array<int, 3> gear { };
    std::array<WildPilot, 2> snakes;
    std::bitset<DistrictCount> explored, ports, cleared;
    std::map<int, double> depleted;
    std::vector<Den> dens;
    std::vector<Beast> animals;
    std::vector<FangShot> shots;
    std::vector<HeartEvent> events;
    int day() const { return 1 + int((age + 30) / SunCycle); }
    float hour() const { return std::fmod(8 + age * 24 / SunCycle, 24.f); }
    float night() const;
    WeatherFront weather(int i) const;
    bool crowned() const { return sigils == 15; }
    int maxHP(int i) const;
    int nextBoss() const;
    int denNear(int i, float radius = 12) const;
    int marketNear(int i) const;
    int closestSite(int i, int type) const;
    bool available(int id) const;
    Waypoint destination(int i) const;
    void setParty(int count);
    void mark(int i, Vec3 p);
    bool warp(int i, int district);
    Plan recipe(int i, WildRecipe project) const;
    bool craft(int i, WildRecipe project);
    bool consume(int i, int item);
    void step(float seconds, std::array<WildKeys, 2> keys);
    bool save(const std::filesystem::path& dir) const;
    static std::optional<Wildheart> load(const std::filesystem::path& dir);

private:
    float refresh = 0;
    std::array<std::vector<Forage>, 2> forage;
    std::array<Vec3, 2> cachedAt { };
    void rebuild(int i);
    void follow(int i);
    void gain(int i, int xp);
    void add(int item, int n);
    void move(int i, const WildKeys& k, float dt);
    void collect(int i);
    void wildlife(float dt);
    void populate();
    void attack(int i, const WildKeys& k);
    void hit(int i, Beast& b, float damage);
    void wound(int i, float damage, bool starvation = false);
    void report(HeartCue cue, int i, std::string message = { });
    void revive(int i, bool rescued);
};
} // namespace snakecraft::wild
