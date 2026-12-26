/* Game controllers for the PC host: SDL2 (SDL2.dll beside the program, loaded at run time) when it is there, so
 * Xbox, PlayStation 3/4/5, Switch Pro/Joy-Con and other pads all work with SDL's mapping; otherwise XInput only.
 * Controllers take slots 1-8 in the order they were connected; a slot frees when its controller goes away.
 * Each pad is reported as an Xbox-style layout (A = bottom face button, B = right, X = left, Y = top). */
#include <windows.h>
#include <string.h>
#include "gamepad.h"
#include "host.h"

#define NSLOT 8   /* XInput itself knows four */

/* ---- SDL2, by hand (no SDL headers or import library needed) ---- */
typedef struct SDL_GC SDL_GC;
typedef int(__cdecl* SDL_Init_t)(unsigned);
typedef int(__cdecl* SDL_SetHint_t)(const char*, const char*);
typedef int(__cdecl* SDL_EventState_t)(int);
typedef void(__cdecl* SDL_Update_t)(void);
typedef int(__cdecl* SDL_NumJoysticks_t)(void);
typedef int(__cdecl* SDL_IsGameController_t)(int);
typedef SDL_GC*(__cdecl* SDL_GCOpen_t)(int);
typedef int(__cdecl* SDL_GCAttached_t)(SDL_GC*);
typedef void(__cdecl* SDL_GCClose_t)(SDL_GC*);
typedef unsigned char(__cdecl* SDL_GCButton_t)(SDL_GC*, int);
typedef short(__cdecl* SDL_GCAxis_t)(SDL_GC*, int);
typedef int(__cdecl* SDL_GCType_t)(SDL_GC*);
typedef int(__cdecl* SDL_DeviceInstance_t)(int);
typedef void*(__cdecl* SDL_GCJoystick_t)(SDL_GC*);
typedef int(__cdecl* SDL_JoyInstance_t)(void*);
typedef const char*(__cdecl* SDL_GCName_t)(SDL_GC*);
typedef unsigned short(__cdecl* SDL_GCVendor_t)(SDL_GC*);
typedef int(__cdecl* SDL_GCRumble_t)(SDL_GC*, unsigned short, unsigned short, unsigned);

static struct {
    SDL_Update_t update;
    SDL_NumJoysticks_t num;
    SDL_IsGameController_t is_gc;
    SDL_GCOpen_t open;
    SDL_GCAttached_t attached;
    SDL_GCClose_t close;
    SDL_GCButton_t button;
    SDL_GCAxis_t axis;
    SDL_GCType_t type;
    SDL_DeviceInstance_t dev_instance;
    SDL_GCJoystick_t joystick;
    SDL_JoyInstance_t joy_instance;
    SDL_GCName_t name;
    SDL_GCRumble_t rumble;
    SDL_GCVendor_t vendor;
} sdl;

static struct {
    SDL_GC* gc;
    int instance;
} s_slot[NSLOT];

/* ---- XInput fallback ---- */
typedef struct { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } XPad;
typedef struct { DWORD packet; XPad pad; } XState;
typedef DWORD(WINAPI* XInputGetState_t)(DWORD, XState*);
typedef struct { WORD left, right; } XVibration;
typedef DWORD(WINAPI* XInputSetState_t)(DWORD, XVibration*);
static XInputGetState_t s_xinput;
static XInputSetState_t s_xinput_set;
static DWORD s_xinput_retry[NSLOT];   /* an empty XInput slot is slow to ask: ask again only every 2 s */

static int s_backend;             /* 0 none, 1 SDL2, 2 XInput */

#define LOAD(field, type, name) (sdl.field = (type)GetProcAddress(m, name))

/* Steam's own controller is hidden by SDL unless Steam started the game. On a Steam Deck started from its desktop SDL reads the
 * built-in controls directly; where that gives nothing, Steam's is better than none. */
typedef void(__cdecl* SDL_QuitSubSystem_t)(unsigned);
static SDL_Init_t s_sdl_init;
static SDL_SetHint_t s_sdl_hint;
static SDL_QuitSubSystem_t s_sdl_quit;
static void steam_pad(int found) {
    static const char* const name = "SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD";
    static DWORD since;
    static int done;
    const char* deck = getenv("SteamDeck");
    if (found) done = 1;
    if (done || !deck || deck[0] != '1' || !s_sdl_quit) return;
    if (!since) since = GetTickCount() ? GetTickCount() : 1;
    if ((int)(GetTickCount() - since) < 1500) return;
    done = 1;
    if (getenv(name)) return;
    host_log("controllers: none found, asking for Steam's\n");
    s_sdl_quit(0x2200 /* the controllers and joysticks */);
    s_sdl_hint(name, "1");
    s_sdl_init(0x2000);
}

static int sdl_load(void) {
    HMODULE m = LoadLibraryA("SDL2.dll");
    SDL_Init_t init;
    SDL_SetHint_t hint;
    SDL_EventState_t gc_events, joy_events;
    if (!m) return 0;
    init = (SDL_Init_t)GetProcAddress(m, "SDL_Init");
    hint = (SDL_SetHint_t)GetProcAddress(m, "SDL_SetHint");
    gc_events = (SDL_EventState_t)GetProcAddress(m, "SDL_GameControllerEventState");
    joy_events = (SDL_EventState_t)GetProcAddress(m, "SDL_JoystickEventState");
    if (!LOAD(update, SDL_Update_t, "SDL_GameControllerUpdate") || !LOAD(num, SDL_NumJoysticks_t, "SDL_NumJoysticks") ||
        !LOAD(is_gc, SDL_IsGameController_t, "SDL_IsGameController") ||
        !LOAD(open, SDL_GCOpen_t, "SDL_GameControllerOpen") ||
        !LOAD(attached, SDL_GCAttached_t, "SDL_GameControllerGetAttached") ||
        !LOAD(close, SDL_GCClose_t, "SDL_GameControllerClose") ||
        !LOAD(button, SDL_GCButton_t, "SDL_GameControllerGetButton") ||
        !LOAD(axis, SDL_GCAxis_t, "SDL_GameControllerGetAxis") ||
        !LOAD(dev_instance, SDL_DeviceInstance_t, "SDL_JoystickGetDeviceInstanceID") ||
        !LOAD(joystick, SDL_GCJoystick_t, "SDL_GameControllerGetJoystick") ||
        !LOAD(joy_instance, SDL_JoyInstance_t, "SDL_JoystickInstanceID") || !init || !hint) {
        host_log("controllers: SDL2.dll is too old or incomplete, using XInput\n");
        return 0;
    }
    LOAD(type, SDL_GCType_t, "SDL_GameControllerGetType");  /* SDL 2.0.12 and later */
    LOAD(name, SDL_GCName_t, "SDL_GameControllerName");
    LOAD(rumble, SDL_GCRumble_t, "SDL_GameControllerRumble");
    LOAD(vendor, SDL_GCVendor_t, "SDL_GameControllerGetVendor");   /* SDL 2.0.6 */
    /* buttons by position (bottom = A), Nintendo pads too; the prompts show their own labels */
    hint("SDL_GAMECONTROLLER_USE_BUTTON_LABELS", "0");
    hint("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS", "1");
    hint("SDL_JOYSTICK_HIDAPI_PS4_RUMBLE", "1");
    hint("SDL_JOYSTICK_HIDAPI_PS5_RUMBLE", "1");
    if (init(0x2000 /* SDL_INIT_GAMECONTROLLER */) != 0) {
        host_log("controllers: SDL2 did not start, using XInput\n");
        return 0;
    }
    s_sdl_init = init;
    s_sdl_hint = hint;
    s_sdl_quit = (SDL_QuitSubSystem_t)GetProcAddress(m, "SDL_QuitSubSystem");
    if (gc_events) gc_events(0);   /* SDL_IGNORE: the state is read directly, nothing queues up */
    if (joy_events) joy_events(0);
    return 1;
}

void gamepad_init(void) {
    HMODULE m;
    if (s_backend) return;
    if (sdl_load()) {
        s_backend = 1;
        host_log("controllers: SDL2 (Xbox, PlayStation, Switch and other pads)\n");
        return;
    }
    m = LoadLibraryA("xinput1_4.dll");
    if (!m) m = LoadLibraryA("xinput9_1_0.dll");
    s_xinput = m ? (XInputGetState_t)GetProcAddress(m, "XInputGetState") : NULL;
    s_xinput_set = m ? (XInputSetState_t)GetProcAddress(m, "XInputSetState") : NULL;
    s_backend = s_xinput ? 2 : -1;
    host_log("controllers: %s\n", s_xinput ? "XInput (Xbox-style pads only; put SDL2.dll beside the game for others)"
                                           : "none found");
}

static int style_of(SDL_GC* gc) {
    if (!sdl.type) return PAD_STYLE_XBOX;
    switch (sdl.type(gc)) {
    case 3: case 4: case 7: return PAD_STYLE_PLAYSTATION;          /* PS3, PS4, PS5 */
    case 5: case 11: case 12: case 13: return PAD_STYLE_NINTENDO;  /* Switch Pro, Joy-Cons */
    default: return PAD_STYLE_XBOX;
    }
}

void gamepad_update(void) {
    int i, n, k;
    if (s_backend != 1) return;
    sdl.update();
    for (k = 0; k < NSLOT; k++) {
        if (s_slot[k].gc && !sdl.attached(s_slot[k].gc)) {
            host_log("controllers: slot %d disconnected\n", k + 1);
            sdl.close(s_slot[k].gc);
            s_slot[k].gc = NULL;
        }
    }
    for (k = 0; k < NSLOT && !s_slot[k].gc; k++) {}
    steam_pad(k < NSLOT);
    n = sdl.num();
    for (i = 0; i < n; i++) {
        int id, used = 0;
        if (!sdl.is_gc(i)) continue;
        id = sdl.dev_instance(i);
        for (k = 0; k < NSLOT; k++)
            if (s_slot[k].gc && s_slot[k].instance == id) used = 1;
        if (used) continue;
        for (k = 0; k < NSLOT && s_slot[k].gc; k++) {}
        if (k == NSLOT) break;
        s_slot[k].gc = sdl.open(i);
        if (s_slot[k].gc) {
            s_slot[k].instance = sdl.joy_instance(sdl.joystick(s_slot[k].gc));
            host_log("controllers: slot %d is %s (vendor %04x)\n", k + 1, sdl.name ? sdl.name(s_slot[k].gc) : "a controller", sdl.vendor ? sdl.vendor(s_slot[k].gc) : 0);
        }
    }
}

/* A handheld's own controls: on a Steam Deck they come through Steam as a controller of Valve's (28DE), and Steam lists them
 * first. A controller connected to it can look the same, so the one found first stays it for as long as it is there. */
int gamepad_builtin(void) {
    static int slot;
    int k, first = 0;
    if (s_backend != 1) return 0;
    if (slot && s_slot[slot - 1].gc) return slot;
    slot = 0;
    for (k = 0; k < NSLOT && !slot; k++) {
        if (!s_slot[k].gc) continue;
        if (!first) first = k + 1;
        if (sdl.vendor && sdl.vendor(s_slot[k].gc) == 0x28DE) slot = k + 1;
    }
    if (!slot) slot = first;
    if (slot) host_log("controllers: slot %d is the handheld's own\n", slot);
    return slot;
}

/* The GameCube pad has one motor, on or off; the game also keeps a strength per vibe (0.2-1.0, the PS2/Xbox
 * pads' level), so PC pads get that strength on both motors. SDL stops a rumble after its duration: a rumble
 * still on is sent again before then (gamepad_get, every frame). */
static float s_rumble[NSLOT];
static DWORD s_rumble_sent[NSLOT];

static void rumble_send(int k) {
    WORD lo = (WORD)(s_rumble[k] * 0xC000), hi = (WORD)(s_rumble[k] * 0x9000);
    if (s_backend == 1 && sdl.rumble && s_slot[k].gc) sdl.rumble(s_slot[k].gc, lo, hi, s_rumble[k] > 0 ? 2000 : 0);
    if (s_backend == 2 && s_xinput_set) {
        XVibration v = {lo, hi};
        s_xinput_set(k, &v);
    }
    s_rumble_sent[k] = GetTickCount();
}

int gamepad_get(int slot, GamepadState* out) {
    memset(out, 0, sizeof *out);
    if (slot < 1 || slot > (s_backend == 2 ? 4 : NSLOT)) return 0;
    if (s_rumble[slot - 1] > 0 && GetTickCount() - s_rumble_sent[slot - 1] > 1000) rumble_send(slot - 1);
    if (s_backend == 1) {
        /* SDL buttons: A B X Y Back Guide Start LS RS LB RB DUp DDown DLeft DRight */
        static const unsigned masks[15] = {GP_A, GP_B, GP_X, GP_Y, GP_BACK, 0, GP_START, GP_LS, GP_RS, GP_LB, GP_RB,
                                           GP_DUP, GP_DDOWN, GP_DLEFT, GP_DRIGHT};
        SDL_GC* gc = s_slot[slot - 1].gc;
        int b, y;
        if (!gc) return 0;
        for (b = 0; b < 15; b++)
            if (masks[b] && sdl.button(gc, b)) out->buttons |= masks[b];
        out->lx = sdl.axis(gc, 0);
        y = sdl.axis(gc, 1);
        out->ly = y == -32768 ? 32767 : -y;    /* SDL: down is positive */
        out->rx = sdl.axis(gc, 2);
        y = sdl.axis(gc, 3);
        out->ry = y == -32768 ? 32767 : -y;
        out->lt = sdl.axis(gc, 4) * 255 / 32767;
        out->rt = sdl.axis(gc, 5) * 255 / 32767;
        out->style = style_of(gc);
        return 1;
    }
    if (s_backend == 2) {
        XState x;
        DWORD now = GetTickCount();
        if (s_xinput_retry[slot - 1] && now - s_xinput_retry[slot - 1] < 2000) return 0;
        if (s_xinput(slot - 1, &x) != 0) {
            s_xinput_retry[slot - 1] = now ? now : 1;
            return 0;
        }
        s_xinput_retry[slot - 1] = 0;
        out->buttons = x.pad.buttons;   /* XInput's own masks are the GP_ values */
        out->lx = x.pad.lx;
        out->ly = x.pad.ly;
        out->rx = x.pad.rx;
        out->ry = x.pad.ry;
        out->lt = x.pad.lt;
        out->rt = x.pad.rt;
        out->style = PAD_STYLE_XBOX;
        return 1;
    }
    return 0;
}

void gamepad_rumble(int slot, float strength) {
    if (slot < 1 || slot > (s_backend == 2 ? 4 : NSLOT)) return;
    if (strength < 0) strength = 0;
    if (strength > 1) strength = 1;
    if (strength == s_rumble[slot - 1]) return;
    s_rumble[slot - 1] = strength;
    rumble_send(slot - 1);
}

void gamepad_rumble_all_off(void) {
    int k;
    for (k = 0; k < NSLOT; k++)
        if (s_rumble[k] > 0) { s_rumble[k] = 0; rumble_send(k); }
}
