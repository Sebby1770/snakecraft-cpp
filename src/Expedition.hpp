#pragma once

#include "Adventure.hpp"
#include "Evercoil.hpp"
#include "Wildheart.hpp"
#include "Island.hpp"
#include "Whalesong.hpp"
#include "Tidebound.hpp"
#include "SkyPost.hpp"
#include "Starcoil.hpp"
#include "PlanetCode.hpp"
#include <array>
#include <memory>

namespace snakecraft::wild {

enum class Page {
    Home,
    StarHub,
    Planets,
    Workshop,
    Crew,
    Maker,
    StarIntro,
    StarPlay,
    StarPause,
    StarResult,
    StarEnding,
    Harbor,
    PostOffice,
    Dispatch,
    Flight,
    SkyPause,
    SkyMap,
    Town,
    SkyResult,
    Chart,
    Prologue,
    Diving,
    DivePause,
    Debrief,
    Chapters,
    Story,
    Intermission,
    Play,
    Paused,
    Wardrobe,
    Photo,
    Growth,
    Market,
    Atlas,
    Help,
    Options,
    End,
    Courses,
    Finish,
    Classic,
    HeartPlay,
    HeartBook,
    HeartMap,
    HeartPause,
    HeartCrown,
    RangeTitle,
    RangePlay,
    RangePause,
    RangeGuide,
    RangeShop,
    RangeMap,
    RangePhoto,
    RangeConcert,
    RangeSongs,
    RangeHaven,
    RangeWonders,
    RangeDragons,
    RangeWin
};

class Expedition {
public:
    Expedition(SDL_Window* window, Canvas& canvas, const std::filesystem::path& data,
        std::optional<unsigned> seed = { }, std::filesystem::path pictures = { });
    void event(const SDL_Event& event);
    void advance(double seconds);
    void render();
    bool running() const { return active_ && (!classic_ || classic_->running()); }
    Page page() const { return page_; }
    const Whalesong& story() const { return tale_; }
    const Dive& dive() const { return dive_; }
    const DragonFlight& flight() const { return flight_; }
    const Wildheart& heart() const { return heart_; }
    const Evercoil& range() const { return range_; }
    const Starcoil& star() const { return stars_; }
    const Skyhold& skyhold() const { return post_ ? post_->flight : sky_; }
    const SkyPost* post() const { return post_ ? &*post_ : nullptr; }
    bool ready() const { return ready_; }
    const SkyRush* race() const { return rush_ ? &*rush_ : nullptr; }
    const Survival& game() const { return game_; }

private:
    enum class Action {
        HeartSolo,
        HeartDuo,
        HeartJourney,
        RangeBegin,
        RangeDuo,
        RangeGuide,
        RangeResume,
        RangeHome,
        RangeMap,
        RangeShop,
        RangeBuy,
        RangePhoto,
        Wonders,
        Dragons,
        RangeBack,
        RangeLegacy,
        Concert,
        Songs,
        HavenMenu,
        FlySong,
        Bond,
        BuildHaven,
        TrackHaven,
        CloseJournal,
        RaceTogether,
        StarHub,
        StarDuo,
        Farfield,
        AtlasStars,
        OpenWorld,
        StarLaunch,
        StarResume,
        StarExit,
        StarRetry,
        StarFinish,
        StartRally,
        Workshop,
        Enhance,
        Crew,
        Recruit,
        MakeCourse,
        RaceCourse,
        GiveSuns,
        KeepSuns,
        Harbor,
        PostOffice,
        RunPost,
        RetryPost,
        Campaign,
        Patrol,
        Depart,
        SkyMap,
        SkySelect,
        SkyWarp,
        SkyChest,
        Town,
        Construct,
        SkyResume,
        SkyPause,
        SkyNext,
        SkyRetry,
        SkyDawn,
        SkyDusk,
        Boon,
        SkyHome,
        SkyRest,
        Chart,
        Reef,
        Wreck,
        City,
        FreeSwim,
        Riptide,
        Plunge,
        HighTide,
        DeepTide,
        DivePause,
        DiveResume,
        DiveNext,
        DiveRetry,
        Seek,
        Book,
        Mail,
        Chapter1,
        Chapter2,
        Chapter3,
        Chapter4,
        Chapter5,
        StoryNext,
        StoryBack,
        Hear,
        Note1,
        Note2,
        Note3,
        Note4,
        ShowNotes,
        LowPath,
        HighPath,
        StoryRetry,
        StoryResume,
        StoryPause,
        Courses,
        RunA,
        RunB,
        RunC,
        NextCourse,
        Dash,
        Ghost,
        Jump,
        Growth,
        Market,
        Atlas,
        Pulse,
        Scales,
        Lungs,
        Range,
        Ember,
        Glacier,
        Tempest,
        Claim,
        Meal,
        Heal,
        Trade,
        Capital,
        Village,
        Citadel,
        Nova,
        King,
        Wardrobe,
        Previous,
        Next,
        Equip,
        Photo,
        Shutter,
        ReturnGame,
        New,
        Load,
        Save,
        Retry,
        Pause,
        Resume,
        Start,
        Help,
        Options,
        Classic,
        Back,
        Music,
        Sound,
        Motion,
        Zoom,
        Fullscreen,
        Home,
        Endless,
        Craft,
        Build
    };
    struct Button {
        SDL_Rect area;
        Action action;
    };
    void menu(Page next);
    void activate(Action action);
    void begin(Survival run);
    void key(SDL_Keycode k, bool down);
    int hit(SDL_Point at) const;
    void initAudio();
    void storePreferences() const;
    void cue(Event event);
    void notify(std::string message);
    void button(Action action, SDL_Rect rect, const std::string& label, Sprite icon = Sprite::Count,
        const std::string& value = "");
    void home();
    Wildheart heart_;
    bool heartCover_ = true, heartSaved_ = false, heartCorrupt_ = false, heartError_ = false;
    int bookRow_ = 0, bookTab_ = 0, heartPilot_ = 0, mapDistrict_ = 0;
    float heartSaveClock_ = 0, heartTime_ = 0;
    std::array<WildKeys, 2> heartKeys_ { };
    bool mouseBite_ = false, mouseVenom_ = false, mouseRight_ = false, mouseCoil_ = false;
    bool inHeart() const { return page_ >= Page::HeartPlay && page_ <= Page::HeartCrown; }
    void heartStart(int players);
    void heartHome();
    void heartSave(bool manual = false);
    void heartInput(SDL_Keycode k, bool down);
    bool heartPointer(const SDL_Event& e);
    void heartStep(float dt);
    void heartEvents();
    void heartRender();
    void heartHud(int pilot);
    void heartBook();
    void heartMap();
    void heartOverlay();
    void heartTitle();
    int brood_ = 0;
    void heartNest();
    void heartCraft();
    bool inRange() const { return page_ >= Page::RangeTitle && page_ <= Page::RangeWin; }
    void rangeAction(Action action);
    void rangeInput(SDL_Keycode k, bool down);
    bool rangePointer(const SDL_Event& e);
    void rangeAdvance(float dt);
    void rangeRender();
    void rangeHud(int player);
    void rangeTitle();
    void browsePanorama(int direction);
    int titleDragon_ = 0;
    enum class DragonStage { Gallery, Battle, Pause, Result, Reunion };
    DragonStage dragonStage_ = DragonStage::Gallery;
    Page dragonFrom_ = Page::RangeTitle;
    DragonFlight flight_;
    int dragonKind_ = 0, dragonParty_ = 1, dragonPilot_ = 0, dragonAward_ = 0;
    bool dragonAssist_ = false;
    float dragonClock_ = 0, dragonRescuedAt_ = 0;
    void openDragons();
    void dragonKey(SDL_Keycode key);
    void dragonClick(SDL_Point point);
    void dragonRender();
    void dragonAdvance(float seconds);
    void dragonSound();
    void openWonders();
    void studioKey(SDL_Keycode key);
    void studioClick(SDL_Point p);
    void studioView();
    void studioRender();
    void studioCapture();
    void frameShot(int preset);
    Page albumFrom_ = Page::RangeTitle;
    int albumRegion_ = 0, albumPlayer_ = 0, hour_ = 0, film_ = 0, framing_ = 0;
    bool showRangeHud_ = true;
    void concertMenu();
    void concertStep(float dt);
    void concertKey(SDL_Keycode k);
    void songMenu();
    struct Performance {
        float now = 0;
        int next = 0, hits = 0, combo = 0, longest = 0, beat = -1;
        bool live = false, award = false;
        float feedback = 0;
        int lane = -1;
        bool paused = false;
    } show_;
    Page concertFrom_ = Page::RangeSongs;
    void havenMenu();
    void wildAction(Action action);
    void browseSongs(int direction);
    void wildParty(int player);
    int songRegion_ = 0, songPlayer_ = 0;
    Page journalFrom_ = Page::RangeTitle;
    void rangeDialog();
    void rangeChart();
    void chartPick(SDL_Point at, bool pin);
    void makeChart();
    void rangeSave(bool manual = false);
    void rangeTravel(int region, RangeGoal goal);
    Evercoil range_;
    std::array<RangeKeys, 2> rangeKeys_{ };
    std::array<float, 2> rangeYaw_{ };
    float autosave_ = 0, rangeLook_ = 0;
    int chartPlayer_ = 0, chartRegion_ = 0, shopPlayer_ = 0, panorama_ = 0;
    bool rangeSaved_ = false, rangeCorrupt_ = false, rangeError_ = false;
    Page guideFrom_ = Page::RangeTitle;
    Texture chartTexture_;

    void homeScene(Action action);
    bool menuPointer(const SDL_Event& event);
    void browseGlobe(int step);
    int homeWorld_ = 7;
    float globeSpin_ = 0;
    std::array<Texture, 8> postcards_;
    static constexpr SDL_Rect ChangeSector { 61, 127, 456, 54 };
    void sectorTab();
    void openSector(int sector);
    int sector_ = 1;
    bool inStars() const { return page_>=Page::StarHub && page_<=Page::StarEnding; }
    void starAction(Action action);
    void starInput(SDL_Keycode key, bool down);
    void starStep(float dt);
    void makerInput(SDL_Keycode k);
    void makerScene(float t);
    void saveCourse();
    PlanetCode course_;
    int cursor_=0, nest_=0;
    bool makerError_=false, makerCorrupt_=false;
    void starScene();
    void starMenu();
    void starDialog();
    void starHud(int player);
    void saveStars();
    StarBook starBook_;
    Starcoil stars_;
    std::array<CoilKeys, 2> coilKeys_{};
    int party_=1, planet_=0;
    bool starCorrupt_=false, starError_=false, starPhoto_=false, starHigh_=false;
    bool inSky() const { return page_ >= Page::Harbor && page_ <= Page::SkyResult; }
    void skyAction(Action a);
    void skyInput(SDL_Keycode k,bool down);
    void skyStep(float dt);
    void skyScene();
    void skyMap();
    int skyMapHit(SDL_Point point) const;
    void skyTown();
    void skyDialog();
    void skyHud();
    void skyHub();
    void saveSky();
    void postOffice();
    void postDialog();
    void postStep(float dt);
    std::optional<SkyPost> post_;
    PostRecords times_;
    bool postError_ = false, postCorrupt_ = false, personalBest_ = false;
    SkyLedger ledger_;
    Skyhold sky_;
    Pilot pilot_;
    bool skyHigh_=false, skyPhoto_=false, skyError_=false, skyCorrupt_=false;
    bool underwater() const { return page_ >= Page::Chart && page_ <= Page::Debrief; }
    void tideAction(Action action);
    void tideInput(SDL_Keycode k, bool down);
    void tideStep(float dt);
    void tideScene();
    void chart();
    void diveHud();
    void seaDialog();
    void saveTides();
    bool withTavi() const { return !rush_ && tides_.endings && tides_.companion; }
    Dive dive_;
    TideLog tides_;
    Swim swim_;
    enum class Voyage { Story, Explore, Riptide };
    Voyage voyage_ = Voyage::Story;
    bool divePhoto_ = false, tideRecord_ = false, tideError_ = false;
    void book();
    bool reading_ = false;
    void letters();
    void startStory(int chapter);
    void storyAction(Action a);
    void storyInput(SDL_Keycode k, bool down);
    void storyStep(float dt);
    void storyScene();
    void storyHud();
    void storyMusic();
    void storyTalk();
    void saveBook();
    bool withNori() const { return !rush_ && book_.endings && book_.companion; }
    void coursePreview(int index);
    void startRace(int index);
    void raceStep(float dt, Input input);
    void raceHud();
    void courseMenu();
    void raceDialog();
    void actions();
    void badge(int x, int y, int medal);
    const FlightRecord* ghost() const;
    void crest(int x, int y, Color c);
    void wardrobe();
    static SDL_Rect swatch(std::size_t i);
    void photo();
    void capturePhoto();
    void unlockOutfits();
    void adjustLens(SDL_Keycode key);
    bool unlocked(std::size_t i) const { return (owned_ & (1u << i)) != 0; }
    void backdrop();
    void dialog();
    void help();
    void hud();
    void map();
    void kingdomAction(Action action);
    void kingdomHud();
    void mapPins(int x, int y, float scale, float yaw, bool large);
    void growth();
    void market();
    void atlas();
    int atlasHit(SDL_Point at) const;
    void fieldGuide();
    void coin(int x, int y);
    void castle(int x, int y, int town, int unit);
    void compass(int x, int y, Vec3 target, Color color);
    void hotkey(int x, int y, const std::string& key, const std::string& label);
    void glass(SDL_Rect rect, int alpha = 201);

    SDL_Window* window_;
    Canvas& c_;
    std::filesystem::path data_, pictures_;
    PhotoLens lens_;
    bool shutter_ = false, guides_ = true;
    int target_ = 0;
    bool guide_ = false;
    unsigned owned_ = 0b11; // Sprout and Lagoon
    std::size_t wearing_ = 0, browsing_ = 0;
    std::optional<unsigned> seed_;
    World icons_;
    Island island_;
    Survival game_;
    Whalesong tale_;
    Songbook book_;
    bool bookError_ = false;
    std::optional<SkyRush> rush_;
    std::array<FlightRecord, RushCourses.size()> records_;
    FlightRecord lap_;
    bool newBest_ = false, showGhost_ = true;
    float splitUntil_ = 0;
    std::string split_;
    std::unique_ptr<Audio> sound_;
    std::unique_ptr<Adventure> classic_;
    Page page_ = Page::RangeTitle, parent_ = Page::Home;
    Input input_;
    bool left_ = false, right_ = false, orbit_ = false, rear_ = false;
    bool rest_ = false;
    bool canRest() const;
    float offset_ = 0;
    float viewYaw() const { return angle_ + offset_ + (rear_ ? Pi : 0.f); }
    bool active_ = true, ready_ = true, saved_ = false;
    bool music_ = true, effects_ = true, motion_ = true;
    int zoom_ = 1, focus_ = 0, best_ = 0;
    float time_ = 0, angle_ = 0, clock_ = 0, until_ = 0;
    std::string notice_;
    std::vector<Button> buttons_;
};
} // namespace snakecraft::wild
