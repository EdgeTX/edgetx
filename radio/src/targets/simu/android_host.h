/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

// What the program around EdgeTX does only as the Android app

#include <SDL.h>

#if defined(__ANDROID__)
constexpr bool IS_ANDROID_HOST = true;

// Before SDL_Init()
void androidHostSetup();
// True: the event must have no effect
bool androidHostFilter(const SDL_Event& event);
// Opens the folder of the app. Until this is possible it shows pages: showPage()
// draws one frame, and false from it ends the app. False: the app has to end.
bool androidHostOpenStorage(SDL_Renderer* renderer,
                            bool (*showPage)(void (*draw)()));
#else
constexpr bool IS_ANDROID_HOST = false;

inline void androidHostSetup() {}
inline bool androidHostFilter(const SDL_Event&) { return false; }
#endif
