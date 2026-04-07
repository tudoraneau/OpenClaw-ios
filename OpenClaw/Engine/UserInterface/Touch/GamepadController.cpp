// Modifications for iOS platform by Felix Tudoran (c) 2026
// Licensed under GPL-3.0 license.
// This file may be distributed under the same terms as the original project.

#include "GamepadController.h"

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_IPHONE

#include <SDL2/SDL.h>

// ---------------------------------------------------------------------------
// Internal state
// ---------------------------------------------------------------------------

#define GPAD_MAX       4
#define GPAD_AXIS_DEAD 8000   // ~25 % of SDL axis range (32767)

static SDL_GameController *s_gpads[GPAD_MAX];
static int                 s_gpadCount = 0;
static int                 s_lastN     = -1;

// Previous button states used for rising / falling edge detection.
static bool s_prev_up     = false;
static bool s_prev_down   = false;
static bool s_prev_left   = false;
static bool s_prev_right  = false;
static bool s_prev_jump   = false;
static bool s_prev_attack = false;
static bool s_prev_fire   = false;
static bool s_prev_wpn    = false;
static bool s_prev_esc    = false;
static bool s_prev_enter  = false;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void pushKey(SDL_Keycode sym, bool pressed)
{
    SDL_Event ev;
    SDL_memset(&ev, 0, sizeof(ev));
    ev.type                = pressed ? SDL_KEYDOWN : SDL_KEYUP;
    ev.key.keysym.sym      = sym;
    ev.key.keysym.scancode = SDL_GetScancodeFromKey(sym);
    SDL_PushEvent(&ev);
}

// Only push a key event when the state actually changes.
static void setKey(SDL_Keycode sym, bool pressed, bool *prev)
{
    if (pressed != *prev)
    {
        pushKey(sym, pressed);
        *prev = pressed;
    }
}

// Release every key that is currently held by the gamepad.
static void releaseAll(void)
{
    if (s_prev_up)     { pushKey(SDLK_UP,     false); s_prev_up     = false; }
    if (s_prev_down)   { pushKey(SDLK_DOWN,   false); s_prev_down   = false; }
    if (s_prev_left)   { pushKey(SDLK_LEFT,   false); s_prev_left   = false; }
    if (s_prev_right)  { pushKey(SDLK_RIGHT,  false); s_prev_right  = false; }
    if (s_prev_jump)   { pushKey(SDLK_SPACE,  false); s_prev_jump   = false; }
    if (s_prev_attack) { pushKey(SDLK_LCTRL,  false); s_prev_attack = false; }
    if (s_prev_fire)   { pushKey(SDLK_LALT,   false); s_prev_fire   = false; }
    if (s_prev_wpn)    { pushKey(SDLK_LSHIFT, false); s_prev_wpn    = false; }
    if (s_prev_esc)    { pushKey(SDLK_ESCAPE, false); s_prev_esc    = false; }
    if (s_prev_enter)  { pushKey(SDLK_RETURN, false); s_prev_enter  = false; }
}

// Re-scan the joystick list: close detached controllers, open new ones.
static void scanControllers(void)
{
    // Remove any that are no longer attached.
    for (int i = s_gpadCount - 1; i >= 0; i--)
    {
        if (!SDL_GameControllerGetAttached(s_gpads[i]))
        {
            SDL_Log("GamepadController: disconnected: %s", SDL_GameControllerName(s_gpads[i]));
            SDL_GameControllerClose(s_gpads[i]);
            for (int j = i; j < s_gpadCount - 1; j++)
                s_gpads[j] = s_gpads[j + 1];
            s_gpadCount--;
        }
    }

    if (s_gpadCount == 0)
        releaseAll();

    // Open newly visible controllers.
    // SDL_GameControllerOpen is ref-counted and returns the same pointer for
    // an already-open controller, so a pointer comparison is sufficient to
    // avoid adding duplicates.
    int n = SDL_NumJoysticks();
    for (int i = 0; i < n; i++)
    {
        if (!SDL_IsGameController(i))
            continue;

        SDL_GameController *gc = SDL_GameControllerOpen(i);
        if (!gc)
            continue;

        bool already = false;
        for (int k = 0; k < s_gpadCount; k++)
        {
            if (s_gpads[k] == gc)
            {
                already = true;
                break;
            }
        }

        if (already)
        {
            // Balance the extra ref-count from the Open call above.
            SDL_GameControllerClose(gc);
        }
        else if (s_gpadCount < GPAD_MAX)
        {
            s_gpads[s_gpadCount++] = gc;
            SDL_Log("GamepadController: connected: %s", SDL_GameControllerName(gc));
        }
        else
        {
            SDL_GameControllerClose(gc);
        }
    }

    s_lastN = n;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void GamepadInit(void)
{
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0)
    {
        SDL_Log("GamepadController: failed to init SDL_INIT_GAMECONTROLLER: %s", SDL_GetError());
    }
}

void GamepadPoll(void)
{
    // SDL_PumpEvents is called by the following SDL_PollEvent loop, but we
    // call it here first so SDL_NumJoysticks reflects the latest state before
    // we scan for newly connected controllers.
    SDL_PumpEvents();

    int n = SDL_NumJoysticks();
    if (n != s_lastN)
        scanControllers();

    if (s_gpadCount == 0)
        return;

    SDL_GameController *gc = s_gpads[0];

    // Left analog stick (fallback when D-pad is not pressed).
    Sint16 ax = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX);
    Sint16 ay = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY);

    bool dp_up    = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_UP)    != 0;
    bool dp_down  = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_DOWN)  != 0;
    bool dp_left  = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_LEFT)  != 0;
    bool dp_right = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0;

    // D-pad takes priority; left stick is a fallback.
    bool mv_up    = dp_up    || (ay < -GPAD_AXIS_DEAD);
    bool mv_down  = dp_down  || (ay >  GPAD_AXIS_DEAD);
    bool mv_left  = dp_left  || (ax < -GPAD_AXIS_DEAD);
    bool mv_right = dp_right || (ax >  GPAD_AXIS_DEAD);

    bool jump   = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_A)     != 0;
    bool attack = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_B)     != 0;
    bool fire   = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_X)     != 0;
    bool wpn    = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_Y)     != 0;
    bool esc    = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_START) != 0;
    bool enter  = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_BACK)  != 0;

    setKey(SDLK_UP,     mv_up,    &s_prev_up);
    setKey(SDLK_DOWN,   mv_down,  &s_prev_down);
    setKey(SDLK_LEFT,   mv_left,  &s_prev_left);
    setKey(SDLK_RIGHT,  mv_right, &s_prev_right);
    setKey(SDLK_SPACE,  jump,     &s_prev_jump);
    setKey(SDLK_LCTRL,  attack,   &s_prev_attack);
    setKey(SDLK_LALT,   fire,     &s_prev_fire);
    setKey(SDLK_LSHIFT, wpn,      &s_prev_wpn);
    setKey(SDLK_ESCAPE, esc,      &s_prev_esc);
    setKey(SDLK_RETURN, enter,    &s_prev_enter);
}

bool GamepadIsConnected(void)
{
    return s_gpadCount > 0;
}

#endif // TARGET_OS_IPHONE
