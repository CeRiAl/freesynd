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

#ifndef SYSTEM_SDL_H
#define SYSTEM_SDL_H

#include <SDL.h>
#include <string>

#include "keys.h"

//! SDL2 video and input with a fixed logical resolution and a texture cursor.
class SystemSDL : public System {
public:
    SystemSDL();
    ~SystemSDL() override;

    bool initialize(bool fullscreen, int scale = 2) override;
    void setTextInput(bool active) override;

    void updateScreen() override;
    //! Pumps an event from the event queue
    bool pumpEvents(FS_Event *pEvtOut) override;
    void delay(int msec) override;
    int getTicks() override;

    void setPalette6b3(const uint8 *pal, int cols = 256) override;
    void setPalette8b3(const uint8 *pal, int cols = 256) override;
    void setColor(uint8 index, uint8 r, uint8 g, uint8 b) override;

    //! Returns the mouse pointer coordinates
    int getMousePos(int *x, int *y) override;

    void hideCursor() override;
    void showCursor() override;
    void useMenuCursor() override;
    void usePointerCursor() override;
    void usePointerYellowCursor() override;
    void useTargetCursor() override;
    void useTargetRedCursor() override;
    void usePickupCursor() override;
    int getKeyModState() override {
        return keyModState_;
    }

protected:
    bool createTextures();
    bool loadCursorSprites();

    //! Sets the key arguments with some key codes
    void checkKeyCodes(SDL_Keysym sym, Key &key);
    void resizeWindow(int scale);

protected:
    /*! A constant that holds the cursor icon width and height.*/
    static const int CURSOR_WIDTH;
    /*! Cursor visibility.*/
    bool cursor_visible_;
    /*! Cursor screen coordinates. */
    int cursor_x_;
    /*! Cursor screen coordinates. */
    int cursor_y_;
    /*! Current cursor hotspot.*/
    int cursor_hs_x_;
    /*! Current cursor hotspot.*/
    int cursor_hs_y_;

    SDL_Window *window_ = nullptr;
    SDL_Renderer *renderer_ = nullptr;
    SDL_Texture *frame_ = nullptr;
    Uint32 palette_[256] = {};
    bool refresh_ = true;
    std::string pendingText_;
    //! Cursor atlas, rendered in the same coordinates as the frame.
    SDL_Texture *cursor_surf_ = nullptr;
    /*! A rect that identify the part of
     * the cursor surface for the current cursor.*/
    SDL_Rect cursor_rect_;
    /*! A flag that tells that cursor must be updated because
     the mouse has moved or the cursor has changed.*/
    bool update_cursor_;
    /*!
     * This field is a bit buffer storing the state of modifier buttons.
     * When a bit is set, that means a button is pressed.
     * See KeyMod enumeration to know all modifier buttons.
     */
    int keyModState_;
};

#endif
