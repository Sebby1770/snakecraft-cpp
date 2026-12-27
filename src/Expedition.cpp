#include "Expedition.hpp"
#include <algorithm>
#include <bit>
#include <fstream>
#include <random>

namespace snakecraft::wild {
namespace {
constexpr const char* Slot = "survival.txt";
constexpr const char* OptionsFile = "survival-settings.txt";
}

Expedition::Expedition(SDL_Window* window, Canvas& canvas, const std::filesystem::path& data,
    std::optional<unsigned> seed, std::filesystem::path pictures)
    : window_(window)
    , c_(canvas)
    , data_(data)
    , pictures_(pictures.empty() ? data / "photos" : std::move(pictures))
    , seed_(seed)
    , icons_(canvas)
    , island_(canvas)
    , game_(1770)
{
    std::error_code ec;
    saved_ = std::filesystem::is_regular_file(data_ / Slot, ec);
    bool music, effects, motion;
    int zoom, best;
    std::ifstream preferences(data_ / OptionsFile);
    if (preferences >> music >> effects >> motion >> zoom >> best && zoom >= 0 && zoom <= 2) {
        music_ = music;
        effects_ = effects;
        motion_ = motion;
        zoom_ = zoom;
        best_ = std::max(0, best);
        unsigned owned;
        std::size_t wearing;
        if (preferences >> owned >> wearing) {
            owned_ |= owned & ((1u << Outfits.size()) - 1);
            if (wearing < Outfits.size() && unlocked(wearing)) wearing_ = wearing;
        }
    }
    for (int i = 0; i < int(records_.size()); ++i)
        records_[i] = FlightRecord::load(data_, i);
    if (std::all_of(records_.begin(), records_.end(), [](const auto& record) { return record.seconds > 0; }))
        owned_ |= 1u << 6;
    preferences >> showGhost_;
    book_ = Songbook::load(data_);
    tides_ = TideLog::load(data_);
    if (tides_.endings) owned_ |= 1u << 7;
    if (auto log=SkyLedger::load(data_)) ledger_=*log;
    else skyCorrupt_=std::filesystem::is_regular_file(data_/"skyhold.txt",ec);
    if (auto times=PostRecords::load(data_)) times_=*times;
    else postCorrupt_=std::filesystem::is_regular_file(data_/"skypost.txt",ec);
    if (ledger_.endings) owned_ |= 1u << 8;
    if (auto data = StarBook::load(data_))
        starBook_ = *data;
    else
        starCorrupt_ = std::filesystem::is_regular_file(data_ / "starcoil.txt", ec);
    if (auto spec = PlanetCode::load(data_))
        course_ = *spec;
    else
        makerCorrupt_ = std::filesystem::is_regular_file(data_ / "planet-maker.txt", ec);
    if (starBook_.endings) owned_ |= 1u << 9;
    if (starBook_.farEndings) owned_ |= 1u << 10;
    if (auto world = Evercoil::load(data_)) {
        range_ = std::move(*world);
        rangeSaved_ = true;
    } else {
        rangeCorrupt_ = std::filesystem::is_regular_file(data_ / "evercoil.txt", ec);
    }
    if (auto wilderness = Wildheart::load(data_)) {
        heart_ = std::move(*wilderness);
        heartSaved_ = true;
    } else
        heartCorrupt_ = std::filesystem::exists(data_ / HeartFile, ec);
    initAudio();
}

void Expedition::initAudio()
{
    sound_ = std::make_unique<Audio>();
    sound_->setWilderness(true);
    sound_->setWildheart(
        inHeart() ? frontierBiome(heart_.snakes[0].p) : (page_ == Page::RangeTitle && heartCover_ ? 0 : -1),
        .12f);
    sound_->setDragon(page_ == Page::RangeTitle && !heartCover_ ? titleDragon_ : -1, .05f);
    sound_->setCosmos(page_ == Page::Home ? 0 : -1);
    sound_->setSky(page_ == Page::RangeTitle && !heartCover_ ? 0 : -1);
    sound_->setMusic(music_);
    sound_->setEffects(effects_);
}

void Expedition::storePreferences() const
{
    std::ofstream(data_ / OptionsFile)
        << music_ << ' ' << effects_ << ' ' << motion_ << ' ' << zoom_ << ' ' << best_ << ' ' << owned_ << ' '
        << wearing_ << ' ' << showGhost_ << '\n';
}

void Expedition::unlockOutfits()
{
    unsigned mask = 0;
    if (game_.realm.kingDefeated) mask |= 1u << 5;
    if (game_.eaten >= 10) mask |= 1u << 2;
    if (game_.hasCompanion()) mask |= 1u << 3;
    if (game_.status == Status::Won || game_.endless) mask |= 1u << 4;
    unsigned earned = mask & ~owned_;
    if (!earned) return;
    owned_ |= earned;
    storePreferences();
    notify(std::string("New outfit!   ") + Outfits[std::countr_zero(earned)].name);
    sound_->play(Cue::Unlock);
}

void Expedition::menu(Page next)
{
    if (next == Page::Options || next == Page::Help || next == Page::Wardrobe) parent_ = page_;
    if (next == Page::Wardrobe) browsing_ = wearing_;
    guide_ = false;
    swim_ = { };
    pilot_ = { };
    coilKeys_ = { };
    rangeKeys_ = { };
    heartKeys_ = { };
    mouseBite_ = mouseVenom_ = mouseCoil_ = mouseRight_ = false;
    rangeLook_ = 0;
    if (next == Page::Photo) {
        divePhoto_ = page_ == Page::Diving;
        skyPhoto_ = page_ == Page::Flight;
        starPhoto_ = page_ == Page::StarPlay;
        lens_ = starPhoto_ ? PhotoLens { 0, .52f, 12.f } : PhotoLens { viewYaw() };
        guides_ = true;
    }
    shutter_ = false;
    buttons_.clear();
    focus_ = 0;
    notice_.clear();
    // Holding Space through a photo should resume the same glide. Release
    // events and focus loss still cancel the held action in the studio.
    bool keepFlight = (next == Page::Photo || page_ == Page::Photo) && input_.glide;
    left_ = right_ = rear_ = orbit_ = rest_ = false;
    offset_ = 0;
    input_ = { };
    input_.glide = keepFlight;
    if (next == Page::Home) {
        rush_.reset();
        sound_->setRacing(false);
        game_ = Survival(1770);
        angle_ = 0;
        island_.reset();
        sound_->setNight(0);
    }
    page_ = next;
    sound_->setWildheart(
        inHeart() ? frontierBiome(heart_.snakes[0].p) : (page_ == Page::RangeTitle && heartCover_ ? 0 : -1),
        .12f);
    sound_->setDragon(page_ == Page::RangeTitle && !heartCover_ ? titleDragon_ : -1, .05f);
    sound_->setConcert(page_ == Page::RangeConcert);
    if (next != Page::Photo) divePhoto_ = skyPhoto_ = starPhoto_ = false;
    sound_->setOcean(underwater() || divePhoto_ ? dive_.zone : -1);
    sound_->setSky(
        inSky() || skyPhoto_ || (inRange() && !(heartCover_ && page_ == Page::RangeTitle)) ? 0 : -1);
    sound_->setCosmos(inStars() || starPhoto_ || next == Page::Home ? 0 : -1);
    sound_->setStory(next == Page::Story || next == Page::Chapters || next == Page::Intermission);
    sound_->setPaused(page_ != Page::HeartPlay && page_ != Page::RangePlay && page_ != Page::RangeTitle
        && page_ != Page::RangeWonders && page_ != Page::Play && page_ != Page::Home
        && page_ != Page::Chapters && page_ != Page::Story && page_ != Page::Diving && page_ != Page::Chart
        && page_ != Page::Prologue && page_ != Page::Debrief && (!inSky() || page_ == Page::SkyPause)
        && (!inStars() || page_ == Page::StarPause));
}

void Expedition::notify(std::string message)
{
    notice_ = std::move(message);
    until_ = clock_ + 2.3f;
}

void Expedition::begin(Survival run)
{
    rush_.reset();
    sound_->setRacing(false);
    menu(Page::Play);
    game_ = std::move(run);
    target_ = 0;
    while (target_ < 3 && (game_.realm.visited & (1u << target_)))
        ++target_;
    if (target_ == 3 && !game_.realm.kingDefeated) target_ = 4;
    ready_ = true;
    angle_ = game_.yaw;
    island_.reset();
    sound_->setNight(Island::nightLevel(game_.phase()));
    sound_->play(Cue::Start);
}

void Expedition::activate(Action action)
{
    switch (action) {
    case Action::HeartSolo: return heartStart(1);
    case Action::HeartDuo: return heartStart(2);
    case Action::HeartJourney:
        heartCover_ = !heartCover_;
        menu(Page::RangeTitle);
        sound_->play(Cue::Select);
        return;
    case Action::Concert:
    case Action::Songs:
    case Action::HavenMenu:
    case Action::FlySong:
    case Action::Bond:
    case Action::BuildHaven:
    case Action::TrackHaven:
    case Action::CloseJournal:
    case Action::RaceTogether:
        return wildAction(action);
    case Action::Dragons: return openDragons();
    case Action::Wonders: return openWonders();
    case Action::RangeBegin:
    case Action::RangeDuo:
    case Action::RangeGuide:
    case Action::RangeResume:
    case Action::RangeHome:
    case Action::RangeMap:
    case Action::RangeShop:
    case Action::RangeBuy:
    case Action::RangePhoto:
    case Action::RangeBack:
    case Action::RangeLegacy:
        return rangeAction(action);
    case Action::StarHub:
    case Action::StarDuo:
    case Action::Farfield:
    case Action::AtlasStars:
    case Action::OpenWorld:
    case Action::StarLaunch:
    case Action::StarResume:
    case Action::StarExit:
    case Action::StarRetry:
    case Action::StarFinish:
    case Action::StartRally:
    case Action::Workshop:
    case Action::Enhance:
    case Action::Crew:
    case Action::Recruit:
    case Action::MakeCourse:
    case Action::RaceCourse:
    case Action::GiveSuns:
    case Action::KeepSuns:
        return starAction(action);
    case Action::PostOffice:
    case Action::RunPost:
    case Action::RetryPost:
    case Action::Harbor:
    case Action::Campaign:
    case Action::Patrol:
    case Action::Depart:
    case Action::SkyMap:
    case Action::SkySelect:
    case Action::SkyWarp:
    case Action::SkyChest:
    case Action::Town:
    case Action::Construct:
    case Action::SkyResume:
    case Action::SkyPause:
    case Action::SkyNext:
    case Action::SkyRetry:
    case Action::SkyDawn:
    case Action::SkyDusk:
    case Action::Boon:
    case Action::SkyHome:
    case Action::SkyRest:
        return skyAction(action);
    case Action::Chart:
    case Action::Reef:
    case Action::Wreck:
    case Action::City:
    case Action::FreeSwim:
    case Action::Riptide:
    case Action::Plunge:
    case Action::HighTide:
    case Action::DeepTide:
    case Action::DivePause:
    case Action::DiveResume:
    case Action::DiveNext:
    case Action::DiveRetry:
    case Action::Seek:
        return tideAction(action);
    case Action::Book:
    case Action::Mail:
    case Action::Chapter1:
    case Action::Chapter2:
    case Action::Chapter3:
    case Action::Chapter4:
    case Action::Chapter5:
    case Action::StoryNext:
    case Action::StoryBack:
    case Action::Hear:
    case Action::Note1:
    case Action::Note2:
    case Action::Note3:
    case Action::Note4:
    case Action::ShowNotes:
    case Action::LowPath:
    case Action::HighPath:
    case Action::StoryRetry:
    case Action::StoryResume:
    case Action::StoryPause:
        return storyAction(action);
    case Action::Courses: {
        int index = rush_ ? rush_->course : 0;
        menu(Page::Courses);
        focus_ = index;
        coursePreview(index);
        break;
    }
    case Action::RunA:
    case Action::RunB:
    case Action::RunC:
        startRace(int(action) - int(Action::RunA));
        break;
    case Action::NextCourse:
        startRace((rush_->course + 1) % int(RushCourses.size()));
        break;
    case Action::Ghost:
        showGhost_ = !showGhost_;
        storePreferences();
        sound_->play(Cue::Select);
        break;
    case Action::Dash:
        ready_ = false;
        input_.dash = true;
        break;
    case Action::Jump:
        ready_ = false;
        input_.jump = true;
        break;
    case Action::Growth:
        menu(Page::Growth);
        break;
    case Action::Atlas:
        menu(Page::Atlas);
        focus_ = target_;
        break;
    case Action::Market:
        if (townAt(game_.head()) < 0)
            notify("Travel to a town to trade");
        else if (game_.airborne())
            notify("Land to meet the town keeper");
        else
            menu(Page::Market);
        break;
    case Action::Pulse:
        input_.pulse = true;
        ready_ = false;
        break;
    case Action::Scales:
    case Action::Lungs:
    case Action::Range:
    case Action::Ember:
    case Action::Glacier:
    case Action::Tempest:
    case Action::Claim:
    case Action::Meal:
    case Action::Heal:
    case Action::Trade:
    case Action::Capital:
    case Action::Village:
    case Action::Citadel:
    case Action::Nova:
    case Action::King:
        kingdomAction(action);
        break;
    case Action::Photo:
        menu(Page::Photo);
        break;
    case Action::Shutter:
        shutter_ = true;
        break;
    case Action::ReturnGame:
        menu(starPhoto_ ? Page::StarPlay : skyPhoto_ ? Page::Flight : divePhoto_ ? Page::Diving : Page::Play);
        break;
    case Action::Wardrobe:
        menu(Page::Wardrobe);
        break;
    case Action::Next:
    case Action::Previous:
        notice_.clear();
        browsing_ = (browsing_ + (action == Action::Next ? 1 : Outfits.size() - 1)) % Outfits.size();
        sound_->play(Cue::Select);
        break;
    case Action::Equip:
        if (unlocked(browsing_)) {
            wearing_ = browsing_;
            storePreferences();
            sound_->play(Cue::Select);
            menu(parent_);
        } else {
            notify(Outfits[browsing_].goal);
            sound_->play(Cue::Error);
        }
        break;
    case Action::New:
        begin(Survival(seed_ ? *seed_ : std::random_device { }()));
        break;
    case Action::Retry:
        if (rush_)
            startRace(rush_->course);
        else
            begin(Survival(game_.seed));
        break;
    case Action::Load:
        if (auto run = Survival::load(data_ / Slot)) {
            begin(std::move(*run));
            notify("Survival game loaded");
            unlockOutfits();
        } else
            notify("No readable survival save");
        break;
    case Action::Save:
        if (game_.save(data_ / Slot)) {
            saved_ = true;
            notify("Survival game saved");
            sound_->play(Cue::Save);
        } else
            notify("Could not write a save");
        break;
    case Action::Start:
        ready_ = false;
        break;
    case Action::Resume:
        menu(Page::Play);
        break;
    case Action::Pause:
        menu(Page::Paused);
        break;
    case Action::Help:
        if (page_ == Page::Help) {
            guide_ = !guide_;
            focus_ = 0;
        } else
            menu(Page::Help);
        break;
    case Action::Options:
        menu(Page::Options);
        break;
    case Action::Back:
        menu(parent_);
        break;
    case Action::Home:
        menu(Page::Home);
        break;
    case Action::Endless:
        game_.continueEndless();
        menu(Page::Play);
        ready_ = true;
        break;
    case Action::Classic:
        menu(Page::Classic);
        sound_.reset();
        classic_ = std::make_unique<Adventure>(window_, c_, data_, seed_);
        break;
    case Action::Music:
        music_ = !music_;
        sound_->setMusic(music_);
        storePreferences();
        break;
    case Action::Sound:
        effects_ = !effects_;
        sound_->setEffects(effects_);
        storePreferences();
        break;
    case Action::Motion:
        motion_ = !motion_;
        storePreferences();
        break;
    case Action::Zoom:
        zoom_ = (zoom_ + 1) % 3;
        storePreferences();
        break;
    case Action::Fullscreen: {
        bool full = (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0;
        if (SDL_SetWindowFullscreen(window_, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
            notify("Fullscreen unavailable");
        break;
    }
    case Action::Craft:
        ready_ = false;
        input_.craft = true;
        break;
    case Action::Build:
        ready_ = false;
        input_.build = true;
        break;
    }
}

void Expedition::key(SDL_Keycode k, bool down)
{
    if (inHeart() && k != SDLK_q && k != SDLK_F11 && k != SDLK_f && k != SDLK_m) return heartInput(k, down);
    if (inRange() && k != SDLK_q && k != SDLK_F11 && k != SDLK_f && k != SDLK_m)
        return rangeInput(k, down);
    if (down && page_ == Page::Home && (k == SDLK_ESCAPE || k == SDLK_l)) return menu(Page::RangeTitle);
    if (inStars() && k != SDLK_q && k != SDLK_F11 && k != SDLK_f && k != SDLK_m) return starInput(k, down);
    if (inSky() && k != SDLK_q && k != SDLK_F11 && k != SDLK_f && k != SDLK_m)
        return skyInput(k,down);
    if (underwater() && k != SDLK_q && k != SDLK_F11 && k != SDLK_f && k != SDLK_m)
        return tideInput(k, down);
    if (page_ == Page::Story || page_ == Page::Intermission || page_ == Page::Chapters) {
        if (k != SDLK_q && k != SDLK_F11 && k != SDLK_f && k != SDLK_m) return storyInput(k, down);
    }
    if (down) {
        if (k == SDLK_q) {
            if (inHeart()) heartSave();
            if (inRange() && page_ != Page::RangeTitle && page_ != Page::RangeGuide
                && !(page_ == Page::RangeDragons && dragonFrom_ == Page::RangeTitle)
                && !(page_ == Page::RangeWonders && albumFrom_ == Page::RangeTitle))
                rangeSave();
            if (inSky() || skyPhoto_) saveSky();
            if (inStars() || starPhoto_) saveStars();
            active_ = false;
            return;
        }
        if (k == SDLK_F11 || k == SDLK_f) return activate(Action::Fullscreen);
        if (k == SDLK_m) return activate(Action::Music);
        if (page_ == Page::Photo) {
            if (k == SDLK_ESCAPE || k == SDLK_h)
                activate(Action::ReturnGame);
            else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE)
                activate(Action::Shutter);
            else if (k == SDLK_TAB)
                guides_ = !guides_;
            else
                adjustLens(k);
            return;
        }
        if (page_ == Page::Wardrobe) {
            if (k == SDLK_ESCAPE) activate(Action::Back);
            if (k == SDLK_LEFT || k == SDLK_a || k == SDLK_UP) activate(Action::Previous);
            if (k == SDLK_RIGHT || k == SDLK_d || k == SDLK_DOWN || k == SDLK_TAB) activate(Action::Next);
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) activate(Action::Equip);
            return;
        }
        if (page_ == Page::Help && (k == SDLK_TAB || k == SDLK_RIGHT || k == SDLK_LEFT)) {
            guide_ = !guide_;
            sound_->play(Cue::Select);
            return;
        }
        if (page_ == Page::Market || page_ == Page::Growth || page_ == Page::Atlas) {
            if (k == SDLK_ESCAPE || (k == SDLK_u && page_ == Page::Growth)
                || (k == SDLK_t && page_ == Page::Market) || (k == SDLK_TAB && page_ == Page::Atlas))
                return activate(Action::Resume);
            if (k == SDLK_u) return activate(Action::Growth);
            if (k == SDLK_t) return activate(Action::Market);
            if (k == SDLK_TAB) return activate(Action::Atlas);
            if (k == SDLK_F5) return activate(Action::Save);
        }
        if (page_ == Page::Play && (k == SDLK_LSHIFT || k == SDLK_RSHIFT)) return activate(Action::Dash);
        if (rush_) {
            if (k == SDLK_F5 || k == SDLK_F9 || k == SDLK_e || k == SDLK_b || k == SDLK_c || k == SDLK_x)
                return;
            if (k == SDLK_g) return activate(Action::Ghost);
            if (k == SDLK_r && page_ != Page::Courses) return activate(Action::Retry);
            if (k == SDLK_ESCAPE && page_ == Page::Courses) return activate(Action::Home);
            if (k == SDLK_ESCAPE && page_ == Page::Finish) return activate(Action::Courses);
        }
        if (page_ == Page::Play && !rush_) {
            if (k == SDLK_j && tides_.endings) {
                tides_.companion = !tides_.companion;
                saveTides();
                notify(tideError_ ? "Could not save preference" : tides_.companion ? "Tavi joined you" : "Tavi went for a swim");
                return;
            }
            if (k == SDLK_l && book_.endings) {
                book_.companion = !book_.companion;
                saveBook();
                notify(bookError_         ? "Could not save preference"
                        : book_.companion ? "Nori joined you"
                                          : "Nori flew home");
                return;
            }
            if (k == SDLK_u) return activate(Action::Growth);
            if (k == SDLK_t) return activate(Action::Market);
            if (k == SDLK_TAB) return activate(Action::Atlas);
            if (k == SDLK_k) return activate(Action::Pulse);
        }
        if (k == SDLK_h && page_ == Page::Play) return activate(Action::Photo);
        if (k == SDLK_F9 && page_ != Page::Help && page_ != Page::Options) return activate(Action::Load);
        if (k == SDLK_F5 && (page_ == Page::Play || page_ == Page::Paused)) return activate(Action::Save);
        if ((k == SDLK_r) && (page_ == Page::Paused || page_ == Page::End)) return activate(Action::Retry);
        if (k == SDLK_ESCAPE || k == SDLK_p) {
            if (page_ == Page::Play)
                activate(Action::Pause);
            else if (page_ == Page::Paused)
                activate(Action::Resume);
            else if (page_ == Page::Options || page_ == Page::Help)
                activate(Action::Back);
            else if (page_ == Page::End)
                activate(Action::Home);
            return;
        }
    }
    if (page_ != Page::Play) {
        if (!down || buttons_.empty()) return;
        int n = int(buttons_.size());
        if (page_ == Page::Home && (k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET)) {
            browseGlobe(k == SDLK_RIGHTBRACKET ? 1 : -1);
        } else if (page_ == Page::Home && (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_a || k == SDLK_d)) {
            // Horizontal navigation follows the displayed cards, then the shortcuts.
            int direction = k == SDLK_LEFT || k == SDLK_a ? -1 : 1;
            auto position = [&](int i) {
                const auto& area = buttons_[i].area;
                return area.x + (area.y > 700 ? ScreenW : 0);
            };
            int nearest = 2 * ScreenW, next = focus_;
            for (int i = 0; i < n; ++i) {
                int gap = (2 * ScreenW + direction * (position(i) - position(focus_))) % (2 * ScreenW);
                if (gap > 0 && gap < nearest) {
                    nearest = gap;
                    next = i;
                }
            }
            focus_ = next;
            sound_->play(Cue::Select);
        } else if (k == SDLK_DOWN || k == SDLK_s || k == SDLK_TAB || k == SDLK_UP || k == SDLK_w) {
            focus_ = (focus_ + n + ((k == SDLK_UP || k == SDLK_w) ? -1 : 1)) % n;
            sound_->play(Cue::Select);
        } else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE)
            activate(buttons_[focus_].action);
        return;
    }
    if (k == SDLK_z) {
        rear_ = down;
        return;
    }
    if (k == SDLK_v && down) return activate(Action::Zoom);
    switch (k) {
    case SDLK_a:
    case SDLK_LEFT:
        left_ = down;
        break;
    case SDLK_d:
    case SDLK_RIGHT:
        right_ = down;
        break;
    case SDLK_w:
    case SDLK_UP:
        input_.sprint = down;
        break;
    case SDLK_s:
    case SDLK_DOWN:
        input_.brake = down;
        break;
    case SDLK_x:
        if (!down) {
            rest_ = false;
            return;
        }
        if (!canRest()) {
            notify(game_.hunger <= 20 ? "Eat before resting" : "Rest by a fire at night");
            return;
        }
        rest_ = true;
        break;
    case SDLK_e:
        input_.mine = down;
        break;
    case SDLK_SPACE:
        input_.glide = down;
        if (down) input_.jump = true;
        break;
    case SDLK_c:
        if (down) input_.craft = true;
        break;
    case SDLK_b:
        if (down) input_.build = true;
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        break;
    default:
        return;
    }
    if (down) ready_ = false;
}

void Expedition::adjustLens(SDL_Keycode k)
{
    float turn = float(k == SDLK_RIGHT || k == SDLK_d) - float(k == SDLK_LEFT || k == SDLK_a);
    float tilt = float(k == SDLK_UP || k == SDLK_w) - float(k == SDLK_DOWN || k == SDLK_s);
    float zoom = float(k == SDLK_MINUS || k == SDLK_KP_MINUS)
        - float(k == SDLK_EQUALS || k == SDLK_PLUS || k == SDLK_KP_PLUS);
    lens_.adjust(turn * .092f, tilt * .071f, zoom * .39f);
}

int Expedition::hit(SDL_Point at) const
{
    for (size_t i = 0; i < buttons_.size(); ++i)
        if (SDL_PointInRect(&at, &buttons_[i].area)) return int(i);
    if (page_ == Page::SkyMap && !buttons_.empty()) return skyMapHit(at);
    if (page_ == Page::Atlas && !buttons_.empty()) return atlasHit(at);
    return -1;
}

void Expedition::event(const SDL_Event& e)
{
    if (e.type == SDL_QUIT) {
        if (inHeart()) heartSave();
        if (inRange() && page_ != Page::RangeTitle && page_ != Page::RangeGuide
            && !(page_ == Page::RangeDragons && dragonFrom_ == Page::RangeTitle)
            && !(page_ == Page::RangeWonders && albumFrom_ == Page::RangeTitle)) rangeSave();
        if (inSky() || skyPhoto_) saveSky();
        if (inStars() || starPhoto_) saveStars();
        active_ = false;
        return;
    }
    if (classic_) {
        if (classic_->screen() == Screen::Title && e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) {
            classic_.reset();
            initAudio();
            menu(Page::Home);
        } else
            classic_->event(e);
        return;
    }
    if (inHeart() && heartPointer(e)) return;
    if (inRange() && rangePointer(e)) return;
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && page_ == Page::StarPlay) {
        saveStars();
        return menu(Page::StarPause);
    }
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && page_ == Page::Flight)
        return skyAction(Action::SkyPause);
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && page_ == Page::Diving)
        return menu(Page::DivePause);
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && page_ == Page::Story)
        return menu(Page::Intermission);
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && page_ == Page::Play) {
        if (!ready_) menu(Page::Paused);
        orbit_ = rear_ = false;
    }
    if (page_ == Page::Play) {
        if ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP)
            && e.button.button == SDL_BUTTON_RIGHT)
            orbit_ = e.type == SDL_MOUSEBUTTONDOWN;
        if (e.type == SDL_MOUSEMOTION && orbit_)
            offset_ = std::remainder(offset_ - .008f * e.motion.xrel, 2 * Pi);
        if (e.type == SDL_MOUSEWHEEL && e.wheel.y) {
            int next = std::clamp(zoom_ + (e.wheel.y > 0 ? -1 : 1), 0, 2);
            if (next != zoom_) {
                zoom_ = next;
                storePreferences();
            }
        }
    }
    if (page_ == Page::Photo) {
        if ((e.type == SDL_KEYUP && e.key.keysym.sym == SDLK_SPACE)
            || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST))
            input_.glide = false;
        if (e.type == SDL_MOUSEMOTION && (e.motion.state & (SDL_BUTTON_LMASK | SDL_BUTTON_RMASK)))
            lens_.adjust(-.007f * e.motion.xrel, .006f * e.motion.yrel, 0);
        if (e.type == SDL_MOUSEWHEEL) lens_.adjust(0, 0, -.5f * e.wheel.y);
        if (e.type == SDL_KEYDOWN && e.key.repeat) adjustLens(e.key.keysym.sym);
    }
    if(e.type==SDL_KEYDOWN && e.key.repeat && page_==Page::Maker){
        auto key=e.key.keysym.sym;
        if(key==SDLK_UP||key==SDLK_DOWN||key==SDLK_LEFT||key==SDLK_RIGHT)makerInput(key);
    }
    if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && !e.key.repeat)
        key(e.key.keysym.sym, e.type == SDL_KEYDOWN);
    if (menuPointer(e)) return;
    if (e.type == SDL_MOUSEMOTION && page_ != Page::Play) {
        int at = hit({ e.motion.x, e.motion.y });
        if (at >= 0 && at != focus_) {
            focus_ = at;
            sound_->play(Cue::Select);
        }
    }
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        if (page_ == Page::Wardrobe) {
            SDL_Point point { e.button.x, e.button.y };
            for (std::size_t i = 0; i < Outfits.size(); ++i) {
                auto box = swatch(i);
                if (SDL_PointInRect(&point, &box)) {
                    browsing_ = i;
                    notice_.clear();
                    sound_->play(Cue::Select);
                    return;
                }
            }
        }
        int at = hit({ e.button.x, e.button.y });
        if (at >= 0) {
            focus_ = at;
            activate(buttons_[at].action);
        }
    }
}

void Expedition::cue(Event e)
{
    switch (e) {
    case Event::Dash:
        sound_->play(Cue::Dash);
        break;
    case Event::Frenzy:
        sound_->play(Cue::Frenzy);
        break;
    case Event::Pulse:
        sound_->play(Cue::Pulse);
        break;
    case Event::Defeat:
        sound_->play(Cue::Coins);
        if (game_.realm.kingDefeated && target_ == 4) target_ = 3;
        break;
    case Event::Boss:
        sound_->play(Cue::Boss);
        target_ = 4;
        break;
    case Event::Visit:
        sound_->play(Cue::Town);
        if (target_ < 3 && (game_.realm.visited & (1u << target_))) {
            for (int i = 0; i < 3; ++i)
                if (!(game_.realm.visited & (1u << i))) {
                    target_ = i;
                    break;
                }
        }
        break;
    case Event::Warning:
        sound_->play(Cue::Danger);
        break;
    case Event::Hatch:
        sound_->play(Cue::Hatch);
        [[fallthrough]];
    case Event::Star:
        sound_->play(Cue::Star);
        break;
    case Event::Glide:
        sound_->play(Cue::Glide);
        break;
    case Event::Bite:
        sound_->play(Cue::Bite);
        break;
    case Event::Gold:
        sound_->play(Cue::Gold);
        break;
    case Event::Jump:
        sound_->play(Cue::Jump);
        break;
    case Event::Mine:
        sound_->play(Cue::Mine);
        break;
    case Event::Fire:
        sound_->play(Cue::Fire);
        break;
    case Event::Hit:
        sound_->play(Cue::Hurt);
        break;
    case Event::Shield:
    case Event::Block:
        sound_->play(Cue::Shield);
        break;
    case Event::Dusk:
        sound_->play(Cue::Howl);
        break;
    case Event::Dawn:
        sound_->play(Cue::Quest);
        break;
    case Event::Error:
        sound_->play(Cue::Error);
        break;
    case Event::Death:
        sound_->play(Cue::Over);
        break;
    case Event::Win:
        sound_->play(Cue::Victory);
        break;
    }
    if (motion_
        && (e == Event::Mine || e == Event::Bite || e == Event::Gold || e == Event::Hit || e == Event::Shield
            || e == Event::Star || e == Event::Hatch || e == Event::Glide))
        island_.effect(e, game_.head(), time_);
}

bool Expedition::canRest() const
{
    return game_.night() && game_.protectedByFire() && game_.hunger > 20 && !game_.airborne();
}

void Expedition::advance(double seconds)
{
    if (classic_) return classic_->advance(seconds);
    auto dt = float(seconds);
    clock_ += dt;
    if (inHeart()) return heartStep(dt);
    if (inRange()) return rangeAdvance(dt);
    if (inStars()) {
        if (page_ != Page::StarPause) time_ += dt;
        if (page_ == Page::StarPlay) starStep(dt);
        return;
    }
    if (inSky()) {
        if (page_ != Page::SkyPause) time_ += dt;
        if (page_ == Page::Flight) skyStep(dt);
        return;
    }
    if (underwater()) {
        if (page_ != Page::DivePause) time_ += dt;
        if (page_ == Page::Diving) tideStep(dt);
        return;
    }
    if (page_ == Page::Intermission) return;
    if (page_ == Page::Chapters) {
        time_ += dt;
        return;
    }
    if (page_ == Page::Story) {
        time_ += dt;
        return storyStep(dt);
    }
    if (page_ == Page::Home || page_ == Page::Play || page_ == Page::Wardrobe || page_ == Page::Growth
        || page_ == Page::Market || page_ == Page::Courses || page_ == Page::Finish)
        time_ += dt;
    if (page_ == Page::Play && !orbit_) offset_ *= std::exp(-dt * 7);
    if (page_ != Page::Play || ready_) return;
    input_.turn = float(right_) - float(left_);
    Input controls = input_;
    float simulationTime = dt;
    if (rest_) {
        controls.brake = true;
        // Let the snake come to a full stop before advancing the world. Keep
        // simulating hunger, wolf movement and fire decay as during normal play.
        if (canRest() && game_.speed == 0 && !controls.jump && controls.turn == 0) {
            float safeTime = std::min(CycleSeconds - game_.phase(), game_.fireProtectionSeconds());
            simulationTime = std::max(dt, std::min(5.f * dt, safeTime));
        }
    }
    if (rush_)
        raceStep(dt, controls);
    else
        game_.step(simulationTime, controls);
    if (rest_ && !canRest()) rest_ = false;
    input_.dash = input_.pulse = input_.craft = input_.build = input_.jump = false;
    float change = std::remainder(game_.yaw - angle_, 2 * Pi);
    angle_ = std::remainder(angle_ + change * (1 - std::exp(-dt * 11.f)), 2 * Pi);
    sound_->setNight(Island::nightLevel(game_.phase()));
    for (auto e : game_.events)
        cue(e);
    if (rush_) return;
    if (game_.status != Status::Playing) {
        if (game_.score > best_) {
            best_ = game_.score;
            storePreferences();
        }
        menu(Page::End);
    }
    unlockOutfits();
}

} // namespace snakecraft::wild
