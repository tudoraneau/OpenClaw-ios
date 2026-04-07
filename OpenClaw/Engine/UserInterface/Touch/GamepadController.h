// Modifications for iOS platform by Felix Tudoran (c) 2026
// Licensed under GPL-3.0 license.
// This file may be distributed under the same terms as the original project.

#ifndef __GAMEPADCONTROLLER_H__
#define __GAMEPADCONTROLLER_H__

#include <SDL2/SDL.h>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_IPHONE

// Call once after SDL_Init to initialise the game-controller subsystem.
void GamepadInit(void);

// Call every frame before the SDL event loop.  Polls all open controllers and
// injects SDL_KEYDOWN / SDL_KEYUP events so the rest of the engine sees
// controller input as ordinary keyboard events.
void GamepadPoll(void);

// Returns true when at least one Bluetooth / MFi controller is connected.
bool GamepadIsConnected(void);

#endif // TARGET_OS_IPHONE
#endif // __GAMEPADCONTROLLER_H__
