/************************************************************************
 *                                                                      *
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".       *
 *                                                                      *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>              *
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>   *
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>              *
 *   Copyright (C) 2010  Benoit Blancard <benblan@users.sourceforge.net>*
 *                                                                      *
 *    This program is free software;  you can redistribute it and / or  *
 *  modify it  under the  terms of the  GNU General  Public License as  *
 *  published by the Free Software Foundation; either version 2 of the  *
 *  License, or (at your option) any later version.                     *
 *                                                                      *
 *    This program is  distributed in the hope that it will be useful,  *
 *  but WITHOUT  ANY WARRANTY;  without even  the implied  warranty of  *
 *  MERCHANTABILITY  or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU  *
 *  General Public License for more details.                            *
 *                                                                      *
 *    You can view the GNU  General Public License, online, at the GNU  *
 *  project's  web  site;  see <http://www.gnu.org/licenses/gpl.html>.  *
 *  The full text of the license is also included in the file COPYING.  *
 *                                                                      *
 ************************************************************************/

#include "config.h"
#include "gfx/screen.h"
#include "system.h"
#include "sound/audio.h"
#include "utils/file.h"
#include "utils/log.h"
#include "utils/utf8.h"

#include <SDL_image.h>

#include <algorithm>
#include <cmath>

const int SystemSDL::CURSOR_WIDTH = 24;

namespace {
int clipX(int x) { return std::max(0, std::min(x, GAME_SCREEN_WIDTH - 1)); }
int clipY(int y) { return std::max(0, std::min(y, GAME_SCREEN_HEIGHT - 1)); }
}

SystemSDL::SystemSDL() {
    keyModState_ = 0;
    cursor_x_ = cursor_y_ = 0;
    cursor_visible_ = false;
    update_cursor_ = true;
    useMenuCursor();
}

SystemSDL::~SystemSDL() {
    SDL_DestroyTexture(cursor_surf_);
    SDL_DestroyTexture(frame_);
    SDL_DestroyRenderer(renderer_);
    SDL_DestroyWindow(window_);

#ifdef HAVE_SDL_MIXER
    Audio::quit();
#endif

    // Destroy SDL_Image Lib
    IMG_Quit();

    SDL_Quit();
}

void SystemSDL::resizeWindow(int scale) {
    int display = SDL_GetWindowDisplayIndex(window_);
    SDL_Rect bounds;
    double factor = std::max(1, std::min(scale, 4));
    if (SDL_GetDisplayUsableBounds(display, &bounds) == 0) {
        factor = std::min(factor, double(bounds.w) / GAME_SCREEN_WIDTH);
        factor = std::min(factor, double(bounds.h - 40) / GAME_SCREEN_HEIGHT);
    }
    SDL_SetWindowSize(window_, int(GAME_SCREEN_WIDTH * factor), int(GAME_SCREEN_HEIGHT * factor));
    SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED_DISPLAY(display),
                         SDL_WINDOWPOS_CENTERED_DISPLAY(display));
}

bool SystemSDL::initialize(bool fullscreen, int scale) {
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL2: %s\n", SDL_GetError());
        return false;
    }
    window_ = SDL_CreateWindow("FreeSynd", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_HIDDEN);
    if (!window_) {
        fprintf(stderr, "SDL2 window: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetWindowMinimumSize(window_, GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT);
    resizeWindow(scale);
    if (fullscreen) SDL_SetWindowFullscreen(window_, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_ShowWindow(window_);
    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer_) renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    // SDL also maps motion/button events into these letterboxed coordinates.
    if (!renderer_ || SDL_RenderSetLogicalSize(renderer_, GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT) < 0) {
        fprintf(stderr, "SDL2 renderer: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_StopTextInput();

    // Audio initialisation
    if (!Audio::init()) {
        LOG(Log::k_FLG_SND, "SystemSDL", "Init", ("Couldn't initialize Sound System : no sound will be played."))
    }

    // Init SDL_Image library
    int sdl_img_flags = IMG_INIT_PNG;
    int initted = IMG_Init(sdl_img_flags);
    if ( (initted & sdl_img_flags) != sdl_img_flags ) {
        printf("Failed to init SDL_Image : %s\n", IMG_GetError());
    }
    return createTextures();
}

bool SystemSDL::createTextures() {
    SDL_DestroyTexture(frame_);
    SDL_DestroyTexture(cursor_surf_);
    cursor_surf_ = nullptr;
    frame_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                               GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT);
    if (!frame_) {
        fprintf(stderr, "SDL2 texture: %s\n", SDL_GetError());
        return false;
    }
    loadCursorSprites();
    SDL_ShowCursor(!cursor_surf_ && cursor_visible_ ? SDL_ENABLE : SDL_DISABLE);
    refresh_ = true;
    return true;
}

void SystemSDL::setTextInput(bool active) {
    pendingText_.clear();
    if (active) SDL_StartTextInput();
    else SDL_StopTextInput();
}

void SystemSDL::updateScreen() {
    if (!g_Screen.dirty() && !update_cursor_ && !refresh_) return;
    if (g_Screen.dirty() || refresh_) {
        void *pixels;
        int pitch;
        if (SDL_LockTexture(frame_, nullptr, &pixels, &pitch) < 0) return;
        const uint8 *src = g_Screen.pixels();
        for (int y = 0; y < GAME_SCREEN_HEIGHT; ++y) {
            auto row = reinterpret_cast<Uint32 *>(static_cast<uint8 *>(pixels) + y * pitch);
            for (int x = 0; x < GAME_SCREEN_WIDTH; ++x)
                row[x] = palette_[*src++];
        }
        SDL_UnlockTexture(frame_);
        refresh_ = false;
        g_Screen.clearDirty();
    }
    SDL_RenderClear(renderer_);
    SDL_RenderCopy(renderer_, frame_, nullptr, nullptr);
    if (cursor_visible_ && cursor_surf_) {
        SDL_Rect dst = {cursor_x_ - cursor_hs_x_, cursor_y_ - cursor_hs_y_, CURSOR_WIDTH, CURSOR_WIDTH};
        SDL_RenderCopy(renderer_, cursor_surf_, &cursor_rect_, &dst);
    }
    SDL_RenderPresent(renderer_);
    update_cursor_ = false;
}

/*!
 * Using the keysym parameter, verify if the given key is a function key (ie
 * a not printable key) returns the corresponding entry in the KeyFunc enumeration.
 * \returns If key code is not a function key, returns KEY_UNKNOWN.
 */
void SystemSDL::checkKeyCodes(SDL_Keysym keysym, Key &key) {
    key.keyFunc = KFC_UNKNOWN;
    key.keyVirt = KVT_UNKNOWN;
    switch(keysym.sym) {
        case SDLK_ESCAPE: key.keyFunc = KFC_ESCAPE; break;
        case SDLK_BACKSPACE: key.keyFunc = KFC_BACKSPACE; break;
        case SDLK_KP_ENTER:
        case SDLK_RETURN: key.keyFunc = KFC_RETURN; break;
        case SDLK_KP_PLUS: key.unicode = K_PLUS; break;
        case SDLK_KP_MINUS: key.unicode = K_MINUS; break;
        case SDLK_DELETE: key.keyFunc = KFC_DELETE; break;
        case SDLK_UP: key.keyFunc = KFC_UP; break;
        case SDLK_DOWN: key.keyFunc = KFC_DOWN; break;
        case SDLK_RIGHT: key.keyFunc = KFC_RIGHT; break;
        case SDLK_LEFT: key.keyFunc = KFC_LEFT; break;
        case SDLK_INSERT: key.keyFunc = KFC_INSERT; break;
        case SDLK_HOME: key.keyFunc = KFC_HOME; break;
        case SDLK_END: key.keyFunc = KFC_END; break;
        case SDLK_PAGEUP: key.keyFunc = KFC_PAGEUP; break;
        case SDLK_PAGEDOWN: key.keyFunc = KFC_PAGEDOWN; break;
        case SDLK_F1:
        case SDLK_F2:
        case SDLK_F3:
        case SDLK_F4:
        case SDLK_F5:
        case SDLK_F6:
        case SDLK_F7:
        case SDLK_F8:
        case SDLK_F9:
        case SDLK_F10:
        case SDLK_F11:
        case SDLK_F12:
            key.keyFunc = static_cast < KeyFunc > (KFC_F1 + (keysym.sym - SDLK_F1));
            break;
        case SDLK_0:case SDLK_1:case SDLK_2:case SDLK_3:case SDLK_4:
        case SDLK_5:case SDLK_6:case SDLK_7:case SDLK_8:case SDLK_9:
            key.keyVirt = static_cast < KeyVirtual > (KVT_NUMPAD0 + (keysym.sym - SDLK_0));
            break;
        default:
            // unused key
            break;
    }
}

//! Pumps an event from the event queue
/*!
 * Watch the event queue and dispatch events.
 * - keyboard events : when a modifier key is pressed,
 * the system does not dispatch the event to the application:
 * it stores the key state and then passes the complete state
 * when a regular key is pressed. So that the application knows
 * if multiple modifier keys are pressed at the same time (ie Ctrl/Shift)
 */
bool SystemSDL::pumpEvents(FS_Event *pEvtOut) {
    SDL_Event evtIn;

    pEvtOut->type = EVT_NONE;

    while (!pendingText_.empty() || SDL_PollEvent(&evtIn)) {
        if (!pendingText_.empty()) {
            auto it = pendingText_.begin();
            unsigned int cp = utf8::next(it, pendingText_.end());
            pendingText_.erase(pendingText_.begin(), it);
            if (!SDL_IsTextInputActive() || cp > 0xffff) continue;
            pEvtOut->type = EVT_KEY_DOWN;
            pEvtOut->key.key = {KFC_UNKNOWN, KVT_UNKNOWN, static_cast<uint16>(cp)};
            pEvtOut->key.keyMods = keyModState_;
            return true;
        }
        switch (evtIn.type) {
        case SDL_WINDOWEVENT:
            if (evtIn.window.event == SDL_WINDOWEVENT_FOCUS_LOST) keyModState_ = 0;
            if (evtIn.window.event == SDL_WINDOWEVENT_CLOSE) pEvtOut->type = EVT_QUIT;
            refresh_ = true;
            break;
        case SDL_RENDER_TARGETS_RESET:
            refresh_ = true;
            break;
        case SDL_RENDER_DEVICE_RESET:
            if (!createTextures()) pEvtOut->type = EVT_QUIT;
            break;
        case SDL_TEXTINPUT:
            if (utf8::is_valid(evtIn.text.text, evtIn.text.text + strlen(evtIn.text.text)))
                pendingText_ = evtIn.text.text;
            break;
        case SDL_QUIT:
            pEvtOut->quit.type = EVT_QUIT;
            break;
        case SDL_KEYDOWN:
            {
            const SDL_Keysym &sym = evtIn.key.keysym;
            keyModState_ = sym.mod & (KMD_CTRL | KMD_ALT | KMD_SHIFT);
            const bool fullscreen = SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN;
            if ((sym.sym == SDLK_RETURN && (sym.mod & KMOD_ALT)) ||
                (sym.sym == SDLK_f && (sym.mod & KMOD_GUI) && (sym.mod & KMOD_CTRL))) {
                if (!evtIn.key.repeat)
                    SDL_SetWindowFullscreen(window_, fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                break;
            }
            // Ctrl+number is already used for additive squad selection.
            bool resize = (sym.mod & KMOD_GUI) || ((sym.mod & KMOD_CTRL) && (sym.mod & KMOD_SHIFT));
            if (resize && sym.sym >= SDLK_1 && sym.sym <= SDLK_4) {
                if (fullscreen) SDL_SetWindowFullscreen(window_, 0);
                resizeWindow(sym.sym - SDLK_0);
                break;
            }
            Key key = {};
            checkKeyCodes(sym, key);
            if (key.keyFunc == KFC_UNKNOWN) {
                if (SDL_IsTextInputActive()) break;
                if (sym.sym >= 32 && sym.sym <= 126)
                    key.unicode = sym.sym == SDLK_EQUALS && (sym.mod & KMOD_SHIFT) ? K_PLUS : sym.sym;
                if (!key.unicode) break;
            }
            pEvtOut->type = EVT_KEY_DOWN;
            pEvtOut->key.key = key;
            pEvtOut->key.keyMods = keyModState_;
            }
            break;
        case SDL_KEYUP:
            keyModState_ = evtIn.key.keysym.mod & (KMD_CTRL | KMD_ALT | KMD_SHIFT);
            break;
        case SDL_MOUSEBUTTONUP:
        case SDL_MOUSEBUTTONDOWN:
            if (evtIn.type == SDL_MOUSEBUTTONDOWN &&
                (evtIn.button.x < 0 || evtIn.button.y < 0 ||
                 evtIn.button.x >= GAME_SCREEN_WIDTH || evtIn.button.y >= GAME_SCREEN_HEIGHT)) break;
            update_cursor_ = true;
            pEvtOut->button.type = evtIn.type == SDL_MOUSEBUTTONDOWN ? EVT_MSE_DOWN : EVT_MSE_UP;
            pEvtOut->button.x = cursor_x_ = clipX(evtIn.button.x);
            pEvtOut->button.y = cursor_y_ = clipY(evtIn.button.y);
            pEvtOut->button.button = evtIn.button.button;
            pEvtOut->button.keyMods = keyModState_;
            break;
        case SDL_MOUSEMOTION:
            update_cursor_ = true;
            pEvtOut->motion.type = EVT_MSE_MOTION;
            pEvtOut->motion.x = cursor_x_ = clipX(evtIn.motion.x);
            pEvtOut->motion.y = cursor_y_ = clipY(evtIn.motion.y);
            pEvtOut->motion.state = evtIn.motion.state;
            pEvtOut->motion.keyMods = keyModState_;
            break;
        default:
            break;
        }
        if (pEvtOut->type != EVT_NONE) return true;
    }

    return false;
}

void SystemSDL::delay(int msec) {
    SDL_Delay(msec);
}

int SystemSDL::getTicks() {
    return SDL_GetTicks();
}

void SystemSDL::setPalette6b3(const uint8 * pal, int cols) {
    for (int i = 0; i < cols; ++i) {
        uint8 r = pal[i * 3 + 0];
        uint8 g = pal[i * 3 + 1];
        uint8 b = pal[i * 3 + 2];

        setColor(i, (r << 2) | (r >> 4), (g << 2) | (g >> 4), (b << 2) | (b >> 4));
    }
}

void SystemSDL::setPalette8b3(const uint8 * pal, int cols) {
    for (int i = 0; i < cols; ++i) {
        setColor(i, pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]);
    }
}

void SystemSDL::setColor(uint8 index, uint8 r, uint8 g, uint8 b) {
    palette_[index] = 0xff000000u | (r << 16) | (g << 8) | b;
    refresh_ = true;
}

/*!
 * This method uses the SDL_Image library to load a file called
 * cursors/cursors.png under the root path.
 * The file is loaded into the cursor surface.
 * \return False if the loading has failed. If it's the case, 
 * cursor_surf_ will be NULL.
 */
bool SystemSDL::loadCursorSprites() {
    cursor_rect_.w = cursor_rect_.h = CURSOR_WIDTH;

    cursor_surf_ = IMG_LoadTexture(renderer_, File::dataFullPath("cursors/cursors.png").c_str());

    if (!cursor_surf_) {
        printf("Cannot load cursors image: %s\n", IMG_GetError());
        return false;
    }

    return true;
}

/*! 
 * Returns the mouse pointer coordinates using SDL_GetMouseState. 
 * \param x The x coordinate.
 * \param y The y coordinate.
 * \return See SDL_GetMouseState.
 */
int SystemSDL::getMousePos(int *x, int *y) {
    int wx, wy;
    int buttons = SDL_GetMouseState(&wx, &wy);
    float lx, ly;
    SDL_RenderWindowToLogical(renderer_, wx, wy, &lx, &ly);
    *x = cursor_x_ = clipX(int(std::floor(lx)));
    *y = cursor_y_ = clipY(int(std::floor(ly)));
    return buttons;
}

void SystemSDL::hideCursor() {
    update_cursor_ = true;
    cursor_visible_ = false;
    if (!cursor_surf_) SDL_ShowCursor(SDL_DISABLE);
}

void SystemSDL::showCursor() {
    update_cursor_ = true;
    cursor_visible_ = true;
    if (!cursor_surf_) SDL_ShowCursor(SDL_ENABLE);
}

void SystemSDL::useMenuCursor() {
    update_cursor_ = true;
    cursor_rect_.x = cursor_rect_.y = 0;
    cursor_hs_x_ = cursor_hs_y_ = 0;
}

void SystemSDL::usePointerCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 24;
    cursor_rect_.y = 0;
    cursor_hs_x_ = cursor_hs_y_ = 0;
}

void SystemSDL::usePointerYellowCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 24;
    cursor_rect_.y = 24;
    cursor_hs_x_ = cursor_hs_y_ = 0;
}

void SystemSDL::useTargetCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 48;
    cursor_rect_.y = 0;
    cursor_hs_x_ = cursor_hs_y_ = 10;
}

void SystemSDL::useTargetRedCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 72;
    cursor_rect_.y = 0;
    cursor_hs_x_ = cursor_hs_y_ = 10;
}

void SystemSDL::usePickupCursor() {
    update_cursor_ = true;
    cursor_rect_.x = 0;
    cursor_rect_.y = 24;
    cursor_hs_x_ = cursor_hs_y_ = 2;
}
