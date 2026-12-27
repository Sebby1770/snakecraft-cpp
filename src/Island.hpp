#pragma once

#include "FlightRecord.hpp"
#include "Starfall.hpp"
#include "Survival.hpp"

namespace snakecraft::wild {

struct Whalesong;
struct Dive;
struct Evercoil;
struct DragonFlight;
struct Wildheart;
struct Starcoil;
struct PlanetCode;
enum class StarView { Cover, Atlas, Play, Crew, Intro, Win, Lanterns, Suns };
struct Skyhold;
struct SkyPost;
enum class SkyView { Title, Harbor, World, Village, Ending };
enum class DiveView { Title, Chart, Arcade, Intro, Swim, End };
class Island {
public:
    explicit Island(Canvas& canvas);
    void draw(const Survival& game, float time, float yaw, float zoom, bool preview = false,
        std::size_t outfit = 0, const PhotoLens* lens = nullptr, int market = -1,
        Form previewForm = Form::Hatchling, bool ascended = false, const SkyRush* rush = nullptr,
        const FlightRecord* ghost = nullptr, bool nori = false, const Whalesong* story = nullptr, bool tavi = false);
    void ocean(const Dive& dive, float time, float yaw, std::size_t outfit, DiveView view,
        const PhotoLens* lens = nullptr);
    void panorama(const Evercoil& world, float t, int region, int hour, int film);
    void dragonGallery(const Evercoil& world, float t, int kind, bool reunion, bool cover, std::size_t outfit);
    void heartCover(float t, std::size_t outfit);
    void heartScene(const Wildheart& g, int i, float t, float zoom, std::size_t outfit, bool motion);
    int dragonLane(SDL_Point point) const;
    void dragonBattle(const Evercoil& world, const DragonFlight& fight, float t, std::size_t outfit, bool motion);
    void rangeCover(const Evercoil& world, float t, std::size_t outfit, int region);
    void concertView(const Evercoil& world,float t,int region,float beat,bool finale);
    void songView(const Evercoil& world, float t, int region);
    void havenView(const Evercoil& world, float t);
    void rangeScene(const Evercoil& world, float t, std::size_t outfit, int player, float yaw, float zoom,
        const PhotoLens* lens = nullptr, int hour = 0, int film = 0);
    void raceCover(float time, std::size_t outfit);
    void launchScene(float t, std::size_t outfit, int world, float rotation, bool duo);
    void previewCourse(const PlanetCode& course,int cursor,int nest,float time);
    void starWorld(const Starcoil& game,float time,std::size_t outfit,StarView view,int index=0,const PhotoLens* lens=nullptr);
    void skyWorld(const Skyhold& sky,float time,float yaw,std::size_t outfit,SkyView view,
        const PhotoLens* lens=nullptr, int site=-1, const SkyPost* post=nullptr);
    void storyView(const Survival& g, const Whalesong& s, float time, std::size_t outfit, bool cover);
    Vec3 project(Vec3 p) const { return r.project(p); }
    void effect(Event type, Vec3 pos, float time);
    void reset() { bursts_.clear(); }
    static float nightLevel(float phase);

private:
    struct Patch {
        Vec3 a, b, c;
        Color color;
    };
    struct Herb {
        Vec3 pos;
        float size, angle;
        int type;
    };
    struct Burst {
        Vec3 p;
        float time;
        Color color;
    };
    void journey(const Survival& g, const Whalesong& s);
    void landscape();
    void sky();
    void foliage();
    void tree(Vec3 p, float size, int style);
    void fruit(Vec3 p, float size, bool gold);
    void crystal(Vec3 p, float size);
    void rock(Vec3 p, float size);
    void fire(Vec3 p, float size);
    void wolf(const Wolf& wolf);
    void snake(const std::vector<Vec3>& body, float yaw, bool shield, bool hit);
    void shadows(const Survival& game);
    void showcase();
    void particles();

    Vec3 nearLane_ { }, farLane_ { };
    Raster r;
    Form form_ = Form::Hatchling;
    bool ascended_ = false;
    Outfit suit_ = Outfits[0];
    float time_ = 0;
    bool preview_ = false;
    std::vector<Patch> ground_;
    std::vector<Herb> herbs_;
    std::vector<Burst> bursts_;
};

} // namespace snakecraft::wild
