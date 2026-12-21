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

#include <stdio.h>
#include <assert.h>
#include "app.h"
#include "mainmenu.h"
#include "menus/gamemenuid.h"

MainMenu::MainMenu(MenuManager * m):Menu(m, fs_game_menus::kMenuIdMain, fs_game_menus::kMenuIdMain, "moption.dat",
     "moptout.dat")
{
    isCachable_ = false;
    addStatic(0, 40, g_Screen.gameScreenWidth(), "#MAIN_TITLE", FontManager::SIZE_4, false);

    // Leave a gap after the F-key legends baked into the menu artwork.
    const bool korean = g_Ctx.currLanguage() == AppContext::KOREAN;
    const int left = korean ? 214 : 201;
    const auto size = korean ? FontManager::SIZE_4 : FontManager::SIZE_3;
    int id = addOption(left, 130, 501-left, 25, "#MAIN_CONF", size, fs_game_menus::kMenuIdConf, true, false);
    registerHotKey(KFC_F1, id);
    id = addOption(left, 164, 501-left, 25, "#MAIN_BEGIN", size, fs_game_menus::kMenuIdMap, true, false);
    registerHotKey(KFC_F2, id);
    id = addOption(left, 198, 501-left, 25, "#MAIN_LOAD_SAVE", size, fs_game_menus::kMenuIdLdSave, true, false);
    registerHotKey(KFC_F3, id);
    resetButId_ = addOption(left, 232, 501-left, 25, "#MAIN_RESET", size, fs_game_menus::kMenuIdMain, true, false);
    registerHotKey(KFC_F4, resetButId_);
    quitButId_ = addOption(left, 266, 501-left, 25, "#MAIN_QUIT", size, MENU_NO_MENU, true, false);
    registerHotKey(KFC_F5, quitButId_);
}

void MainMenu::handleShow()
{
    // If we came from the intro, the cursor is invisible
    // otherwise, it does no harm
    g_System.useMenuCursor();
    g_System.showCursor();
}

void MainMenu::handleLeave() {
    g_System.hideCursor();
}

void MainMenu::handleAction(const int actionId, void *ctx, const int modKeys)
{
    if (actionId == resetButId_)
        g_App.reset();
    if (actionId == quitButId_)
        menu_manager_->gotoMenu(Menu::kMenuIdLogout);
}
