#include "Expedition.hpp"

namespace snakecraft::wild {
namespace {
using enum Align;
using std::to_string;
constexpr Color Sea = 0x76f4e5;
constexpr Color Notes[] { 0x56e7df, 0xffbc54, 0xfb84ac, 0xbea7ff };
constexpr const char* Numeral[] { "I", "II", "III", "IV", "V" };
Cue chime(int n)
{
    return Cue(int(Cue::LowBell) + n);
}

void border(Canvas& c, SDL_Rect b, Color color)
{
    c.facet({ b.x - 3, b.y + 5, b.w + 6, b.h }, Ink, Ink, 20, 175);
    c.facet(b, color, mix(color, 0x2b3a67, .55f), 19);
    c.facet(inset(b, 2), 0x19284d, 0x080f28, 18);
    c.facet(inset(b, 8), 0x26365c, 0x111c3a, 15);
    for (int side : { -1, 1 }) {
        int x = b.x + b.w / 2 + side * (b.w / 2 - 12);
        c.sparkle(x, b.y + b.h / 2, 8, color);
    }
}
}

void Expedition::saveBook()
{
    bookError_ = !book_.save(data_);
}

void Expedition::startStory(int index)
{
    if (index > book_.unlocked) {
        notify("Finish the preceding chapter first");
        sound_->play(Cue::Error);
        return;
    }
    menu(Page::Story);
    tale_.begin(game_, index, book_.highRoute);
    island_.reset();
    angle_ = game_.yaw;
    sound_->setNight(Island::nightLevel(game_.phase()));
    sound_->play(Cue::Whale);
}

void Expedition::storyAction(Action a)
{
    auto& s = tale_;
    if (a == Action::Mail) {
        reading_ = !reading_;
        if (focus_ >= 5) focus_ = book_.unlocked;
        buttons_.clear();
        sound_->play(Cue::Select);
        return;
    }
    if (reading_ && page_ == Page::Chapters && a >= Action::Chapter1 && a <= Action::Chapter5) {
        focus_ = int(a) - int(Action::Chapter1);
        sound_->play(Cue::Select);
        return;
    }
    if (a >= Action::Chapter1 && a <= Action::Chapter5) return startStory(int(a) - int(Action::Chapter1));
    if (a == Action::Book) {
        reading_ = false;
        menu(Page::Chapters);
        focus_ = book_.unlocked;
        sound_->play(Cue::Select);
        return;
    }
    if (a == Action::StoryPause) return menu(Page::Intermission);
    if (a == Action::StoryResume) return menu(Page::Story);
    if (a == Action::StoryRetry) return startStory(s.chapter);
    if (a == Action::StoryBack) return menu(Page::Home);
    if (a == Action::LowPath || a == Action::HighPath) {
        book_.highRoute = a == Action::HighPath;
        book_.unlocked = 4;
        saveBook();
        return startStory(4);
    }
    if (a == Action::Hear && (s.scene == Scene::Listen || s.scene == Scene::Echo)) {
        s.replay();
        return;
    }
    if (a == Action::ShowNotes) {
        s.hint = !s.hint;
        s.assisted = true;
        return;
    }
    if (a >= Action::Note1 && a <= Action::Note4 && s.scene == Scene::Echo) {
        int n = int(a) - int(Action::Note1);
        bool clean = !s.missed && !s.assisted;
        if (!s.strike(n)) {
            sound_->play(Cue::Error);
            return;
        }
        sound_->play(chime(n));
        if (s.scene == Scene::Reply) {
            if (s.letter) book_.letters |= 1u << s.chapter;
            if (clean) book_.perfect |= 1u << s.chapter;
            if (s.chapter < 3) book_.unlocked = std::max(book_.unlocked, s.chapter + 1);
            if (s.flying()) book_.endings |= s.highRoute ? 2 : 1;
            saveBook();
            sound_->play(Cue::Whale);
            menu(Page::Story);
        }
        return;
    }
    if (a != Action::StoryNext) return;
    if (s.scene == Scene::Intro || s.scene == Scene::Reply) {
        s.turnPage();
        menu(Page::Story);
        sound_->play(s.scene == Scene::Journey ? Cue::Start
                : s.scene == Scene::Finale     ? Cue::Victory
                                               : Cue::Select);
    } else if (s.scene == Scene::Finale) {
        if (s.flying())
            storyAction(Action::Book);
        else
            startStory(s.chapter + 1);
    }
}

void Expedition::storyInput(SDL_Keycode k, bool down)
{
    auto& s = tale_;
    if (down && page_ == Page::Chapters && (k == SDLK_l || (reading_ && k == SDLK_ESCAPE)))
        return storyAction(Action::Mail);
    if (k == SDLK_ESCAPE || k == SDLK_p) {
        if (!down) return;
        if (page_ == Page::Chapters) return menu(Page::Home);
        if (page_ == Page::Intermission) return menu(Page::Story);
        if (s.scene == Scene::Finale) return storyAction(Action::Book);
        return menu(Page::Intermission);
    }
    bool accept = k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE;
    if (page_ == Page::Story) {
        if (s.scene == Scene::Journey) {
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
            case SDLK_e:
                input_.mine = down;
                break;
            case SDLK_SPACE:
                input_.glide = down;
                if (down) input_.jump = true;
                break;
            case SDLK_k:
                if (down) input_.pulse = true;
                break;
            case SDLK_LSHIFT:
            case SDLK_RSHIFT:
                if (down) input_.dash = true;
                break;
            default:
                break;
            }
            return;
        }
        if (!down) return;
        if (s.scene == Scene::Listen || s.scene == Scene::Echo) {
            if (k == SDLK_r) return storyAction(Action::Hear);
            if (k == SDLK_h) return storyAction(Action::ShowNotes);
            if (k >= SDLK_1 && k <= SDLK_4) return storyAction(Action(int(Action::Note1) + k - SDLK_1));
            if (k >= SDLK_KP_1 && k <= SDLK_KP_4)
                return storyAction(Action(int(Action::Note1) + k - SDLK_KP_1));
        }
        if ((s.scene == Scene::Intro || s.scene == Scene::Reply) && accept)
            return storyAction(Action::StoryNext);
    }
    if (!down || buttons_.empty()) return;
    int step = (k == SDLK_DOWN || k == SDLK_s || k == SDLK_RIGHT || k == SDLK_d || k == SDLK_TAB) ? 1
        : (k == SDLK_UP || k == SDLK_w || k == SDLK_LEFT || k == SDLK_a)                          ? -1
                                                                                                  : 0;
    if (step) {
        int count = page_ == Page::Chapters && reading_ ? 5 : int(buttons_.size());
        focus_ = (focus_ + step + count) % count;
        sound_->play(Cue::Select);
    } else if (accept && focus_ < int(buttons_.size()))
        activate(buttons_[focus_].action);
}

void Expedition::storyStep(float dt)
{
    auto& s = tale_;
    s.age += dt;
    s.flash = std::max(0.f, s.flash - dt);
    s.error = std::max(0.f, s.error - dt);
    if (s.scene == Scene::Listen) {
        int note = s.listen(dt);
        if (note >= 0) sound_->play(chime(note));
    } else if (s.scene == Scene::Journey) {
        input_.turn = float(right_) - float(left_);
        auto dest = s.destination();
        s.step(game_, dt, input_, input_.mine);
        input_.dash = input_.pulse = input_.jump = false;
        angle_ = std::remainder(
            angle_ + std::remainder(game_.yaw - angle_, 2 * Pi) * (1 - std::exp(-dt * 10.f)), 2 * Pi);
        for (auto event : game_.events) {
            if (event == Event::Star) {
                sound_->play(chime((s.goal - 2) % 4));
                if (motion_) island_.effect(event, dest + Up * 1.4f, time_);
            } else
                cue(event);
        }
        if (s.scene == Scene::Listen) menu(Page::Story);
    }
}

void Expedition::book()
{
    backdrop();
    c_.text("W H A L E S O N G", 68, 78, 57, Gold, Left, 476, 3);
    c_.text("Story Mode", 70, 131, 31, Sea, Left, 345, 2);
    for (int i = 0; i < 5; ++i) {
        bool locked = i > book_.unlocked, active = i == focus_;
        SDL_Rect b { 61, 176 + i * 91, 471, 77 };
        c_.panel(b, active ? 0x274965 : 0x101c3a, active ? Gold : 0x537194);
        c_.text(Numeral[i], 105, b.y + 38, 39, active ? Gold : Mist, Center);
        c_.fill({ 142, b.y + 14, 2, 49 }, active ? Gold : Slate);
        c_.text(Chapters[i].title, 165, b.y + 37, 35, locked ? Mist : Ivory, Left, 296);
        if (locked) {
            c_.circle(490, b.y + 34, 9, Mist);
            c_.circle(490, b.y + 34, 5, Ink);
            c_.box({ 477, b.y + 34, 26, 18 }, Mist);
        } else if (book_.perfect & (1u << i))
            icons_.icon(Sprite::Star, 490, b.y + 37, 31);
        else if (i < book_.unlocked || book_.endings)
            c_.text("OK", 490, b.y + 39, 24, Sea, Center);
        buttons_.push_back({ b, Action(int(Action::Chapter1) + i) });
    }
    button(Action::StoryBack, { 61, 652, 165, 51 }, "Back");
    button(Action::Mail, { 243, 652, 288, 51 },
        "L   Letters    " + to_string(std::popcount(book_.letters)) + " / 5");
    c_.text(to_string(std::popcount(book_.endings)) + " / 2 endings", 517, 131, 27, Gold, Right, 202, 2);
    c_.text("Enter   Select     W / S   Browse     Esc   Back", 67, 751, 25, Ivory, Left, 490, 2);
    glass({ 663, 659, 717, 88 });
    c_.text("Nori's song", 1022, 686, 33, Gold, Center);
    c_.text(book_.endings ? "Press L in Survival to call Nori or send her home."
                          : "Help a lost skywhale find her mother before winter.",
        1022, 719, 27, Ivory, Center, 664);
    if (!notice_.empty() && until_ > clock_) c_.text(notice_, 1022, 618, 32, Gold, Center, 670, 3);
}

void Expedition::letters()
{
    c_.fill({ 0, 0, 1440, 810 }, Ink, 149);
    int i = focus_ < 5 ? focus_ : book_.unlocked;
    const auto& letter = Letters[i];
    bool found = (book_.letters & (1u << i)) != 0;
    c_.text("The lantern post", 83, 99, 68, Gold, Left, 485, 3);
    c_.text(to_string(std::popcount(book_.letters)) + " of 5 letters from Mum", 87, 169, 33, Ivory);
    for (int j = 0; j < 5; ++j) {
        SDL_Rect tab { 84, 236 + 82 * j, 449, 69 };
        c_.panel(tab, j == i ? 0x243959 : Night, j == i ? Gold : Line);
        icons_.icon(book_.letters & (1u << j) ? Sprite::Star : Sprite::Scroll, 125, tab.y + 35, 33);
        c_.text(Chapters[j].title, 161, tab.y + 34, 34, j == i ? Gold : Ivory, Left, 342);
        buttons_.push_back({ tab, Action(int(Action::Chapter1) + j) });
    }
    c_.facet({ 613, 87, 742, 648 }, 0x944d39, 0x562745, 23);
    c_.facet({ 618, 80, 732, 642 }, 0xfff6cd, 0xffd798, 21);
    c_.facet({ 633, 95, 702, 612 }, 0xfad384, 0xe79352, 16);
    c_.facet({ 635, 97, 698, 608 }, 0xfff4cf, 0xffe4ae, 15);
    c_.text("PETALWICK     /     AIR MAIL", 984, 157, 27, 0x9f473e, Center);
    c_.text(found ? letter.title : "A sealed letter", 984, 226, 54, 0x412235, Center, 639);
    c_.line(692, 269, 1276, 269, 0xb66a54);
    if (found) {
        c_.text("Dear Nori,", 695, 314, 34, 0x7d374e);
        for (int n = 0; n < 4; ++n)
            c_.text(letter.lines[n], 695, 375 + 49 * n, 34, 0x412235, Left, 590);
        c_.text("Love, Mum", 1246, 610, 43, 0x7d374e, Right);
    } else {
        c_.text("Finish the chapter after this trick", 984, 362, 33, 0x783b49, Center);
        c_.text(letter.task, 984, 439, 44, 0x412235, Center, 654);
        c_.text("Play the melody to keep the letter.", 984, 522, 30, 0x783b49, Center);
    }
    c_.circle(725, 633, 39, 0x99344d);
    c_.circle(725, 630, 32, 0xce4250);
    c_.sparkle(725, 630, 21, 0xffd176);
    button(Action::Mail, { 85, 683, 315, 53 }, "Esc    Chapters");
}

void Expedition::storyTalk()
{
    auto& s = tale_;
    auto line = s.speech();
    c_.fill({ 0, 0, 1440, 31 }, Ink);
    c_.fill({ 0, 779, 1440, 31 }, Ink);
    glass({ 49, 53, 447, 55 });
    c_.text("CHAPTER  " + std::string(Numeral[s.chapter]) + "     /     " + s.info().title, 70, 80, 30, Ivory,
        Left, 404, 2);
    border(c_, { 126, 568, 1188, 184 }, 0xf5bf6a);
    c_.facet({ 165, 540, 410, 55 }, 0xffeba2, 0xe4a047, 16);
    c_.text(line.speaker, 370, 565, 33, Ink, Center, 380);
    c_.text(line.first, 184, 632, 41, Ivory, Left, 1052, 2);
    c_.text(line.second, 184, 680, 41, Ivory, Left, 1052, 2);
    c_.text("Enter    Continue", 1255, 721, 24, Sea, Right);
    c_.sparkle(1274, 723, 8, Gold);
    buttons_.push_back({ { 0, 0, 1440, 810 }, Action::StoryNext });
}

void Expedition::storyHud()
{
    auto& s = tale_;
    glass({ 30, 29, 390, 109 });
    c_.text("CHAPTER  " + std::string(Numeral[s.chapter]) + "    /    " + s.info().title, 54, 59, 27, Gold,
        Left, 342);
    c_.text(s.info().goal, 54, 98, 32, Ivory, Left, 264);
    c_.text(to_string(s.goal - 1) + " / " + to_string(s.path.size() - 1), 394, 98, 32, Sea, Right);
    float d = s.range(game_.head());
    Vec3 diff = s.destination() - game_.head();
    float angle = std::atan2(dot(diff, right(angle_)), dot(diff, forward(angle_)));
    glass({ 1176, 29, 232, 90 });
    c_.text(to_string(int(std::ceil(d))) + " m", 1205, 73, 41, Gold, Left, 90);
    auto arrow = [&](float a, float reach) {
        return SDL_Point { 1350 + int(std::sin(a) * reach), 74 - int(std::cos(a) * reach) };
    };
    auto tip = arrow(angle, 27);
    c_.circle(1350, 74, 34, Ink);
    for (int sign : { -1, 1 })
        for (int j = 0; j < 6; ++j) {
            auto p = arrow(angle + sign * 2.23f, 21);
            c_.line(p.x, p.y + j, tip.x, tip.y + j, Sea);
        }
    glass({ 30, 150, 390, 59 });
    bool collected = s.letter || (book_.letters & (1u << s.chapter));
    icons_.icon(collected ? Sprite::Star : Sprite::Scroll, 60, 180, 31);
    c_.text(collected  ? "Letter found"
            : s.struck ? "Letter missed  /  Retry chapter"
                       : Letters[s.chapter].task,
        89, 178, 26, collected ? Gold : Ivory, Left, 308);
    if (!s.started) {
        border(c_, { 359, 538, 722, 136 }, Gold);
        c_.text(s.info().tip, 720, 581, 32, Ivory, Center, 675);
        c_.text(
            "W   Start      A / D   Steer      Hold E   Follow the trail", 720, 633, 28, Sea, Center, 656);
    } else if (s.challenge()) {
        bool near = d < 5.7f;
        glass({ 487, 601, 466, 57 });
        c_.text(s.stagger > 0 ? "Stunned!  Jump or dash over the wave"
                : near        ? "K    Ring the bell!"
                              : s.info().tip,
            720, 630, 28, near ? Gold : Ivory, Center, 432);
    }
    glass({ 164, 706, 1112, 69 });
    hotkey(196, 739, "A D", "Steer");
    hotkey(336, 739, "S", "Brake");
    hotkey(483, 739, "E", "Follow");
    hotkey(631, 739, "Space", s.flying() ? "Climb" : "Glide");
    hotkey(805, 739, "Shift", "Dash");
    if (s.challenge()) {
        hotkey(960, 739, "K", "Pulse");
        c_.fill({ 958, 760, int(119 * (1 - s.cooldown / .92f)), 4 }, Sea);
    } else
        hotkey(960, 739, "W", "Sprint");
    hotkey(1122, 739, "Esc", "Pause");
    buttons_.push_back({ { 1107, 706, 164, 69 }, Action::StoryPause });
    if (s.started && s.chapter == 1 && s.goal > 1) {
        constexpr const char* Mail[] = { "The postmark has a picture of the moon.",
            "Dear Nori, today I saw your first tooth in a cloud.",
            "Your tiny red scarf is still on the line.", "The sea froze over. I tried skating.",
            "I sent you a shell. Did it arrive?", "My little one, I still sing for you.",
            "One last lantern. The ink is still wet." };
        glass({ 428, 608, 584, 57 });
        c_.text(Mail[s.goal - 2], 720, 636, 28, Ivory, Center, 537);
    }
    if (s.stagger > 0 && motion_) c_.fill({ 0, 0, ScreenW, ScreenH }, Coral, int(s.stagger * 96));
}

void Expedition::storyMusic()
{
    auto& s = tale_;
    bool listen = s.scene == Scene::Listen;
    auto melody = s.melody();
    border(c_, { 228, 459, 984, 318 }, 0xeab570);
    c_.text(listen        ? "Listen to Nori"
            : s.error > 0 ? "Try that note again"
            : s.flying()  ? "Sing the way home"
                          : "Echo the melody",
        720, 505, 44, s.error > 0 ? Coral : Gold, Center);
    int left = 720 - int(melody.size() - 1) * 39;
    for (int i = 0; i < int(melody.size()); ++i) {
        int n = melody[i] - '1', x = left + 78 * i;
        bool lit = listen ? i < s.listening : i < s.played;
        c_.circle(x, 563, 25, lit ? Notes[n] : 0x40516e);
        c_.circle(x, 563, 21, lit ? Notes[n] : Ink);
        if (lit || s.hint) c_.text(to_string(n + 1), x, 562, 32, lit ? Ink : Notes[n], Center);
        if (i == (listen ? s.listening - 1 : s.played)) c_.sparkle(x, 591, 6, Gold);
    }
    for (int i = 0; i < 4; ++i) {
        int x = 432 + i * 192;
        bool lit = s.flash > 0 && s.lit == i;
        Color color = Notes[i];
        if (lit) c_.glow(x, 652, 100, color, 185);
        SDL_Rect key { x - 85, 609, 170, 78 };
        c_.facet(key, lit ? Ivory : focus_ == i ? Gold : color, lit ? Ivory : color, 18);
        c_.facet(inset(key, 4), lit ? Ivory : mix(color, Ink, .45f), lit ? color : mix(color, Ink, .81f), 14);
        c_.text(to_string(i + 1), x, 646, 51, lit ? Ink : Ivory, Center);
        buttons_.push_back({ key, Action(int(Action::Note1) + i) });
    }
    c_.text("1 - 4    Play", 380, 730, 26, Ivory);
    c_.text("R    Replay", 720, 730, 26, Gold, Center);
    c_.text(s.hint ? "H    Hide notes" : "H    Show notes", 1062, 730, 26, Sea, Right);
    buttons_.push_back({ { 623, 703, 190, 54 }, Action::Hear });
    buttons_.push_back({ { 856, 703, 225, 54 }, Action::ShowNotes });
}

void Expedition::storyScene()
{
    buttons_.clear();
    float time = motion_ ? time_ : 0;
    auto& s = tale_;
    if (page_ == Page::Chapters) {
        island_.storyView(game_, s, time, wearing_, true);
        if (reading_)
            letters();
        else
            book();
        return;
    }
    if (s.scene == Scene::Journey)
        island_.draw(game_, time, angle_, 1, false, wearing_, nullptr, -1, Form::Hatchling, false, nullptr,
            nullptr, false, &s);
    else
        island_.storyView(game_, s, time, wearing_, false);
    if (page_ == Page::Intermission) {
        c_.fill({ 0, 0, 1440, 810 }, Ink, 143);
        border(c_, { 421, 107, 598, 593 }, Gold);
        c_.text("Story paused", 720, 174, 61, Ivory, Center);
        c_.text(s.info().title, 720, 239, 39, Gold, Center);
        button(Action::StoryResume, { 515, 288, 410, 60 }, "Resume");
        button(Action::StoryRetry, { 515, 368, 410, 60 }, "Restart chapter");
        button(Action::Book, { 515, 448, 410, 60 }, "Chapter select");
        button(Action::StoryBack, { 515, 528, 410, 60 }, "Main menu");
        c_.text("Progress saves between chapters.", 720, 639, 26, Mist, Center);
    } else if (s.scene == Scene::Journey)
        storyHud();
    else if (s.scene == Scene::Intro || s.scene == Scene::Reply)
        storyTalk();
    else if (s.scene == Scene::Echo || s.scene == Scene::Listen)
        storyMusic();
    else if (s.scene == Scene::Choice) {
        border(c_, { 230, 495, 980, 257 }, Gold);
        c_.text("Where will you lead the pod?", 720, 549, 50, Ivory, Center);
        button(Action::LowPath, { 278, 601, 423, 69 }, "Over the lanterns", Sprite::Golden);
        button(Action::HighPath, { 739, 601, 423, 69 }, "Above the clouds", Sprite::Star);
        c_.text("Your choice changes the final flight and ending.", 720, 711, 27, Sea, Center);
    } else {
        border(c_, { 241, 471, 958, 288 }, Gold);
        c_.text(s.flying() ? (s.highRoute ? "Ending   /   Two new holes" : "Ending   /   Lantern night")
                           : "Chapter complete",
            720, 530, 52, Gold, Center);
        c_.text(s.flying() ? "Nori can now follow you in Survival. Press L to call her."
                : (book_.perfect & (1u << s.chapter)) ? "Gold star   /   Melody played without hints"
                                                      : "The next chapter is open.",
            720, 582, 31, Ivory, Center, 864);
        c_.text(s.letter ? "Letter unlocked   /   Press L in chapter select" : Letters[s.chapter].task, 720,
            621, 25, Sea, Center, 810);
        button(Action::StoryNext, { 291, 656, 401, 64 }, s.flying() ? "Chapter select" : "Next chapter",
            Sprite::Star);
        button(Action::StoryRetry, { 743, 656, 401, 64 }, "Play again");
    }
    if (bookError_) c_.text("Could not save story progress", 720, 43, 29, Coral, Center, 490, 2);
}
}
