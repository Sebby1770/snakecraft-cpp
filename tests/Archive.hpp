#pragma once

#include "Expedition.hpp"

inline void openArchive(snakecraft::wild::Expedition& app)
{
    SDL_Event e { };
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = SDLK_l;
    app.event(e);
    e.type = SDL_KEYUP;
    app.event(e);
}
