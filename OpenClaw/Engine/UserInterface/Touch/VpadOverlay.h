// Modifications for iOS platform by Felix Tudoran (c) 2026
// Licensed under GPL-3.0 license.
// This file may be distributed under the same terms as the original project.

#ifndef __VPADOVERLAY_H__
#define __VPADOVERLAY_H__

#include <SDL2/SDL.h>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_IPHONE

// Draw transparent virtual-gamepad indicators on top of the current frame.
// control scheme:
//   Left  : D-pad cross  (←↑→↓ arrow keys)
//   Right : JMP (Space), ATK (LCtrl), FIR (LAlt), ESC (Escape), WPN (LShift)
//
// Must be called between the last SDL_RenderCopy and SDL_RenderPresent.
void VPadDrawOverlay(SDL_Renderer *renderer, SDL_Window *window);

// Call once after SDL initialisation (disables touch→mouse synthesis).
void VPadInit(void);

// Call before forwarding each finger event to the rest of the input system.
// Returns true if the event was consumed by a VPad zone (do not forward it).
bool VPadHandleFingerDown(const SDL_TouchFingerEvent *e, SDL_Window *window);
bool VPadHandleFingerMotion(const SDL_TouchFingerEvent *e, SDL_Window *window);
bool VPadHandleFingerUp(const SDL_TouchFingerEvent *e);

#endif // TARGET_OS_IPHONE
#endif // __VPADOVERLAY_H__
