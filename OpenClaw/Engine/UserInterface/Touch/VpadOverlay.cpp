/*
 * OpenClaw-iOS
 * Virtual gamepad overlay – visual style ported from OpenTyrian keyboard.c
 * (Copyright (C) 2007-2009 The OpenTyrian Development Team /
 *  Copyright (C) 2026 Felix Tudoran)
 *
 * Controls mapped to OpenClaw's keyboard scheme (default / arrow-key mode):
 *   D-pad cross  : ← → ↑ ↓ (movement / climbing)
 *   JMP (red)    : Space     – jump
 *   ATK (blue)   : LCtrl     – melee attack
 *   FIR (yellow) : LAlt      – fire projectile
 *   ESC (grey)   : Escape    – pause / menu
 *   WPN (green)  : LShift    – change ammo type
 */

#include "VpadOverlay.h"

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_IPHONE

#include <math.h>
#include <SDL2/SDL.h>

// ---------------------------------------------------------------------------
// Layout (normalised screen coordinates, same reference positions as Tyrian)
// ---------------------------------------------------------------------------

#define VPAD_BTN_COUNT  5
#define VPAD_DPAD_DEAD  0.04f

typedef struct { float cx, cy, r; } VPadBtnPos;

typedef struct {
    float      dpad_cx, dpad_cy, dpad_radius;
    VPadBtnPos btns[VPAD_BTN_COUNT];
} VPadLayout;

// Landscape – mirrors Tyrian's landscape layout exactly;
// BTN order: JMP, ATK, FIR, ESC, WPN
static const VPadLayout vpadLandscape = {
    0.12f, 0.76f, 0.19f,
    {
        { 0.86f, 0.78f, 0.10f  }, // JMP  (Space)  – red
        { 0.75f, 0.63f, 0.075f }, // ATK  (LCtrl)  – blue
        { 0.93f, 0.63f, 0.075f }, // FIR  (LAlt)   – yellow
        { 0.05f, 0.06f, 0.055f }, // ESC  (Escape) – grey
        { 0.96f, 0.06f, 0.055f }, // WPN  (LShift) – green
    }
};

// Portrait – mirrors Tyrian's portrait layout exactly
static const VPadLayout vpadPortrait = {
    0.22f, 0.78f, 0.18f,
    {
        { 0.78f, 0.82f, 0.10f  }, // JMP  (Space)  – red
        { 0.65f, 0.70f, 0.08f  }, // ATK  (LCtrl)  – blue
        { 0.85f, 0.70f, 0.08f  }, // FIR  (LAlt)   – yellow
        { 0.08f, 0.06f, 0.055f }, // ESC  (Escape) – grey
        { 0.92f, 0.06f, 0.055f }, // WPN  (LShift) – green
    }
};

static const VPadLayout *vpad_current_layout(SDL_Window *win)
{
    int w = 1, h = 1;
    if (win) SDL_GetWindowSize(win, &w, &h);
    return (h > w) ? &vpadPortrait : &vpadLandscape;
}

// ---------------------------------------------------------------------------
// Button → SDL key mappings (same order as BTN slots: JMP, ATK, FIR, ESC, WPN)
// ---------------------------------------------------------------------------

static const SDL_Keycode vpadBtnKeys[VPAD_BTN_COUNT] = {
    SDLK_SPACE,   // JMP – jump
    SDLK_LCTRL,   // ATK – melee attack
    SDLK_LALT,    // FIR – fire projectile
    SDLK_ESCAPE,  // ESC – pause / menu
    SDLK_LSHIFT,  // WPN – change ammo type
};

// ---------------------------------------------------------------------------
// Finger tracking (identical pattern to Tyrian keyboard.c FingerTrack)
// ---------------------------------------------------------------------------

#define VPAD_MAX_FINGERS 8
#define VPAD_MAX_KEYS    6

typedef struct {
    SDL_FingerID id;
    SDL_Keycode  keys[VPAD_MAX_KEYS];
    int          keyCount;
    bool         active;
} VPadFingerTrack;

static VPadFingerTrack fingerTracks[VPAD_MAX_FINGERS];

static VPadFingerTrack *findFinger(SDL_FingerID id)
{
    for (int i = 0; i < VPAD_MAX_FINGERS; i++)
        if (fingerTracks[i].active && fingerTracks[i].id == id)
            return &fingerTracks[i];
    return NULL;
}

static VPadFingerTrack *allocFinger(SDL_FingerID id)
{
    for (int i = 0; i < VPAD_MAX_FINGERS; i++) {
        if (!fingerTracks[i].active) {
            fingerTracks[i].active   = true;
            fingerTracks[i].id       = id;
            fingerTracks[i].keyCount = 0;
            return &fingerTracks[i];
        }
    }
    return NULL;
}

static void pressKey(VPadFingerTrack *ft, SDL_Keycode sym)
{
    if (sym == SDLK_UNKNOWN || ft->keyCount >= VPAD_MAX_KEYS) return;
    SDL_Event ev;
    SDL_memset(&ev, 0, sizeof(ev));
    ev.type                = SDL_KEYDOWN;
    ev.key.keysym.sym      = sym;
    ev.key.keysym.scancode = SDL_GetScancodeFromKey(sym);
    SDL_PushEvent(&ev);
    ft->keys[ft->keyCount++] = sym;
}

static void releaseFinger(VPadFingerTrack *ft)
{
    SDL_Event ev;
    for (int i = 0; i < ft->keyCount; i++) {
        if (ft->keys[i] == SDLK_UNKNOWN) continue;
        SDL_memset(&ev, 0, sizeof(ev));
        ev.type                = SDL_KEYUP;
        ev.key.keysym.sym      = ft->keys[i];
        ev.key.keysym.scancode = SDL_GetScancodeFromKey(ft->keys[i]);
        SDL_PushEvent(&ev);
    }
    ft->keyCount = 0;
    ft->active   = false;
}

// Returns true if (x,y) falls inside any VPad zone.
static bool isInVPadZone(float x, float y, SDL_Window *win)
{
    const VPadLayout *layout = vpad_current_layout(win);
    float dx = x - layout->dpad_cx;
    float dy = y - layout->dpad_cy;
    float dr = layout->dpad_radius;
    if (dx*dx + dy*dy <= dr*dr) return true;
    for (int i = 0; i < VPAD_BTN_COUNT; i++) {
        float bx = x - layout->btns[i].cx;
        float by = y - layout->btns[i].cy;
        float r  = layout->btns[i].r;
        if (bx*bx + by*by <= r*r) return true;
    }
    return false;
}

// Update keys held by this finger for its new normalised position.
static void applyTouch(VPadFingerTrack *ft, float x, float y, SDL_Window *win)
{
    const VPadLayout *layout = vpad_current_layout(win);

    // Release previously held keys
    SDL_Event ev;
    for (int i = 0; i < ft->keyCount; i++) {
        if (ft->keys[i] == SDLK_UNKNOWN) continue;
        SDL_memset(&ev, 0, sizeof(ev));
        ev.type                = SDL_KEYUP;
        ev.key.keysym.sym      = ft->keys[i];
        ev.key.keysym.scancode = SDL_GetScancodeFromKey(ft->keys[i]);
        SDL_PushEvent(&ev);
    }
    ft->keyCount = 0;

    // D-pad zone
    float dx = x - layout->dpad_cx;
    float dy = y - layout->dpad_cy;
    float dr = layout->dpad_radius;
    if (dx*dx + dy*dy <= dr*dr) {
        if (dy < -VPAD_DPAD_DEAD) pressKey(ft, SDLK_UP);
        if (dy >  VPAD_DPAD_DEAD) pressKey(ft, SDLK_DOWN);
        if (dx < -VPAD_DPAD_DEAD) pressKey(ft, SDLK_LEFT);
        if (dx >  VPAD_DPAD_DEAD) pressKey(ft, SDLK_RIGHT);
        return;
    }

    // Button zones
    for (int i = 0; i < VPAD_BTN_COUNT; i++) {
        float bx = x - layout->btns[i].cx;
        float by = y - layout->btns[i].cy;
        float r  = layout->btns[i].r;
        if (bx*bx + by*by <= r*r)
            pressKey(ft, vpadBtnKeys[i]);
    }
}



static void fillCircle(SDL_Renderer *r, int cx, int cy, int radius)
{
    for (int dy = -radius; dy <= radius; dy++)
    {
        int w = (int)sqrtf((float)(radius * radius - dy * dy));
        SDL_RenderDrawLine(r, cx - w, cy + dy, cx + w, cy + dy);
    }
}

static void fillCross(SDL_Renderer *r, int cx, int cy, int radius)
{
    int arm   = radius;
    int thick = radius / 3;
    SDL_Rect h = { cx - arm,   cy - thick, arm * 2,   thick * 2 };
    SDL_Rect v = { cx - thick, cy - arm,   thick * 2, arm * 2   };
    SDL_RenderFillRect(r, &h);
    SDL_RenderFillRect(r, &v);
}

// ---------------------------------------------------------------------------
// 5×7 bitmap glyph table (identical encoding to Tyrian keyboard.c)
// bit 4 (0x10) = leftmost pixel
// ---------------------------------------------------------------------------

#define GLYPH_W 5
#define GLYPH_H 7

typedef struct { char ch; Uint8 rows[GLYPH_H]; } VPadGlyph;

static const VPadGlyph vpadGlyphs[] =
{
    // Tyrian originals
    { 'A', { 0x0E,0x11,0x11,0x1F,0x11,0x11,0x11 } },
    { 'C', { 0x0E,0x11,0x10,0x10,0x10,0x11,0x0E } },
    { 'E', { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F } },
    { 'L', { 0x10,0x10,0x10,0x10,0x10,0x10,0x1F } },
    { 'N', { 0x11,0x19,0x15,0x13,0x11,0x11,0x11 } },
    { 'P', { 0x1E,0x11,0x11,0x1E,0x10,0x10,0x10 } },
    { 'S', { 0x0E,0x11,0x10,0x0E,0x01,0x11,0x0E } },
    { 'T', { 0x1F,0x04,0x04,0x04,0x04,0x04,0x04 } },
    // Added for OpenClaw labels (JMP, ATK, FIR, WPN)
    { 'J', { 0x07,0x03,0x03,0x03,0x03,0x13,0x0E } },
    { 'M', { 0x11,0x1B,0x15,0x11,0x11,0x11,0x11 } },
    { 'K', { 0x12,0x14,0x18,0x18,0x14,0x12,0x11 } },
    { 'F', { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x10 } },
    { 'I', { 0x1F,0x04,0x04,0x04,0x04,0x04,0x1F } },
    { 'R', { 0x1E,0x11,0x11,0x1E,0x14,0x12,0x11 } },
    { 'W', { 0x11,0x11,0x11,0x15,0x15,0x1B,0x11 } },
};
#define VPAD_GLYPH_COUNT ((int)(sizeof(vpadGlyphs)/sizeof(vpadGlyphs[0])))

static const VPadGlyph *vpadFindGlyph(char c)
{
    for (int i = 0; i < VPAD_GLYPH_COUNT; i++)
        if (vpadGlyphs[i].ch == c)
            return &vpadGlyphs[i];
    return NULL;
}

// Draw a short label centred on (cx, cy), size proportional to radius.
// Identical to Tyrian's vpad_draw_label().
static void vpad_draw_label(SDL_Renderer *r, int cx, int cy, int radius,
                             const char *label)
{
    int len = 0;
    while (label[len]) len++;
    if (len == 0) return;

    int scale  = radius / 11;
    if (scale < 1) scale = 1;

    int charW  = GLYPH_W * scale;
    int gap    = scale;
    int totalW = len * charW + (len - 1) * gap;
    int totalH = GLYPH_H * scale;

    int startX = cx - totalW / 2;
    int startY = cy - totalH / 2;

    for (int ci = 0; ci < len; ci++)
    {
        const VPadGlyph *g = vpadFindGlyph(label[ci]);
        if (!g) { startX += charW + gap; continue; }

        int gx = startX + ci * (charW + gap);
        for (int row = 0; row < GLYPH_H; row++)
        {
            for (int col = 0; col < GLYPH_W; col++)
            {
                if (g->rows[row] & (0x10 >> col))
                {
                    SDL_Rect px = {
                        gx + col * scale,
                        startY + row * scale,
                        scale, scale
                    };
                    SDL_RenderFillRect(r, &px);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Public overlay draw function
// ---------------------------------------------------------------------------

void VPadDrawOverlay(SDL_Renderer *renderer, SDL_Window *window)
{
    if (!renderer) return;

    int win_w = 1, win_h = 1;
    if (window) SDL_GetWindowSize(window, &win_w, &win_h);

    const VPadLayout *layout = vpad_current_layout(window);
    int minDim = (win_h < win_w) ? win_h : win_w;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // ── D-pad cross (same colours as Tyrian) ─────────────────────────────
    {
        int cx = (int)(layout->dpad_cx * win_w);
        int cy = (int)(layout->dpad_cy * win_h);
        int r  = (int)(layout->dpad_radius * minDim);

        // Dark grey semi-transparent base circle
        SDL_SetRenderDrawColor(renderer, 50, 50, 50, 100);
        fillCircle(renderer, cx, cy, r);

        // White-ish cross shape
        SDL_SetRenderDrawColor(renderer, 220, 220, 220, 160);
        fillCross(renderer, cx, cy, r - 4);
    }

    // ── Action buttons (same colour scheme as Tyrian) ─────────────────────
    // Order: JMP(red), ATK(blue), FIR(yellow), ESC(grey), WPN(green)
    static const struct { Uint8 r, g, b; } btnColors[VPAD_BTN_COUNT] = {
        { 220,  60,  60 },   // JMP – red     (was: Fire/Space in Tyrian)
        {  60, 140, 220 },   // ATK – blue    (was: LKick/LCtrl in Tyrian)
        { 220, 200,  60 },   // FIR – yellow  (was: RKick/LAlt in Tyrian)
        { 160, 160, 160 },   // ESC – grey    (was: Escape in Tyrian)
        {  60, 200,  60 },   // WPN – green   (was: Enter in Tyrian)
    };
    static const char *const btnLabels[VPAD_BTN_COUNT] = {
        "JMP", "ATK", "FIR", "ESC", "WPN"
    };

    for (int i = 0; i < VPAD_BTN_COUNT; i++)
    {
        int cx = (int)(layout->btns[i].cx * win_w);
        int cy = (int)(layout->btns[i].cy * win_h);
        int r  = (int)(layout->btns[i].r  * minDim);

        // Dark semi-transparent background circle
        SDL_SetRenderDrawColor(renderer, 30, 30, 30, 100);
        fillCircle(renderer, cx, cy, r);

        // Coloured foreground circle
        SDL_SetRenderDrawColor(renderer,
            btnColors[i].r, btnColors[i].g, btnColors[i].b, 160);
        fillCircle(renderer, cx, cy, r - 4);

        // White label centred on button
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 220);
        vpad_draw_label(renderer, cx, cy, r, btnLabels[i]);
    }

    // Restore opaque blending for the rest of the frame
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

// ---------------------------------------------------------------------------
// Public input handling (same pattern as Tyrian handleFingerEvent)
// ---------------------------------------------------------------------------

void VPadInit(void)
{
    SDL_memset(fingerTracks, 0, sizeof(fingerTracks));
    // Prevent SDL from synthesising mouse events from touches;
    // VPad handles all finger input directly via injected key events.
    // Use string literals – older SDL versions may not define these macros.
    SDL_SetHint("SDL_TOUCH_MOUSE_EVENTS", "0");
    SDL_SetHint("SDL_MOUSE_TOUCH_EVENTS", "0");
}

bool VPadHandleFingerDown(const SDL_TouchFingerEvent *e, SDL_Window *win)
{
    if (!isInVPadZone(e->x, e->y, win)) return false;
    VPadFingerTrack *ft = findFinger(e->fingerId);
    if (!ft) ft = allocFinger(e->fingerId);
    if (ft) applyTouch(ft, e->x, e->y, win);
    return (ft != NULL);
}

bool VPadHandleFingerMotion(const SDL_TouchFingerEvent *e, SDL_Window *win)
{
    VPadFingerTrack *ft = findFinger(e->fingerId);
    // Only track fingers that were originally grabbed by a VPad zone
    if (!ft) return false;
    applyTouch(ft, e->x, e->y, win);
    return true;
}

bool VPadHandleFingerUp(const SDL_TouchFingerEvent *e)
{
    VPadFingerTrack *ft = findFinger(e->fingerId);
    if (!ft) return false;
    releaseFinger(ft);
    return true;
}

#endif // TARGET_OS_IPHONE
