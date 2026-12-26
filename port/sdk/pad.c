/* PC version of the Nintendo SDK: controllers.
 * Players 1-8 read the keyboard and mouse and/or a controller (port/host/gamepad.c) as controls.ini beside the program says (written by
 * Gauntlet Launcher, format in launcher/CONTROLS.md); without it player 1 has the keyboard and controller 1, and
 * players 2-8 controllers 2-8. A player with nothing connected reports no controller. Headless test runs use a script instead (-input "30:down,45:a", or with + between entries:
 * at frame 30 press down, at frame 45 press A; each press is held 4 frames). */
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "types.h"
#include <dolphin/pad.h>
#include "../host/tryout.h"
#include "../host/host.h"
#include "../host/gfx.h"
#include "../host/gamepad.h"
#include "../host/menu_pc.h"
#include "../host/net_game.h"
#include "../host/chat.h"

#define NPORT 8   /* players: the game reads eight pads (gc/sysservice.c, gc/g3dpad.c) */

BOOL PADInit(void) { return TRUE; }
BOOL PADReset(u32 mask) { return TRUE; }
BOOL PADRecalibrate(u32 mask) { return TRUE; }

static u16 button_bit(const char* name, int len) {
    static const struct { const char* name; u16 bit; } names[] = {
        {"a", PAD_BUTTON_A}, {"b", PAD_BUTTON_B}, {"x", PAD_BUTTON_X}, {"y", PAD_BUTTON_Y},
        {"start", PAD_BUTTON_START}, {"z", PAD_TRIGGER_Z}, {"l", PAD_TRIGGER_L}, {"r", PAD_TRIGGER_R},
        {"up", PAD_BUTTON_UP}, {"down", PAD_BUTTON_DOWN}, {"left", PAD_BUTTON_LEFT}, {"right", PAD_BUTTON_RIGHT},
    };
    int i;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++)
        if ((int)strlen(names[i].name) == len && !strncmp(names[i].name, name, len)) return names[i].bit;
    return 0;
}

/* what the script holds at this frame: buttons, and the stick (su, sd, sl, sr);
   "100:sr*60" holds for 60 frames instead of 4; "aim" is the aim-mode key */
static int s_script_aim;
static u16 scripted_buttons(const char* p, int frame, s8* sx, s8* sy) {
    u16 held = 0;
    while (*p) {
        char* end;
        int at = (int)strtol(p, &end, 10);
        const char* name;
        if (end == p || *end != ':') break;
        name = end + 1;
        p = name;
        int len, hold = 4;
        while (*p && *p != ',' && *p != '+' && *p != '*') p++;
        len = (int)(p - name);
        if (*p == '*') {
            hold = (int)strtol(p + 1, &end, 10);
            p = end;
        }
        if (frame >= at && frame < at + hold) {
            held |= button_bit(name, len);
            if (len == 3 && !strncmp(name, "aim", 3)) s_script_aim = 1;
            if (len == 2 && name[0] == 's') {
                if (name[1] == 'u') *sy = 127;
                if (name[1] == 'd') *sy = -127;
                if (name[1] == 'l') *sx = -127;
                if (name[1] == 'r') *sx = 127;
            }
        }
        if (*p == ',' || *p == '+') p++;
    }
    return held;
}

/* ---- the keyboard, the mouse and controllers, as controls.ini (written by Gauntlet Launcher) maps them ---- */
/* the GameCube inputs controls.ini names, in this order */
enum { IN_A, IN_B, IN_X, IN_Y, IN_Z, IN_L, IN_R, IN_START, IN_DUP, IN_DDOWN, IN_DLEFT, IN_DRIGHT, IN_BUTTONS,
       IN_SUP = IN_BUTTONS, IN_SDOWN, IN_SLEFT, IN_SRIGHT,
       /* game actions: they press whichever GameCube button the player's control style (always Default since the Style page went)
          gives that action, so the mouse keeps light/heavy attack in every style */
       IN_QUICK, IN_HEAVY, IN_MAGIC, IN_TURBO, IN_CHARGE,
       IN_AIMMODE,   /* switches cursor aim / movement aim (not a game button) */
       IN_CHAT,      /* opens and closes the online chat (chat.c; not a game button) */
       IN_ALL };
#define KEYS_PER_INPUT 3
/* the mouse wheel's codes, past Windows' own (1-255), so an older version passes over them */
#define WHEEL_UP 256
#define WHEEL_DOWN 257
#define KEY_CODES 258
static const char* const s_in_names[IN_ALL] = {"A", "B", "X", "Y", "Z", "L", "R", "Start", "DUp", "DDown", "DLeft",
                                               "DRight", "StickUp", "StickDown", "StickLeft", "StickRight",
                                               "QuickAttack", "HeavyAttack", "Magic", "Turbo", "Charge",
                                               "AimMode", "Chat"};
/* the button each action is on, by control style (controls.c special_btn_masks):
   Default, Arcade, Robotron, One Handed */
static const u16 s_action_bits[4][5] = {
    {PAD_BUTTON_A, PAD_BUTTON_Y, PAD_BUTTON_X, PAD_BUTTON_B, PAD_TRIGGER_L},
    {PAD_BUTTON_A, PAD_BUTTON_B, PAD_BUTTON_X, PAD_BUTTON_Y, PAD_TRIGGER_L},
    {PAD_BUTTON_A, PAD_TRIGGER_L, PAD_BUTTON_B, PAD_TRIGGER_R, PAD_BUTTON_X},
    {PAD_BUTTON_A, PAD_TRIGGER_L, PAD_BUTTON_B, PAD_TRIGGER_R, 0}};
int pc_pad_scheme(int chan); /* controls.c */
static const u16 s_in_bits[IN_BUTTONS] = {PAD_BUTTON_A, PAD_BUTTON_B, PAD_BUTTON_X, PAD_BUTTON_Y, PAD_TRIGGER_Z,
                                          PAD_TRIGGER_L, PAD_TRIGGER_R, PAD_BUTTON_START, PAD_BUTTON_UP,
                                          PAD_BUTTON_DOWN, PAD_BUTTON_LEFT, PAD_BUTTON_RIGHT};
static const struct { const char* name; unsigned mask; } s_xnames[] = {
    {"A", GP_A}, {"B", GP_B}, {"X", GP_X}, {"Y", GP_Y}, {"LB", GP_LB}, {"RB", GP_RB}, {"LT", GP_LT},
    {"RT", GP_RT}, {"Back", GP_BACK}, {"Start", GP_START}, {"LS", GP_LS}, {"RS", GP_RS}, {"DUp", GP_DUP},
    {"DDown", GP_DDOWN}, {"DLeft", GP_DLEFT}, {"DRight", GP_DRIGHT}};

static struct {
    int loaded;
    int keyboard[NPORT];                    /* this player reads the keyboard and mouse */
    int controller[NPORT];                  /* controller slot 1-8, 0: none */
    int keys[IN_ALL][KEYS_PER_INPUT];    /* virtual-key codes (mouse buttons are 1, 2, 4, 5, 6; the wheel WHEEL_UP, WHEEL_DOWN), 0: none */
    int cursor_aim;                      /* [Keyboard] CursorAim: 1 attacks and faces go to the pointer, 0 movement */
    unsigned xbtn[IN_BUTTONS];           /* GP_ masks, ORed */
} s_ctl;

static int s_style = PAD_STYLE_KEYBOARD; /* the device player 1 used last, for the button prompts */
int pc_input_style(void) { return g_host.style > 0 ? g_host.style - 1 : s_style; }
static int s_dev_style[NPORT + 1];        /* each controller's own (0 is the keyboard) */
static int port_device(int p);
/* the device this player (1-8) plays with, for the prompts in their own column; 0, or nobody's: as above */
int pc_player_style(int player) {
    int d = g_host.style > 0 || player < 1 || player > NPORT ? -1 : port_device(player - 1);
    return d < 0 ? pc_input_style() : d == 0 ? PAD_STYLE_KEYBOARD : s_dev_style[d];
}
static void ctl_load(void);
/* a face button (0 A, 1 B, 2 X, 3 Y) nothing is bound to, asked for by a prompt on screen: the key that prompt shows
   works while it is up (pc_prompt_vk and pc_prompt_pad below) */
static struct { int vk, key_frame, pad_frame; } s_lent[4] = {{0, -10, -10}, {0, -10, -10}, {0, -10, -10}, {0, -10, -10}};
static const unsigned s_face_bits[4] = {GP_A, GP_B, GP_X, GP_Y};
static int lent(int frame) { return host_frame_number() - frame <= 2; }

static const int s_def_keys[IN_ALL][KEYS_PER_INPUT] = {
        /* one bind per action (as the launcher writes it): the attack keys sit on the actions, not on A/B/X/Y/L */
        {0}, {0}, {0}, {0}, {'C'},
        {0}, {VK_SHIFT}, {VK_RETURN, VK_ESCAPE}, {'R'}, {'F'}, {'1', WHEEL_UP}, {'2', WHEEL_DOWN},
        {'W'}, {'S'}, {'A'}, {'D'},
        {'J', VK_SPACE, VK_LBUTTON}, {'I', VK_RBUTTON}, {'L', VK_MBUTTON}, {'E', VK_XBUTTON1}, {'Q', VK_XBUTTON2},
        {'T'}, {VK_TAB}};
static const unsigned s_def_xbtn[IN_BUTTONS] = {GP_A, GP_B, GP_X, GP_Y, GP_RB | GP_BACK, GP_LT, GP_RT, GP_START,
                                            GP_DUP, GP_DDOWN, GP_DLEFT, GP_DRIGHT};
static void ctl_defaults(void) {
    int i;
    for (i = 0; i < NPORT; i++) {
        s_ctl.keyboard[i] = i == 0;
        s_ctl.controller[i] = i + 1;
    }
    memcpy(s_ctl.keys, s_def_keys, sizeof s_def_keys);
    memcpy(s_ctl.xbtn, s_def_xbtn, sizeof s_def_xbtn);
    s_ctl.cursor_aim = 1;
}

/* the chat's own key is new to these keys: it stays off when they use it for something else */
static void chat_key_free(int (*keys)[KEYS_PER_INPUT]) {
    int i, k;
    for (i = 0; i < IN_CHAT; i++)
        for (k = 0; k < KEYS_PER_INPUT; k++)
            if (keys[i][k] == keys[IN_CHAT][0]) memset(keys[IN_CHAT], 0, sizeof keys[IN_CHAT]);
}

/* binds from before the wheel could be bound: it gets its default job, Previous and Next Item, beside the keys there. Nothing
   already set changes; a row with three keys, or a wheel that has a job, stays as it is */
static void wheel_key_add(int (*keys)[KEYS_PER_INPUT]) {
    static const int job[2][2] = {{IN_DLEFT, WHEEL_UP}, {IN_DRIGHT, WHEEL_DOWN}};
    int i, k, j;
    for (j = 0; j < 2; j++) {
        int used = 0, *row = keys[job[j][0]];
        for (i = 0; i < IN_ALL; i++)
            for (k = 0; k < KEYS_PER_INPUT; k++) used |= keys[i][k] == job[j][1];
        for (k = 0; k < KEYS_PER_INPUT && !used; k++)
            if (!row[k]) row[k] = job[j][1], used = 1;
    }
}

static void ctl_load(void) {
    char path[MAX_PATH], buf[128], sect[16];
    int i, k;
    ctl_defaults();
    host_exe_dir(path, sizeof path - 16);
    strcat(path, "controls.ini");
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        s_ctl.loaded = 1;
        return;
    }
    s_ctl.cursor_aim = GetPrivateProfileIntA("Keyboard", "CursorAim", 1, path) != 0;
    for (i = 0; i < NPORT; i++) {
        snprintf(sect, sizeof sect, "Player%d", i + 1);
        s_ctl.keyboard[i] = GetPrivateProfileIntA(sect, "Keyboard", s_ctl.keyboard[i], path) != 0;
        s_ctl.controller[i] = GetPrivateProfileIntA(sect, "Controller", s_ctl.controller[i], path);
        if (s_ctl.controller[i] < 0 || s_ctl.controller[i] > NPORT) s_ctl.controller[i] = 0;
    }
    for (i = 0; i < IN_ALL; i++) { /* "74,32,1": up to three key codes; a key that is there but empty means none */
        if (GetPrivateProfileStringA("Keyboard", s_in_names[i], "\x01", buf, sizeof buf, path) && buf[0] != 1) {
            char* tok = strtok(buf, ", ");
            memset(s_ctl.keys[i], 0, sizeof s_ctl.keys[i]);
            for (k = 0; tok && k < KEYS_PER_INPUT; k++, tok = strtok(NULL, ", ")) s_ctl.keys[i][k] = atoi(tok);
        } else if (buf[0] == 0) {
            memset(s_ctl.keys[i], 0, sizeof s_ctl.keys[i]);
        }
    }
    if (GetPrivateProfileStringA("Keyboard", s_in_names[IN_CHAT], "\x01", buf, sizeof buf, path) && buf[0] == 1)
        chat_key_free(s_ctl.keys);   /* a file from before the chat */
    if (!GetPrivateProfileIntA("Keyboard", "Wheel", 0, path)) wheel_key_add(s_ctl.keys);
    for (i = 0; i < IN_BUTTONS; i++) {
        if (GetPrivateProfileStringA("Controller", s_in_names[i], "\x01", buf, sizeof buf, path) && buf[0] != 1) {
            char* tok = strtok(buf, ", ");
            s_ctl.xbtn[i] = 0;
            while (tok) {
                for (k = 0; k < (int)(sizeof s_xnames / sizeof s_xnames[0]); k++)
                    if (!_stricmp(tok, s_xnames[k].name)) s_ctl.xbtn[i] |= s_xnames[k].mask;
                tok = strtok(NULL, ", ");
            }
        } else if (buf[0] == 0) {
            s_ctl.xbtn[i] = 0;
        }
    }
    {
        char on[80] = "";
        for (i = 0; i < NPORT; i++) snprintf(on + strlen(on), sizeof on - strlen(on), " %s%d", s_ctl.keyboard[i] ? "k" : "", s_ctl.controller[i]);
        host_log("controls.ini read: players 1-8 on controllers (k: keyboard)%s\n", on);
    }
    s_ctl.loaded = 1;
}

/* headless -keysim: is this key held now (vk), or, with vk 0, which buttons of controller 1 are */
static unsigned keysim(int vk) {
    const char* p = g_host.keysim;
    int now = host_frame_number();
    unsigned pad = 0;
    while (*p) {
        char* end;
        int at = (int)strtol(p, &end, 10), hold = 4, is_pad;
        unsigned v;
        if (end == p || *end != ':') break;
        p = end + 1;
        is_pad = *p == 'p';
        if (is_pad) p++;
        v = (unsigned)strtoul(p, &end, is_pad ? 16 : 10);
        p = end;
        if (*p == '*') hold = (int)strtol(p + 1, &end, 10), p = end;
        if (now >= at && now < at + hold) {
            if (is_pad) pad |= v;
            else if (vk && (int)v == vk) return 1;
        }
        while (*p && *p != ',') p++;
        if (*p == ',') p++;
    }
    return vk ? 0 : pad;
}
/* the wheel as two keys. A notch has no length, so each one is a short press, with a frame let go after it so that the next
   one counts too. Only in play: in menus, text fields and the chat the wheel is theirs, and nothing is left over from there */
static struct {
    int vk;        /* the "key" held now, or 0 */
    int queue;     /* notches still to press, + = up */
    int turned;    /* this frame's notches, for setting a bind */
    double since;
} s_wheel;
#define WHEEL_PRESS 0.034   /* seconds: one frame of the GameCube's */
#define WHEEL_QUEUE 4       /* a longer spin than this is cut off, or the item bar would go on after the finger stopped */
static int wheel_free(void);
static void wheel_step(void) {   /* once per frame, however often the pads are read */
    static int frame = -1;
    int n;
    if (frame == host_frame_number()) return;
    frame = host_frame_number();
    s_wheel.turned = n = pc_wheel_notches();
    if (!wheel_free()) {
        s_wheel.vk = s_wheel.queue = 0;
        return;
    }
    if (n) {
        if ((n > 0) != (s_wheel.queue > 0)) s_wheel.queue = 0;
        s_wheel.queue += n;
        if (s_wheel.queue > WHEEL_QUEUE) s_wheel.queue = WHEEL_QUEUE;
        if (s_wheel.queue < -WHEEL_QUEUE) s_wheel.queue = -WHEEL_QUEUE;
    }
    if (s_wheel.vk) {
        if (host_seconds() - s_wheel.since >= WHEEL_PRESS) s_wheel.vk = 0;
    } else if (s_wheel.queue) {
        s_wheel.vk = s_wheel.queue > 0 ? WHEEL_UP : WHEEL_DOWN;
        s_wheel.queue += s_wheel.queue > 0 ? -1 : 1;
        s_wheel.since = host_seconds();
    }
}
static int hand_echo(int vk, int down);
static int vk_down(int vk) {
    if (vk == WHEEL_UP || vk == WHEEL_DOWN) return s_wheel.vk == vk;
    if (pc_tryout()) return tryout_key(vk);
    return hand_echo(vk, g_host.headless ? keysim(vk) != 0 : (GetAsyncKeyState(vk) & 0x8000) != 0);
}
static int keys_live(void) { return pc_tryout() ? tryout_active() : g_host.headless ? g_host.keysim[0] != 0 : gfx_focused(); }
static int pad_state(int slot, GamepadState* g) {
    if (!g_host.headless || pc_tryout()) return gamepad_get(slot, g);
    memset(g, 0, sizeof *g);
    if (slot == 1) g->buttons = keysim(0);
    return slot == 1;
}
static int is_mouse(int vk);
static int hand_padding(void);
static int s_click_held;   /* the left click that picked the keyboard and mouse is still down: it is no attack */
static int key(int vk) {
    if (vk == VK_LBUTTON && s_click_held) return 0;
    if (chat_takes_keys()) return 0;   /* a line is being written: neither the hero nor a menu hears it */
    /* while a menu is up the mouse buttons point and click there (menu_pc.c) instead of pressing bound buttons */
    if (is_mouse(vk) && (pc_menu_mouse_owned() || hand_padding())) return 0;
    /* while a name is being typed the letter keys type, so only Enter, Esc, the arrows and the mouse act */
    if (pc_text_active() && !(vk == VK_RETURN || vk == VK_ESCAPE || (vk >= VK_LEFT && vk <= VK_DOWN) || is_mouse(vk)))
        return 0;
    if (vk == VK_LBUTTON || vk == VK_RBUTTON) { /* the physical buttons, also with swapped mouse buttons */
        if (GetSystemMetrics(SM_SWAPBUTTON)) vk = vk == VK_LBUTTON ? VK_RBUTTON : VK_LBUTTON;
    }
    return vk > 0 && vk < KEY_CODES && vk_down(vk);
}
/* Enter and Esc in menus count only once they have been let go inside the menu, so the press that opened a
   menu (as Start) does not also choose or close something in it */
static int s_enter_armed, s_esc_armed, s_enter_start_armed = 1, s_esc_start_armed = 1;
static int menu_key(int menu, int vk, int* armed) {
    int down = key(vk);
    if (!menu) {
        *armed = 0;
        return 0;
    }
    if (!down) *armed = 1;
    return *armed && down;
}
/* the key table input_key reads: controls.ini's, or the hero's own while read_keys reads its player (binds below) */
static int (*s_cur_keys)[KEYS_PER_INPUT] = s_ctl.keys;
static int input_key(int in) {
    int k, menu = pc_menu_mouse_owned();
    for (k = 0; k < KEYS_PER_INPUT; k++) {
        int vk = s_cur_keys[in][k];
        /* in menus Esc goes back and Enter accepts, whatever they are bound to; out of them, as Start, they count
           only once let go after a menu closed (so closing the pause menu with Esc does not open it again) */
        if (in == IN_START && (vk == VK_ESCAPE || vk == VK_RETURN)) {
            int* armed = vk == VK_ESCAPE ? &s_esc_start_armed : &s_enter_start_armed;
            if (menu) {
                *armed = 0;
                continue;
            }
            if (!key(vk)) *armed = 1;
            if (*armed && key(vk)) return 1;
            continue;
        }
        if (key(vk)) return 1;
    }
    if (in == IN_B && menu_key(menu, VK_ESCAPE, &s_esc_armed)) return 1;
    if (in == IN_A && menu_key(menu, VK_RETURN, &s_enter_armed)) return 1;
    return in <= IN_Y && lent(s_lent[in].key_frame) && key(s_lent[in].vk);
}
/* controller axis to the raw GameCube range (about +-110 at full tilt); PADClamp then applies the GameCube's own
   dead zone and octagon, as the console does */
static s8 axis(int v) {
    int a = v * 110 / 32767;
    if (a > 127) a = 127;
    if (a < -127) a = -127;
    return (s8)a;
}

/* ---- which device plays which player (the join plan) ----
 * Devices: 0 the keyboard and mouse, 1-8 the controllers in connect order. No device belongs to anyone at first:
 * Start (Enter/Esc on the keyboard) on a free device gives it to a player, the one waiting for a new device
 * (Change Input, or its controller was lost) or else the first player not in the game, so on the title it becomes
 * player 1 and during play it joins a new player; a free device's other buttons do nothing. A player who leaves the
 * game frees its device after a moment. controls.ini [PlayerN] Keyboard/Controller are no longer used. */
#define NDEV (1 + NPORT)
static int s_owner[NDEV] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};   /* the pad port (player) each device plays, -1 free */
static int s_start_prev[NDEV];
static int s_wants[NDEV];    /* Start was pressed on this free device; until which frame it waits for a place in the match */
static int s_swallow[NDEV];   /* the Start that took over a player in play is not a pause: ignored until released */
static int s_wait[NPORT];       /* this player waits for a device */
static int s_inject[NPORT];     /* press Start once for this player (its controller was lost in play: pause) */
static double s_idle[NPORT];    /* seconds this player's device has had no player in the game and was not used */
static double s_orphan;         /* seconds the game has had players here and no device for any of them */
int pc_port_active(int port);    /* controls.c: the game has a player on this pad port */
int pc_join_waiting(int port);   /* controls.c: a new player waits here for the hero pick */
void pc_join_cancel(int port);
int pc_port_in_play(int port);   /* controls.c: ... and it is playing (a game mode, no menu) */
int pc_title_menu_open(void);    /* controls.c: the title's menu is up */
static const char* dev_name(int d) {
    static const char* n[NDEV] = {"keyboard and mouse", "controller 1", "controller 2", "controller 3", "controller 4",
                                  "controller 5", "controller 6", "controller 7", "controller 8"};
    return n[d];
}
/* A handheld (Steam Deck): one player holds everything on it. The sticks and buttons are a controller, but the trackpads, the
 * touch screen, the back buttons and whatever else Steam's layout turns into keys arrive as the keyboard and mouse. The two
 * are a pair there: they always play the same player, both are read, and the one used last decides the button pictures and
 * who aims. Any other controller joins with its Start as everywhere. Elsewhere s_hand.pad is 0 and nothing changes. */
static struct {
    int on;             /* this is a handheld */
    int pad;            /* the built-in controller's device, 0: no handheld, or not found yet */
    int now;            /* which of the pair was used last: 0 the keys, else pad */
    double used;        /* host_seconds a button of the controller was held last */
    double busy;        /* the same, but its sticks count too */
    int drop;           /* the keys' Start came together with a button of the controller: ignored until let go */
} s_hand;
static int handheld(void) {
    static int is = -1;
    if (is < 0) {
        const char* e = getenv("SteamDeck");      /* Steam sets it for every game on a Deck, through Proton too */
        is = g_host.handheld || (e && e[0] == '1');
        if (is) host_log("input: a handheld: its controls, keys and mouse are one player's\n");
    }
    return is;
}
/* Started without Steam, on the Deck's desktop, Steam's desktop layout stays on: every press of a button also arrives as a key
 * or a click (A is Enter, B Esc, R1 Alt ...). Such a key is no press of its own: when the button it stands for is held as it
 * goes down, or was a moment ago, it is ignored until it is let go. Keys of a real keyboard or the back buttons stay. */
static const struct { unsigned char vk; unsigned button; } s_desktop[] = {
    {VK_RETURN, GP_A}, {VK_ESCAPE, GP_B | GP_START}, {VK_SPACE, GP_Y}, {VK_TAB, GP_BACK}, {VK_CONTROL, GP_LB}, {VK_LCONTROL, GP_LB},
    {VK_MENU, GP_RB}, {VK_LMENU, GP_RB}, {VK_LEFT, GP_DLEFT}, {VK_RIGHT, GP_DRIGHT}, {VK_UP, GP_DUP}, {VK_DOWN, GP_DDOWN},
    {VK_LBUTTON, GP_RT}, {VK_RBUTTON, GP_LT}
};
#define NDESKTOP (int)(sizeof s_desktop / sizeof s_desktop[0])
static double s_echo_held[NDESKTOP];                /* host_seconds the button was held last */
static unsigned char s_echo_key[NDESKTOP];          /* 0 up, 1 a key of its own, 2 an echo */
static int s_echoes, s_lone_keys;                   /* how many so far; keys that came while there was no controller at all */
static double s_desktop_until;                      /* how long the hint about it stays, 0 not shown yet */
static void echo_step(const GamepadState* g) {
    unsigned b = g->buttons;
    int i;
    b |= g->lt > 40 ? GP_LT : 0;
    b |= g->rt > 40 ? GP_RT : 0;
    b |= g->lx < -8000 ? GP_DLEFT : g->lx > 8000 ? GP_DRIGHT : 0;
    b |= g->ly < -8000 ? GP_DDOWN : g->ly > 8000 ? GP_DUP : 0;
    for (i = 0; i < NDESKTOP; i++)
        if (b & s_desktop[i].button) s_echo_held[i] = host_seconds();
}
static int hand_echo(int vk, int down) {
    int i;
    if (!s_hand.on) return down;
    for (i = 0; i < NDESKTOP && s_desktop[i].vk != vk; i++) {}
    if (i == NDESKTOP) return down;
    if (!down) s_echo_key[i] = 0;
    else if (!s_echo_key[i]) {
        s_echo_key[i] = 1;
        if (!s_hand.pad) s_lone_keys++;
        else if (s_echo_held[i] > 0 && host_seconds() - s_echo_held[i] < 0.15) {
            s_echo_key[i] = 2;
            if (++s_echoes == 1) host_log("input: Steam's desktop layout is on, its keys are ignored\n");
        }
    }
    return s_echo_key[i] == 1;
}
/* the window's own keys (gfx_gl.c: typed characters, Alt+Enter) and clicks (menu_pc.c) */
int pc_key_echo(int vk) {
    GamepadState g;
    int i;
    if (!s_hand.on || !s_hand.pad) return 0;
    if (pad_state(s_hand.pad, &g)) echo_step(&g);
    for (i = 0; i < NDESKTOP; i++)
        if (s_desktop[i].vk == vk) return s_echo_key[i] == 2 || (s_echo_key[i] == 0 && s_echo_held[i] > 0 && host_seconds() - s_echo_held[i] < 0.15);
    return 0;
}
/* gamemain.c: 1 while the hint about the desktop layout is to be shown, once per start */
int pc_desktop_hint(void) {
    if (!s_hand.on || (s_echoes < 3 && s_lone_keys < 3)) return 0;
    if (s_desktop_until == 0) {
        s_desktop_until = host_seconds() + 12;
        host_log("input: desktop hint shown (%d echoes, %d keys without a controller)\n", s_echoes, s_lone_keys);
    }
    return host_seconds() < s_desktop_until;
}
static int in_pair(int d) { return s_hand.pad && (d == 0 || d == s_hand.pad); }
static int hand_padding(void) { return s_hand.pad && s_hand.now; }
static int port_device(int p) {
    int d;
    for (d = 0; d < NDEV; d++)
        if (s_owner[d] == p) return in_pair(d) ? s_hand.now : d;
    return -1;
}
/* the controller of this player that can rumble, 0 none */
static int port_pad(int p) {
    int d = port_device(p);
    return d >= 0 && in_pair(d) ? s_hand.pad : d > 0 ? d : 0;
}
static void own(int d, int p) {
    s_owner[d] = p;
    if (in_pair(d)) s_owner[0] = s_owner[s_hand.pad] = p;
}
/* before the devices are read: finds the pair and keeps it together */
static void hand_step(void) {
    int pad;
    GamepadState g;
    s_hand.on = handheld();
    if (!s_hand.on) return;
    pad = g_host.headless ? 1 : gamepad_builtin();
    if (pad != s_hand.pad) {
        s_hand.pad = s_hand.now = pad;
        if (pad) own(0, s_owner[pad] >= 0 ? s_owner[pad] : s_owner[0]);
    }
    if (pad && pad_state(pad, &g)) {
        if (g.buttons || g.lt > 160 || g.rt > 160) s_hand.used = host_seconds();
        echo_step(&g);
    }
}
/* what one of the pair sent: who was used last, and no key that only repeats a button of the controller */
static void hand_note(int d, PADStatus* s) {
    int used = s->button || s->stickX > 40 || s->stickX < -40 || s->stickY > 40 || s->stickY < -40;
    double quiet = host_seconds() - s_hand.used;
    if (d == 0) {
        /* without a layout of Steam's the Deck sends B as the controller's B and as Esc, which would pause */
        if (!(s->button & PAD_BUTTON_START)) s_hand.drop = 0;
        else if (quiet < 0.1) s_hand.drop = 1;
        if (s_hand.drop) s->button &= ~PAD_BUTTON_START;
        /* a held stick with Steam's keys beside it must not turn the pictures back and forth on every frame */
        if (used && !s_hand.drop && quiet > 0.5 && host_seconds() - s_hand.busy > 0.5 && s_hand.now) {
            s_hand.now = 0;
            host_log("input: the handheld sends keys\n");
        }
    } else if (used) {
        s_hand.busy = host_seconds();
        if (s_hand.now) return;
        s_hand.now = d;
        host_log("input: the handheld sends controller buttons\n");
    }
}
static s8 stronger(s8 a, s8 b) { return abs(b) > abs(a) ? b : a; }
/* a device's input for its player's pad; a handheld's two add up */
static void give(int d, PADStatus* to, const PADStatus* s) {
    if (!in_pair(d)) {
        *to = *s;
        return;
    }
    to->button |= s->button;
    to->stickX = stronger(to->stickX, s->stickX);
    to->stickY = stronger(to->stickY, s->stickY);
    to->substickX = stronger(to->substickX, s->substickX);
    to->substickY = stronger(to->substickY, s->substickY);
    if (s->triggerLeft > to->triggerLeft) to->triggerLeft = s->triggerLeft;
    if (s->triggerRight > to->triggerRight) to->triggerRight = s->triggerRight;
}
/* -input2..8 online: which player each script is; its first Start takes a place as a device's does */
static int s_script_port[NPORT] = {-1, -1, -1, -1, -1, -1, -1, -1};
static int s_script_port_used(int p) {
    int i;
    for (i = 1; i < NPORT; i++)
        if (s_script_port[i] == p) return 1;
    return 0;
}
static int script_port(int i, int start) {
    int p = s_script_port[i], n;
    if (i == 0) return net_first_slot();
    if (!net_on()) {
        s_script_port[i] = -1;
        return i;
    }
    if (p >= 0 && !net_remote(p)) return p;
    s_script_port[i] = -1;
    if (!start) return -1;
    if (net_first_slot() > 0) {
        for (n = 1; (p = net_seat(n)) >= 0; n++)
            if (!s_script_port_used(p)) return s_script_port[i] = p;
        return -1;
    }
    for (p = 1; p < NPORT; p++)
        if (!s_script_port_used(p) && !pc_port_active(p) && net_slot_free(p)) return s_script_port[i] = p;
    return -1;
}
static int claim_port(void) {
    int p;
    for (p = 0; p < NPORT; p++)
        if (s_wait[p] && port_device(p) < 0) return p;
    p = net_first_slot();   /* online: this PC's own place in the party */
    if (p > 0) {
        int n;
        if (port_device(p) < 0) return p;
        for (n = 1; (p = net_seat(n)) >= 0; n++)   /* a friend beside a guest */
            if (port_device(p) < 0 && !pc_port_active(p)) return p;
        return -1;
    }
    for (p = 0; p < NPORT; p++)
        if (port_device(p) < 0 && !pc_port_active(p) && net_slot_free(p)) return p;
    return -1;
}
int pc_pad_port_used(int port) { return port_device(port) >= 0 || s_script_port_used(port); }
static void release_port(int p, const char* why) {
    int d = port_device(p);
    if (d >= 0) host_log("input: %s freed (player %d %s)\n", dev_name(d), p + 1, why);
    if (port_pad(p) && !g_host.headless) gamepad_rumble(port_pad(p), 0);   /* nobody could stop it any more */
    for (d = 0; d < NDEV; d++)
        if (s_owner[d] == p) s_owner[d] = -1;
}

static int s_change_frame = -1;   /* the press that chose Change Input does not pick a device as well */
/* Change Input (pause menu, options.c): the player's device is freed; Start on any free device takes over, for the
   keyboard and mouse Enter or a left click */
void pc_pad_change_input(int port) {
    int d;
    if (port < 0 || port >= NPORT) return;
    s_change_frame = host_frame_number();
    for (d = 0; d < NDEV; d++)
        if (s_owner[d] == port) s_start_prev[d] = 1;
    release_port(port, "changes input");
    s_wait[port] = 1;
}
/* online: this PC's player takes the slot the host gave them, or goes back to the first (options.c) */
void pc_pad_move_port(int from, int to) {
    int d;
    for (d = 0; d < NDEV; d++)
        if (s_owner[d] == from) s_owner[d] = to;
    s_wait[to] = s_wait[from];
    s_wait[from] = 0;
    s_idle[from] = s_idle[to] = 0;
}
/* the first player waiting for a device, 1-8, or 0 (gamemain.c shows a notice) */
int pc_pad_waiting(void) {
    int p;
    for (p = 0; p < NPORT; p++)
        if (s_wait[p]) return p + 1;
    return 0;
}

/* the player with the keyboard and mouse, or -1 */
int pc_pad_keyboard_player(void) {
    if (g_host.headless && !g_host.devsim[0]) return net_first_slot();
    return s_owner[0];
}
/* a left click on "Press Enter" (attract.c): the keyboard and mouse join as Start would; its player, or -1 */
int pc_pad_claim_keyboard(void) {
    if (g_host.headless && !g_host.devsim[0]) return 0;
    if (s_owner[0] < 0) {
        int p = claim_port();
        if (p < 0) return -1;
        own(0, p);
        s_wait[p] = 0;
        s_idle[p] = 0;
        host_log("input: %s is now player %d (click)\n", dev_name(0), p + 1);
    }
    return s_owner[0];
}

/* a left click while a player waits for a device: the keyboard and mouse, as with Enter */
static int click_claims(void) {
    return pc_pad_waiting() && keys_live() && host_frame_number() > s_change_frame && !chat_typing() && !pc_text_active() &&
           pc_mouse()->lclick;
}

/* the wheel presses its bound actions: its player is in play and nothing else listens to it */
static int wheel_free(void) {
    int port = pc_pad_keyboard_player();
    return port >= 0 && pc_port_in_play(port) && !pc_menu_mouse_owned() && !pc_text_active() && !chat_typing();
}
/* the pad port a wheel notch is being pressed for now, or -1 (player.c: turning it opens the item bar) */
int pc_pad_wheel_port(void) { return s_wheel.vk ? pc_pad_keyboard_player() : -1; }

/* one player's pad; returns whether anything is connected for that player */
static double s_aim_switched = -1000;   /* host_seconds the aim mode was last switched (pc_pad_aim_notice) */
static int s_aimmode_down;
/* this keyboard-and-mouse player faces and attacks toward the mouse pointer this frame (controls.c pc_mouse_aim):
   in cursor aim always while the play pointer shows; in movement aim never (attacks go where the hero faces).
   Headless runs: cursor aim whenever a -mouse script is given. */
int pc_pad_mouse_aim(int chan) {
    if (chan < 0 || chan >= NPORT) return 0;
    if (!s_ctl.loaded) ctl_load();
    if (chat_typing()) return 0;   /* the mouse is the chat window's */
    if (pc_tryout()) return chan == 0 && s_ctl.cursor_aim && tryout_active() && pc_mouse_play_pointer();
    if (g_host.headless) return chan == 0 && g_host.mouse[0] != 0 && s_ctl.cursor_aim;
    return s_owner[0] == chan && !hand_padding() && s_ctl.cursor_aim && gfx_focused() && !pc_menu_mouse_owned() && pc_mouse_play_pointer();
}
/* the player on keyboard and mouse uses cursor aim: the pointer shows in play (menu_pc.c) */
int pc_pad_pointer_aims(void) {
    if (!s_ctl.loaded) ctl_load();
    return s_ctl.cursor_aim && pc_pad_keyboard_player() >= 0 && !hand_padding();
}
/* the aim mode was switched in the last 2 seconds: 1 cursor aim, 2 movement aim, 0 nothing to show */
int pc_pad_aim_notice(void) {
    if (host_seconds() - s_aim_switched > 2.0) return 0;
    return s_ctl.cursor_aim ? 1 : 2;
}
static int ini_writable(void) { return !g_host.headless || getenv("GDL_TEST_INI") != NULL; }   /* tests leave controls.ini alone */
/* the Controls page's line, and the aim-mode key: kept for the next start; the launcher has the same switch */
int pc_pad_cursor_aim(void) {
    if (!s_ctl.loaded) ctl_load();
    return s_ctl.cursor_aim;
}
void pc_pad_set_cursor_aim(int on) {
    char path[MAX_PATH];
    if (!s_ctl.loaded) ctl_load();
    s_ctl.cursor_aim = on != 0;
    host_log("aim mode: %s\n", s_ctl.cursor_aim ? "cursor" : "movement");
    if (ini_writable()) {
        host_exe_dir(path, sizeof path - 16);
        strcat(path, "controls.ini");
        WritePrivateProfileStringA("Keyboard", "CursorAim", s_ctl.cursor_aim ? "1" : "0", path);
    }
}
static void aim_mode_key(int down) {
    if (down && !s_aimmode_down && !pc_menu_mouse_owned()) {
        pc_pad_set_cursor_aim(!s_ctl.cursor_aim);
        s_aim_switched = host_seconds();
    }
    s_aimmode_down = down;
}

#define BINDS_OWN 1
#define BINDS_WHEEL 2
/* ---- each hero's own mapping (Settings > Controls in the pause menus, options.c): kept beside the hero's save file ---- */
typedef struct {
    int custom;                          /* 0: controls.ini's binds; BINDS_OWN, and BINDS_WHEEL once the wheel has had its default job */
    int keys[IN_ALL][KEYS_PER_INPUT];
    unsigned xbtn[IN_BUTTONS];
} HeroBinds;
typedef struct {
    char magic[4];                       /* "GDLB" */
    u32 version;                         /* 1 */
    u32 size;                            /* sizeof(HeroBinds): another layout is not read */
    HeroBinds b;
} HeroBindsFile;
typedef struct {                         /* ... from before the chat had a key */
    char magic[4];
    u32 version, size;
    int custom;
    int keys[IN_CHAT][KEYS_PER_INPUT];
    unsigned xbtn[IN_BUTTONS];
} HeroBindsOld;
static HeroBinds s_hb[NPORT];
int pc_hero_binds_read(int num, void* buf, int size);          /* card.c */
int pc_hero_binds_write(int num, const void* buf, int size);
static int (*port_keys(int port))[KEYS_PER_INPUT] {
    return port >= 0 && port < NPORT && s_hb[port].custom ? s_hb[port].keys : s_ctl.keys;
}
static const unsigned* port_xbtn(int port) {
    return port >= 0 && port < NPORT && s_hb[port].custom ? s_hb[port].xbtn : s_ctl.xbtn;
}
/* a hero was loaded on this player (player.c): its own mapping, if it has one */
void pc_pad_hero_binds_load(int port, int file) {
    static HeroBindsFile f;
    if (port < 0 || port >= NPORT) return;
    s_hb[port].custom = 0;
    if (file >= 0 && pc_hero_binds_read(file, &f, sizeof f) && !memcmp(f.magic, "GDLB", 4) && f.version == 1 &&
        f.size == sizeof(HeroBinds) && f.b.custom) {
        s_hb[port] = f.b;
        if (!(s_hb[port].custom & BINDS_WHEEL)) wheel_key_add(s_hb[port].keys);
        s_hb[port].custom |= BINDS_WHEEL;
        host_log("binds: player %d uses hero file %d's own mapping\n", port + 1, file);
    } else if (file >= 0) {
        static HeroBindsOld old;
        if (!pc_hero_binds_read(file, &old, sizeof old) || memcmp(old.magic, "GDLB", 4) || old.version != 1 ||
            old.size != sizeof old - 12 || !old.custom) return;
        if (!s_ctl.loaded) ctl_load();
        s_hb[port].custom = BINDS_OWN | BINDS_WHEEL;
        memcpy(s_hb[port].keys, old.keys, sizeof old.keys);
        memcpy(s_hb[port].keys[IN_CHAT], s_ctl.keys[IN_CHAT], sizeof s_ctl.keys[IN_CHAT]);
        chat_key_free(s_hb[port].keys);
        wheel_key_add(s_hb[port].keys);
        memcpy(s_hb[port].xbtn, old.xbtn, sizeof old.xbtn);
        host_log("binds: player %d uses hero file %d's own mapping, from before the chat\n", port + 1, file);
    }
}
/* a new hero: controls.ini's binds until it is changed */
void pc_pad_hero_binds_clear(int port) {
    if (port >= 0 && port < NPORT) s_hb[port].custom = 0;
}
void pc_pad_hero_binds_save(int port, int file) {
    static HeroBindsFile f;
    if (port < 0 || port >= NPORT || file < 0) return;
    memcpy(f.magic, "GDLB", 4);
    f.version = 1;
    f.size = sizeof(HeroBinds);
    f.b = s_hb[port];
    if (!pc_hero_binds_write(file, &f, sizeof f)) host_log("binds: can't save hero file %d's mapping\n", file);
}

static int is_mouse(int vk);
/* the online chat's key (chat.c): it works whoever plays with the keyboard, and in the waiting room */
static const int* chat_keys(void) {
    if (!s_ctl.loaded) ctl_load();
    return (pc_menu_mouse_owned() || s_owner[0] < 0 ? s_ctl.keys : port_keys(s_owner[0]))[IN_CHAT];
}
int pc_chat_key_down(void) {
    const int* keys = chat_keys();
    int k;
    if (!keys_live() || vk_down(VK_MENU)) return 0;   /* Alt+Tab */
    for (k = 0; k < KEYS_PER_INPUT; k++)
        if (keys[k] > 0 && keys[k] < KEY_CODES && vk_down(keys[k])) return 1;
    return 0;
}
/* it is a letter or another sign, so while a line is written it writes instead of closing the chat */
int pc_chat_key_types(void) {
    const int* keys = chat_keys();
    int k;
    for (k = 0; k < KEYS_PER_INPUT; k++)
        if (keys[k] > 0 && !is_mouse(keys[k]) && (MapVirtualKeyA(keys[k], 2 /* to a character */) & 0x7FFF) >= 32) return 1;
    return 0;
}
/* the keys that end the chat are still held */
int pc_chat_keys_held(void) {
    return pc_chat_key_down() || (keys_live() && (vk_down(VK_RETURN) || vk_down(VK_ESCAPE) || vk_down(VK_LBUTTON) || vk_down(VK_RBUTTON)));
}
void pc_vk_name(int vk, char* out, int n);
void pc_chat_key_name(char* out, int size) {
    const int* keys = chat_keys();
    int k;
    out[0] = 0;
    for (k = 0; k < KEYS_PER_INPUT && out[0] == 0; k++)
        if (keys[k] > 0) pc_vk_name(keys[k], out, size);
}

static int is_mouse(int vk) {
    return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2 || vk == WHEEL_UP ||
           vk == WHEEL_DOWN;
}
/* the key or mouse button to show for a face button (0 A, 1 B, 2 X, 3 Y): one that presses it on this screen, with the
   keyboard player's own mapping. The attack keys sit on the actions, so those are looked through as well */
int pc_prompt_vk(int which) {
    static const char spare[] = "JEKUOPGHBNMVZXY";
    static const int first[4] = {'J', 'E', 'L', 'I'};
    int port = s_owner[0] >= 0 ? s_owner[0] : 0, menu = pc_menu_mouse_owned(), sc = pc_pad_scheme(port), i, k, n;
    int (*keys)[KEYS_PER_INPUT];
    if (!s_ctl.loaded) ctl_load();
    if (which < 0 || which > IN_Y) return 0;
    if (menu && which == IN_A) return VK_RETURN;   /* these two always work in menus (input_key) */
    if (menu && which == IN_B) return VK_ESCAPE;
    if (sc < 0 || sc > 3) sc = 0;
    keys = port_keys(port);
    for (i = -1; i < 5; i++) {
        if (i >= 0 && s_action_bits[sc][i] != s_in_bits[which]) continue;
        for (k = 0; k < KEYS_PER_INPUT; k++) {
            int vk = keys[i < 0 ? which : IN_QUICK + i][k];
            if (vk > 0 && vk < 256 && !(menu && is_mouse(vk))) return vk;   /* in menus the mouse points instead; the wheel has no picture */
        }
    }
    for (n = -1; n < (int)sizeof spare - 1; n++) {   /* no key at all: lend it one that has no other job */
        int vk = n < 0 ? first[which] : spare[n], used = 0;
        for (i = 0; i < IN_ALL; i++)
            for (k = 0; k < KEYS_PER_INPUT; k++) used |= keys[i][k] == vk;
        for (i = 0; i < 4; i++) used |= i != which && lent(s_lent[i].key_frame) && s_lent[i].vk == vk;
        if (used) continue;
        s_lent[which].vk = vk;
        s_lent[which].key_frame = host_frame_number();
        return vk;
    }
    return 0;
}
/* the same for a player's controller (1-8; 0: player 1's): a GP_ mask */
unsigned pc_prompt_pad(int which, int player) {
    unsigned m;
    int i;
    if (!s_ctl.loaded) ctl_load();
    if (which < 0 || which > IN_Y) return 0;
    m = (pc_menu_mouse_owned() ? s_ctl.xbtn : port_xbtn(player > 0 ? player - 1 : 0))[which];
    if (m & s_face_bits[which]) return s_face_bits[which];
    for (i = 0; i < 4; i++)
        if (m & s_face_bits[i]) return s_face_bits[i];
    if (m) return m & (0u - m);
    s_lent[which].pad_frame = host_frame_number();
    return s_face_bits[which];
}

/* the Controls page's rows (the launcher's, in the same order): kind 0 the keyboard and mouse (by game action), kind 1 a controller (by button) */
static const struct { int in; const char* name; } s_rows_kb[] = {
    {IN_SUP, "Move Up"}, {IN_SDOWN, "Move Down"}, {IN_SLEFT, "Move Left"}, {IN_SRIGHT, "Move Right"},
    {IN_QUICK, "Attack"}, {IN_HEAVY, "Heavy Attack"}, {IN_MAGIC, "Magic"}, {IN_TURBO, "Turbo and Block"},
    {IN_CHARGE, "Charge"}, {IN_Z, "Team Combo"}, {IN_R, "Strafe"}, {IN_START, "Pause Menu"},
    {IN_DUP, "Open or Use Item"}, {IN_DDOWN, "Close Items"}, {IN_DLEFT, "Previous Item"}, {IN_DRIGHT, "Next Item"},
    {IN_AIMMODE, "Switch Aim Mode"}, {IN_CHAT, "Online Chat"}};
static const struct { int in; const char* name; } s_rows_pad[] = {
    {IN_A, "Attack"}, {IN_B, "Turbo and Block"}, {IN_X, "Magic"}, {IN_Y, "Heavy Attack"}, {IN_Z, "Team Combo"},
    {IN_L, "Charge"}, {IN_R, "Strafe"}, {IN_START, "Pause Menu"}, {IN_DUP, "Open or Use Item"}, {IN_DDOWN, "Close Items"},
    {IN_DLEFT, "Previous Item"}, {IN_DRIGHT, "Next Item"}};
#define ROWS_KB (int)(sizeof s_rows_kb / sizeof s_rows_kb[0])
#define ROWS_PAD (int)(sizeof s_rows_pad / sizeof s_rows_pad[0])
int pc_pad_bind_count(int kind) { return kind ? ROWS_PAD : ROWS_KB; }
const char* pc_pad_bind_name(int port, int kind, int row) {
    static const char* const actions[5] = {"Attack", "Heavy Attack", "Magic", "Turbo", "Charge"};
    int sc = pc_pad_scheme(port), i, in;
    if (row < 0 || row >= pc_pad_bind_count(kind)) return "";
    if (!kind) return s_rows_kb[row].name;
    in = s_rows_pad[row].in;
    if (sc < 1 || sc > 3 || in == IN_Z || in >= IN_START || (sc == 1 && in == IN_R)) return s_rows_pad[row].name;
    for (i = 0; i < 5; i++)   /* another control style has other jobs on these buttons */
        if (s_action_bits[sc][i] == s_in_bits[in]) return actions[i];
    return "Unused";
}
/* which kind of device this player plays with: 0 keyboard and mouse, 1 a controller, -1 none */
static int port_device(int p);
int pc_pad_bind_device(int port) {
    int d = port_device(port);
    if (g_host.headless && !g_host.devsim[0]) return port == 0 ? 0 : -1;
    return d < 0 ? -1 : d == 0 ? 0 : 1;
}
void pc_vk_name(int vk, char* out, int n) {
    UINT sc;
    LONG lp;
    switch (vk) {
    case VK_LBUTTON: snprintf(out, n, "Left Mouse"); return;
    case VK_RBUTTON: snprintf(out, n, "Right Mouse"); return;
    case VK_MBUTTON: snprintf(out, n, "Middle Mouse"); return;
    case VK_XBUTTON1: snprintf(out, n, "Mouse 4"); return;
    case VK_XBUTTON2: snprintf(out, n, "Mouse 5"); return;
    case WHEEL_UP: snprintf(out, n, "Scroll Up"); return;
    case WHEEL_DOWN: snprintf(out, n, "Scroll Down"); return;
    }
    sc = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    lp = (LONG)(sc << 16);
    if ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE || vk == VK_DIVIDE || vk == VK_NUMLOCK ||
        vk == VK_RCONTROL || vk == VK_RMENU)
        lp |= 1 << 24;
    if (!sc || !GetKeyNameTextA(lp, out, n)) snprintf(out, n, "Key %d", vk);
}
void pc_pad_bind_label(int port, int kind, int row, char* out, int n) {
    int k, len = 0;
    out[0] = 0;
    if (row < 0 || row >= pc_pad_bind_count(kind)) return;
    if (!kind) {
        int (*keys)[KEYS_PER_INPUT] = port_keys(port);
        for (k = 0; k < KEYS_PER_INPUT && len < n - 1; k++) {
            char name[48];
            int vk = keys[s_rows_kb[row].in][k];
            if (!vk) continue;
            pc_vk_name(vk, name, sizeof name);
            len += snprintf(out + len, n - len, "%s%s", len ? " or " : "", name);
        }
    } else {
        unsigned m = port_xbtn(port)[s_rows_pad[row].in];
        for (k = 0; k < (int)(sizeof s_xnames / sizeof s_xnames[0]) && len < n - 1; k++)
            if (m & s_xnames[k].mask) {
                const char* x = s_xnames[k].name;
                int dpad = (s_xnames[k].mask & (GP_DUP | GP_DDOWN | GP_DLEFT | GP_DRIGHT)) != 0;
                len += snprintf(out + len, n - len, "%s%s%s", len ? " or " : "", dpad ? "D Pad " : "", dpad ? x + 1 : x);
            }
    }
    if (!out[0]) snprintf(out, n, "None");
}
/* exitjump.c: what this player presses for Close Items, the first one when there are more */
void pc_pad_close_items_name(int port, char* out, int n) {
    int kind = pc_pad_bind_device(port) == 1, r;
    char* more;
    for (r = 0; r < pc_pad_bind_count(kind); r++)
        if ((kind ? s_rows_pad[r].in : s_rows_kb[r].in) == IN_DDOWN) break;
    pc_pad_bind_label(port, kind, r, out, n);
    more = strstr(out, " or ");
    if (more) *more = 0;
}
/* ---- changing binds (the Controls page, options.c). Whose: a hero's own (0-7, from the pause menus), or BINDS_ALL, controls.ini's,
 * which every hero without its own uses (from the title; the launcher's page changes the same file) ---- */
#define BINDS_ALL (-1)
#define PAD_SLOTS 2   /* controller buttons per row, as in the launcher */
static void binds_own(int port) {   /* the hero takes its own copy before the first change */
    if (port < 0 || s_hb[port].custom) return;
    memcpy(s_hb[port].keys, s_ctl.keys, sizeof s_ctl.keys);
    memcpy(s_hb[port].xbtn, s_ctl.xbtn, sizeof s_ctl.xbtn);
    s_hb[port].custom = BINDS_OWN | BINDS_WHEEL;
}
/* files from before the actions had rows bind the buttons A, Y, X, B and L themselves: their keys move into the action's
   row, the button's first, three at most (the launcher does the same when its page opens) */
void pc_pad_bind_prepare(int who) {
    static const int moved[5][2] = {{IN_A, IN_QUICK}, {IN_Y, IN_HEAVY}, {IN_X, IN_MAGIC}, {IN_B, IN_TURBO}, {IN_L, IN_CHARGE}};
    int (*keys)[KEYS_PER_INPUT];
    int i, k, m, n;
    if (!s_ctl.loaded) ctl_load();
    keys = port_keys(who);
    for (i = 0; i < 5; i++) {
        int *from = keys[moved[i][0]], *to = keys[moved[i][1]], both[2 * KEYS_PER_INPUT], out[KEYS_PER_INPUT] = {0};
        memcpy(both, from, KEYS_PER_INPUT * sizeof(int));
        memcpy(both + KEYS_PER_INPUT, to, KEYS_PER_INPUT * sizeof(int));
        for (k = n = 0; k < 2 * KEYS_PER_INPUT && n < KEYS_PER_INPUT; k++) {
            for (m = 0; m < n && out[m] != both[k]; m++) {}
            if (both[k] && m == n) out[n++] = both[k];
        }
        memcpy(to, out, sizeof out);
        memset(from, 0, KEYS_PER_INPUT * sizeof(int));
    }
}
static void binds_save(int kind) {   /* controls.ini, one kind of device, as the launcher writes it */
    char path[MAX_PATH], v[64];
    int i, k, n;
    host_exe_dir(path, sizeof path - 16);
    strcat(path, "controls.ini");
    for (i = 0; i < (kind ? IN_BUTTONS : IN_ALL); i++) {
        v[0] = 0;
        n = 0;
        if (kind) {
            for (k = 0; k < (int)(sizeof s_xnames / sizeof s_xnames[0]); k++)
                if (s_ctl.xbtn[i] & s_xnames[k].mask && n < (int)sizeof v - 8) n += snprintf(v + n, sizeof v - n, "%s%s", n ? "," : "", s_xnames[k].name);
        } else {
            for (k = 0; k < KEYS_PER_INPUT; k++)
                if (s_ctl.keys[i][k]) n += snprintf(v + n, sizeof v - n, "%s%d", n ? "," : "", s_ctl.keys[i][k]);
        }
        if (ini_writable()) WritePrivateProfileStringA(kind ? "Controller" : "Keyboard", s_in_names[i], v, path);
    }
    if (!kind && ini_writable()) WritePrivateProfileStringA("Keyboard", "Wheel", "1", path);   /* the wheel is set as the rows say */
    host_log("binds: controls.ini's %s changed\n", kind ? "controller" : "keyboard");
}
/* one kind of device back: a hero's to controls.ini's, controls.ini's to the defaults */
void pc_pad_bind_reset(int who, int kind) {
    if (who >= NPORT) return;
    if (who >= 0) {
        if (!s_hb[who].custom) return;
        if (kind) memcpy(s_hb[who].xbtn, s_ctl.xbtn, sizeof s_ctl.xbtn);
        else memcpy(s_hb[who].keys, s_ctl.keys, sizeof s_ctl.keys);
        if (!memcmp(s_hb[who].xbtn, s_ctl.xbtn, sizeof s_ctl.xbtn) && !memcmp(s_hb[who].keys, s_ctl.keys, sizeof s_ctl.keys))
            s_hb[who].custom = 0;
        return;
    }
    if (kind) memcpy(s_ctl.xbtn, s_def_xbtn, sizeof s_def_xbtn);
    else memcpy(s_ctl.keys, s_def_keys, sizeof s_def_keys);
    binds_save(kind);
}

int pc_pad_bind_slots(int kind) { return kind ? PAD_SLOTS : KEYS_PER_INPUT; }
static unsigned slot_button(unsigned m, int slot) {   /* the slot-th button of a row, in the order they are listed */
    int k;
    for (k = 0; k < (int)(sizeof s_xnames / sizeof s_xnames[0]); k++)
        if ((m & s_xnames[k].mask) && slot-- == 0) return s_xnames[k].mask;
    return 0;
}
/* what one box of a row shows; "" when it is empty */
void pc_pad_bind_slot(int who, int kind, int row, int slot, char* out, int n) {
    out[0] = 0;
    if (row < 0 || row >= pc_pad_bind_count(kind) || slot < 0 || slot >= pc_pad_bind_slots(kind)) return;
    if (!kind) {
        int vk = port_keys(who)[s_rows_kb[row].in][slot];
        if (vk) pc_vk_name(vk, out, n);
    } else {
        static const struct { unsigned mask; const char* name; } shown[] = {
            {GP_DUP, "D Pad Up"}, {GP_DDOWN, "D Pad Down"}, {GP_DLEFT, "D Pad Left"}, {GP_DRIGHT, "D Pad Right"},
            {GP_LS, "Left Stick Click"}, {GP_RS, "Right Stick Click"}};
        unsigned b = slot_button(port_xbtn(who)[s_rows_pad[row].in], slot);
        int k;
        for (k = 0; k < (int)(sizeof s_xnames / sizeof s_xnames[0]); k++)
            if (b == s_xnames[k].mask) snprintf(out, n, "%s", s_xnames[k].name);
        for (k = 0; k < (int)(sizeof shown / sizeof shown[0]); k++)
            if (b == shown[k].mask) snprintf(out, n, "%s", shown[k].name);
    }
}

/* press-to-set: the next key (kind 0) or controller button (kind 1) goes into the row's box; Esc, or 6 s, cancels, Backspace
   empties the box. It need not be the device the player plays with. Until all is let go again the devices listened to, and the
   player's own, give the game nothing */
static struct {
    int active, port, who, kind, row, slot, phase;   /* phase 0: all let go first, 1: waiting for a press, 2: let go again */
    double t0, spun;                                 /* when it began; when the wheel last turned */
} s_cap;
void pc_pad_bind_capture(int port, int who, int kind, int row, int slot) {
    if (port < 0 || port >= NPORT || who >= NPORT || row < 0 || row >= pc_pad_bind_count(kind) || slot < 0 || slot >= pc_pad_bind_slots(kind)) return;
    s_cap.active = 1;
    s_cap.port = port;
    s_cap.who = who;
    s_cap.kind = kind;
    s_cap.row = row;
    s_cap.slot = slot;
    s_cap.phase = 0;
    s_cap.t0 = host_seconds();
}
int pc_pad_bind_capturing(int port) { return s_cap.active && s_cap.port == port; }
/* does it listen to this device: the keyboard; or the player's own controller, else the free ones, else any */
static int capture_device(int d) {
    int mine = port_device(s_cap.port), i, spare = 0;
    GamepadState g;
    if (s_cap.kind == 0 || d == 0) return s_cap.kind == 0 && d == 0;
    if (mine >= 0 && in_pair(mine)) return d == s_hand.pad;
    if (mine > 0) return d == mine;
    for (i = 1; i < NDEV; i++) spare |= s_owner[i] < 0 && pad_state(i, &g);
    return !spare || s_owner[d] < 0;
}
static int any_key_down(int* vk_out) {
    int vk;
    for (vk = 1; vk < 255; vk++) {
        if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU) continue;   /* the left/right ones say which */
        if (vk_down(vk)) {
            if ((vk == VK_LBUTTON || vk == VK_RBUTTON) && GetSystemMetrics(SM_SWAPBUTTON))   /* as key() reads them */
                vk = vk == VK_LBUTTON ? VK_RBUTTON : VK_LBUTTON;
            if (vk_out) *vk_out = vk;
            return 1;
        }
    }
    return 0;
}
static int s_cap_moved, s_cap_set;   /* the bind just set: the row it was taken from, -1 none; 1 set, 2 emptied, 0 cancelled */
/* a button that had another job changes places with the one it replaces, so that nothing is left without one by accident */
static void capture_set(int vk, unsigned bit) {   /* both 0: the box is emptied */
    int i, k, n, who = s_cap.who;
    binds_own(who);
    s_cap_moved = -1;
    s_cap_set = vk || bit ? 1 : 2;
    if (s_cap.kind == 0) {
        int (*keys)[KEYS_PER_INPUT] = port_keys(who);
        int in = s_rows_kb[s_cap.row].in, was = keys[in][s_cap.slot];
        keys[in][s_cap.slot] = 0;
        for (i = 0; vk && i < IN_ALL; i++)   /* one job per key */
            for (k = 0; k < KEYS_PER_INPUT; k++)
                if (keys[i][k] == vk) {
                    keys[i][k] = i == in ? 0 : was;
                    was = 0;
                    for (n = 0; n < ROWS_KB && i != in; n++)
                        if (s_rows_kb[n].in == i) s_cap_moved = n;
                }
        keys[in][s_cap.slot] = vk;
        for (i = 0; i < IN_ALL; i++) {       /* no gaps, as in the file */
            for (k = n = 0; k < KEYS_PER_INPUT; k++)
                if (keys[i][k]) keys[i][n++] = keys[i][k];
            while (n < KEYS_PER_INPUT) keys[i][n++] = 0;
        }
        host_log("binds: %s %d %s = key %d\n", who < 0 ? "everyone, from player" : "player", s_cap.port + 1, s_rows_kb[s_cap.row].name, vk);
    } else {
        unsigned *xbtn = who < 0 ? s_ctl.xbtn : s_hb[who].xbtn, was;
        int in = s_rows_pad[s_cap.row].in;
        was = slot_button(xbtn[in], s_cap.slot);
        if (!(xbtn[in] & bit)) xbtn[in] &= ~was;   /* a button the row has already: nothing changes */
        if (!bit) xbtn[in] &= ~was;
        for (i = 0; i < IN_BUTTONS; i++) {
            if (i == in || !(xbtn[i] & bit)) continue;
            xbtn[i] = (xbtn[i] & ~bit) | was;
            was = 0;
            for (n = 0; n < ROWS_PAD; n++)
                if (s_rows_pad[n].in == i) s_cap_moved = n;
        }
        xbtn[in] |= bit;
        host_log("binds: %s %d %s = button %X\n", who < 0 ? "everyone, from player" : "player", s_cap.port + 1, s_rows_pad[s_cap.row].name, bit);
    }
    if (who < 0) binds_save(s_cap.kind);
}
/* what the last press did (the rows count as in pc_pad_bind_name) */
int pc_pad_bind_result(int* moved) {
    *moved = s_cap_moved;
    return s_cap_set;
}
void pc_pad_bind_cancel(int port) {   /* a click on Cancel: as Esc */
    if (pc_pad_bind_capturing(port)) s_cap_set = 0, s_cap.phase = 2;
}
void pc_pad_bind_clear(int port) {    /* ... on Remove: as Backspace */
    if (pc_pad_bind_capturing(port)) capture_set(0, 0), s_cap.phase = 2;
}

/* ---- what the bind screen shows (bindview.c) ---- */
/* one box: a controller's GP_ bit or a key code, 0 empty */
unsigned pc_pad_bind_id(int who, int kind, int row, int slot) {
    if (row < 0 || row >= pc_pad_bind_count(kind) || slot < 0 || slot >= pc_pad_bind_slots(kind)) return 0;
    if (!s_ctl.loaded) ctl_load();
    return kind ? slot_button(port_xbtn(who)[s_rows_pad[row].in], slot) : (unsigned)port_keys(who)[s_rows_kb[row].in][slot];
}
/* the button layouts there are to pick: 0 as on the GameCube (the default), 1 Thumbs on Sticks, where whatever is needed in a
   fight can be pressed without taking a thumb off a stick */
#define LAYOUTS 2
static const unsigned s_layouts[LAYOUTS][IN_BUTTONS] = {
    {GP_A, GP_B, GP_X, GP_Y, GP_RB | GP_BACK, GP_LT, GP_RT, GP_START, GP_DUP, GP_DDOWN, GP_DLEFT, GP_DRIGHT},
    {GP_A | GP_RT, GP_B | GP_LB, GP_X, GP_Y | GP_RB, GP_RS | GP_BACK, GP_LS, GP_LT, GP_START, GP_DUP, GP_DDOWN, GP_DLEFT, GP_DRIGHT}};
int pc_pad_layout(int who) {   /* -1: the player's own */
    int i;
    if (!s_ctl.loaded) ctl_load();
    for (i = 0; i < LAYOUTS; i++)
        if (!memcmp(port_xbtn(who), s_layouts[i], sizeof s_layouts[i])) return i;
    return -1;
}
void pc_pad_set_layout(int who, int layout) {
    if (who >= NPORT || layout < 0 || layout >= LAYOUTS) return;
    if (!s_ctl.loaded) ctl_load();
    binds_own(who);
    memcpy(who < 0 ? s_ctl.xbtn : s_hb[who].xbtn, s_layouts[layout], sizeof s_layouts[layout]);
    host_log("binds: layout %d for %d\n", layout, who + 1);
    if (who < 0) binds_save(1);
}
/* the devices this player's page listens to besides the keyboard: the player's own, else any controller there is */
static int try_device(int port, int d) {
    int mine = pc_tryout() ? 0 : port_pad(port);
    return mine > 0 ? d == mine : s_owner[d] < 0 || s_owner[d] == port;
}
unsigned pc_pad_try_buttons(int port, float axes[4]) {   /* what is held on it, whatever it is bound to; left x y, right x y, -1..1 */
    unsigned b = 0;
    int d;
    GamepadState g;
    axes[0] = axes[1] = axes[2] = axes[3] = 0;
    for (d = 1; d < NDEV; d++) {
        if (!try_device(port, d) || !pad_state(d, &g)) continue;
        b |= g.buttons;
        if (g.lt > 160) b |= GP_LT;
        if (g.rt > 160) b |= GP_RT;
        if (abs(g.lx) + abs(g.ly) > 9000) axes[0] = g.lx / 32767.0f, axes[1] = g.ly / 32767.0f;
        if (abs(g.rx) + abs(g.ry) > 9000) axes[2] = g.rx / 32767.0f, axes[3] = g.ry / 32767.0f;
    }
    return b;
}
unsigned pc_pad_menu_buttons(void) {   /* the buttons that move, select, go back or close in a menu */
    if (!s_ctl.loaded) ctl_load();
    return s_ctl.xbtn[IN_A] | s_ctl.xbtn[IN_B] | s_ctl.xbtn[IN_START] | s_ctl.xbtn[IN_DUP] | s_ctl.xbtn[IN_DDOWN] | s_ctl.xbtn[IN_DLEFT] |
           s_ctl.xbtn[IN_DRIGHT];
}
int pc_pad_try_key(int vk) {
    if (vk == WHEEL_UP || vk == WHEEL_DOWN) return s_wheel.turned != 0 && (s_wheel.turned > 0) == (vk == WHEEL_UP);
    return keys_live() && vk > 0 && vk_down(vk);
}
int pc_pad_family(int port) {   /* whose picture: 0 Steam Deck, 1 Xbox, 2 PlayStation, 3 Switch */
    int d = port_pad(port), i;
    GamepadState g;
    if (handheld() && (d == 0 || d == s_hand.pad)) return 0;
    for (i = 1; i < NDEV && d == 0; i++)
        if (pad_state(i, &g)) d = i;
    if (g_host.style > 0) return g_host.style - 1 == PAD_STYLE_PLAYSTATION ? 2 : g_host.style - 1 == PAD_STYLE_NINTENDO ? 3 : 1;
    if (d == 0) return handheld() ? 0 : 1;
    if (pad_state(d, &g)) s_dev_style[d] = g.style;
    return s_dev_style[d] == PAD_STYLE_PLAYSTATION ? 2 : s_dev_style[d] == PAD_STYLE_NINTENDO ? 3 : 1;
}
/* while the hero in the small window is played, the game and its menus hear nothing of this player; asked for every frame. After it
   ends what is still held counts only once it was let go */
static int s_try_port = -1, s_try_frame = -10;
void pc_pad_try_hold(int port) {
    s_try_port = port;
    s_try_frame = host_frame_number();
}
static int try_holds(int port, int d) {
    int k;
    unsigned b;
    float axes[4];
    if (s_try_port < 0 || port != s_try_port) return 0;
    if (host_frame_number() - s_try_frame <= 2) return 1;
    b = pc_pad_try_buttons(port, axes);
    for (k = 1; k < 255 && !b; k++) b = d == 0 && pc_pad_try_key(k);
    if (b) return 1;
    s_try_port = -1;
    return 0;
}
static void capture_step(void) {   /* once per read of all devices */
    int vk = 0, d, down = keys_live() && any_key_down(&vk);
    if (s_wheel.turned) s_cap.spun = host_seconds();
    if (s_cap.kind == 0 && s_cap.phase == 1 && !down && s_wheel.turned) {
        down = 1;
        vk = s_wheel.turned > 0 ? WHEEL_UP : WHEEL_DOWN;
    }
    unsigned b = 0;
    GamepadState g;
    if (host_seconds() - s_cap.t0 > 6.0 && s_cap.phase < 2) {
        s_cap_set = 0;
        s_cap.active = 0;
        return;
    }
    for (d = 1; d < NDEV && s_cap.kind; d++) {
        if (!capture_device(d) || !pad_state(d, &g)) continue;
        b |= g.buttons;
        if (g.lt > 160) b |= GP_LT;
        if (g.rt > 160) b |= GP_RT;
    }
    if (s_cap.phase == 0) {
        if (!down && !b) s_cap.phase = 1;
    } else if (s_cap.phase == 1) {
        if (down && vk == VK_ESCAPE) {
            s_cap_set = 0;
            s_cap.phase = 2;   /* cancelled: nothing set */
        } else if (down && (vk == VK_BACK || vk == VK_DELETE)) {
            capture_set(0, 0);
            s_cap.phase = 2;
        } else if (s_cap.kind ? b != 0 : down) {
            capture_set(s_cap.kind ? 0 : vk, b & (0u - b));   /* the lowest button pressed */
            s_cap.phase = 2;
        }
    } else if (!down && !b && host_seconds() - s_cap.spun > 0.25) {   /* the rest of a spin must not move the menu */
        s_cap.active = 0;
    }
}

/* controller slot 1-8 into st; returns whether it is connected */
static int read_controller(int slot, int port, PADStatus* st) {
    GamepadState g;
    int sx, sy, i;
    unsigned b;
    const unsigned* xbtn = port_xbtn(port);
    if (!pad_state(slot, &g)) return 0;
    s_dev_style[slot] = g.style;
    b = g.buttons;
    if (g.lt > 160) b |= GP_LT;
    if (g.rt > 160) b |= GP_RT;
    if (port >= 0 && port < NPORT) {
        /* a hero's own mapping is for playing: in menus the buttons stay controls.ini's, so A still selects and B
           goes back; what is held as a menu opens or closes does nothing until let go */
        static int was_menu[NPORT];
        static unsigned held[NPORT];
        int menu = pc_menu_mouse_owned() != 0;
        if (!s_hb[port].custom) held[port] = 0;
        else if (menu != was_menu[port]) held[port] = b;
        was_menu[port] = menu;
        held[port] &= b;
        b &= ~held[port];
        if (menu) xbtn = s_ctl.xbtn;
    }
    for (i = 0; i < IN_BUTTONS; i++)
        if (b & (i <= IN_Y && !xbtn[i] && lent(s_lent[i].pad_frame) ? s_face_bits[i] : xbtn[i])) st->button |= s_in_bits[i];
    /* a trigger moved to another button sends no analog L/R any more */
    if (xbtn[IN_L] & GP_LT) st->triggerLeft = (u8)g.lt;
    if (xbtn[IN_R] & GP_RT) st->triggerRight = (u8)g.rt;
    if (xbtn[IN_L] & GP_RT) st->triggerLeft = (u8)g.rt;
    if (xbtn[IN_R] & GP_LT) st->triggerRight = (u8)g.lt;
    sx = axis(g.lx);
    sy = axis(g.ly);
    st->stickX = (s8)sx;
    st->stickY = (s8)sy;
    st->substickX = axis(g.rx);
    st->substickY = axis(g.ry);
    if (b || sx > 40 || sx < -40 || sy > 40 || sy < -40) {
        if (port == 0) s_style = g.style;
        if (s_owner[0] < 0 || in_pair(slot)) pc_mouse_note_controller();   /* nobody plays with the mouse: no pointer in play */
    }
    return 1;
}

/* the keyboard and mouse into st, with port's control style for the action keys; always connected */
static int read_keys(int port, PADStatus* st, int owned) {
    int sx = 0, sy = 0, i, keys_used = 0;
    if (!keys_live()) return 1;
    s_cur_keys = port_keys(port);
    for (i = 0; i < IN_BUTTONS; i++)
        if (input_key(i)) {
            st->button |= s_in_bits[i];
            keys_used = 1;
        }
    {
        int sc = pc_pad_scheme(port);
        if (sc < 0 || sc > 3) sc = 0;
        for (i = 0; i < 5; i++)
            if (input_key(IN_QUICK + i)) {
                st->button |= s_action_bits[sc][i];
                keys_used = 1;
            }
    }
    if (st->button & PAD_TRIGGER_L) st->triggerLeft = 0xFF;
    if (st->button & PAD_TRIGGER_R) st->triggerRight = 0xFF;
    if (owned) aim_mode_key(input_key(IN_AIMMODE));
    /* keys push the stick all the way (a run, not a walk); PADClamp limits it as the console does */
    if (input_key(IN_SUP)) sy = 127, keys_used = 1;
    if (input_key(IN_SDOWN)) sy = -127, keys_used = 1;
    if (input_key(IN_SLEFT)) sx = -127, keys_used = 1;
    if (input_key(IN_SRIGHT)) sx = 127, keys_used = 1;
    s_cur_keys = s_ctl.keys;
    st->stickX = (s8)sx;
    st->stickY = (s8)sy;
    if (keys_used) {
        pc_mouse_note_pad();
        if (port == 0) s_style = PAD_STYLE_KEYBOARD;
    }
    return 1;
}

/* headless -devsim "F:k,F:1,F:1-,F:2+": at frame F device k (keyboard) or 1-8 presses Start (2 frames), "-" is
   unplugged, "+" plugged in without a press; a device is there from its first mention */
static int sim_device(int d, int port, PADStatus* st) {
    const char* p = g_host.devsim;
    int now = host_frame_number(), conn = 0, f, n, dev;
    char c, op;
    while (*p) {
        n = 0;
        if (sscanf(p, "%d:%c%n", &f, &c, &n) < 2 || n == 0) break;
        p += n;
        op = (*p == '-' || *p == '+') ? *p++ : 0;
        dev = c == 'k' ? 0 : c - '0';
        if (dev == d && f <= now) {
            if (op == '-') {
                conn = 0;
            } else {
                conn = 1;
                if (!op && now - f < 2) st->button |= PAD_BUTTON_START;
                else st->button &= ~PAD_BUTTON_START;
            }
        }
        while (*p && *p != ',') p++;
        if (*p == ',') p++;
    }
    if (conn && d > 0) s_dev_style[d] = PAD_STYLE_XBOX + (d - 1) % 3;   /* Xbox, PlayStation, Nintendo, Xbox... */
    if (conn) {   /* -input plays on the keyboard, -input2 on controller 1, -input3 on 2 ... */
        const char* script = d == 0 ? g_host.input : d == 1 ? g_host.input2 : d < 8 ? g_host.input3[d - 2] : "";
        if (script[0]) {
            if (d == 0) s_script_aim = 0;
            st->button |= scripted_buttons(script, now, &st->stickX, &st->stickY);
            if (st->button & PAD_TRIGGER_L) st->triggerLeft = 0xFF;
            if (st->button & PAD_TRIGGER_R) st->triggerRight = 0xFF;
            if (d == 0 && s_owner[0] >= 0) aim_mode_key(s_script_aim);
        }
    }
    if (conn && d < 2 && g_host.keysim[0]) {   /* -keysim: through the real key and button mapping */
        if (d == 0) read_keys(port, st, s_owner[0] >= 0);
        else read_controller(d, port, st);
    }
    return conn;
}

static int read_device(int d, int port, PADStatus* st) {
    if (g_host.headless) return sim_device(d, port, st);
    if (d == 0) return read_keys(port, st, s_owner[0] >= 0);
    return read_controller(d, port, st);
}

/* The title's menu answers one player only. Whoever presses something on another device there takes that player over;
   the device that opened the menu can take it back the same way. */
static int title_takeover(int d) {
    int p, o, seat = -1;
    if (!pc_title_menu_open() || s_cap.active || pc_text_active() || chat_typing()) return -1;
    for (p = 0; p < NPORT; p++) {
        if (port_device(p) < 0 || !pc_port_active(p)) continue;
        if (seat >= 0) return -1;
        seat = p;
    }
    if (seat < 0) return -1;
    o = port_device(seat);
    release_port(seat, "hands over the title menu");
    own(d, seat);
    s_idle[seat] = 0;
    host_log("input: %s is now player %d (instead of %s)\n", dev_name(d), seat + 1, dev_name(o));
    return seat;
}

/* every device read once; each player's port gets its own device */
static u32 read_players(PADStatus* status) {
    u32 mask = 0;
    static double last;
    static int press_prev[NDEV];
    int d, p, guests = 1, orphan = -1, played = 0, used[NPORT] = {0};
    double step, now = host_seconds();
    step = now - last > 0.1 ? 0.1 : now - last;
    last = now;
    hand_step();
    wheel_step();
    if (s_cap.active) capture_step();
    if (s_click_held && !pc_mouse()->ldown) s_click_held = 0;
    for (p = 0; p < NPORT; p++)
        if (s_wait[p] || port_device(p) >= 0 || pc_port_active(p)) guests = 0;   /* somebody is here already */
    for (d = 0; d < NDEV; d++) {
        PADStatus s;
        int o = s_owner[d], conn, start, pressed;
        memset(&s, 0, sizeof s);
        conn = read_device(d, o >= 0 ? o : 0, &s);
        if (conn && ((s_cap.active && (o == s_cap.port || capture_device(d))) || (o >= 0 && try_holds(o, d)))) {   /* setting a bind, or trying them: these presses go there only */
            memset(&s, 0, sizeof s);
            s_start_prev[d] = press_prev[d] = 1;
            if (o >= 0) {
                give(d, &status[o], &s);
                mask |= PAD_CHAN0_BIT >> o;
            }
            continue;
        }
        /* in menus Enter is A (input_key), but on a free keyboard it still asks for a place */
        if (d == 0 && o < 0 && conn && keys_live() && !chat_typing() && !pc_text_active() && key(VK_RETURN)) s.button |= PAD_BUTTON_START;
        start = conn && (s.button & PAD_BUTTON_START) != 0;
        if (d == 0 && o < 0 && conn && click_claims() && (p = claim_port()) >= 0) {
            s_click_held = 1;
            own(0, o = p);
            s_wait[p] = 0;
            s_idle[p] = 0;
            s_wants[0] = 0;
            memset(&s, 0, sizeof s);
            host_log("input: %s is now player %d (click)\n", dev_name(0), p + 1);
        }
        if (conn && in_pair(d)) {
            hand_note(d, &s);
            start = start && (s.button & PAD_BUTTON_START) != 0;
        }
        pressed = conn && s.button != 0;
        if (o < 0 && pressed && !press_prev[d] && (p = title_takeover(d)) >= 0) {
            o = p;
            s_wants[d] = 0;
        }
        press_prev[d] = pressed;
        if (o >= 0 && pressed) used[o] = 1;
        if (!conn) {
            if (o >= 0) {
                s_owner[d] = -1;
                if (in_pair(d)) {   /* the handheld's keys stay, and its controller comes back to them (hand_step) */
                    s_hand.pad = s_hand.now = 0;
                    continue;
                }
                s_wait[o] = 1;
                if (s_cap.port == o) s_cap.active = 0;   /* was setting a bind: cancelled */
                if (pc_port_in_play(o)) s_inject[o] = 1;
                host_log("input: player %d lost %s: Start on any free device takes over\n", o + 1, dev_name(d));
            }
        } else if (o >= 0) {
            if (!start) s_swallow[d] = 0;
            if (s_swallow[d]) s.button &= ~PAD_BUTTON_START;
            give(d, &status[o], &s);
            mask |= PAD_CHAN0_BIT >> o;
        } else if ((start && !s_start_prev[d]) || s_wants[d] > host_frame_number()) {
            p = claim_port();
            if (p < 0 && net_first_slot() > 0 && s_wants[d] == 0) s_wants[d] = host_frame_number() + 120;   /* online: the host is being asked for a place */
            if (p >= 0) {
                if (s_wants[d] != 0) s.button |= PAD_BUTTON_START;
                s_wants[d] = 0;
                if (s_wait[p] && pc_port_in_play(p)) {
                    s_swallow[d] = 1;
                    s.button &= ~PAD_BUTTON_START;
                }
                own(d, p);
                s_wait[p] = 0;
                s_idle[p] = 0;
                used[p] = 1;
                give(d, &status[p], &s);
                mask |= PAD_CHAN0_BIT >> p;
                host_log("input: %s is now player %d\n", dev_name(d), p + 1);
            }
        } else if (guests) {   /* nobody plays yet (the movies, the title): any device skips and answers as before */
            status[0].button |= s.button & ~PAD_BUTTON_START;
            mask |= PAD_CHAN0_BIT;
        }
        if (s_wants[d] <= host_frame_number()) s_wants[d] = 0;
        s_start_prev[d] = start;
    }
    if (s_hand.pad && s_owner[0] <= 0) s_style = s_hand.now ? s_dev_style[s_hand.pad] : PAD_STYLE_KEYBOARD;
    for (p = 0; p < NPORT; p++) {
        if (s_wait[p]) {   /* still in the game: no device for now, but not unplugged either */
            if (!pc_port_active(p)) {
                pc_join_cancel(p);
                s_wait[p] = 0;
            } else {
                mask |= PAD_CHAN0_BIT >> p;
                if (s_inject[p]) status[p].button |= PAD_BUTTON_START;   /* pause */
                s_inject[p] = 0;
            }
        }
        if (port_device(p) >= 0 && !pc_port_active(p) && !pc_join_waiting(p)) {   /* the player left the game (or never joined) */
            /* never in the read that hands the game a press: the game would take the player in on that Start, with no
               device left to play it. A long frame (loading) counts as a short one. */
            if (used[p]) s_idle[p] = 0;
            else s_idle[p] += step;
            if (s_idle[p] > 1.5) {
                release_port(p, "is not in the game");
                s_hb[p].custom = 0;   /* the next hero brings its own mapping */
                s_idle[p] = 0;
            }
        } else {
            s_idle[p] = 0;
        }
        if (pc_port_active(p) && net_slot_free(p)) {
            if (port_device(p) >= 0 || s_wait[p]) played = 1;
            else if (orphan < 0) orphan = p;
        }
    }
    /* the game has players here but no device plays any of them: Start on any device takes over, or nothing would answer */
    if (played || orphan < 0) {
        s_orphan = 0;
    } else if ((s_orphan += step) > 0.5) {
        host_log("input: player %d has no device: Start on any free device takes over\n", orphan + 1);
        s_wait[orphan] = 1;
        s_orphan = 0;
    }
    for (p = 0; p < NPORT; p++) {
        if (!(mask & (PAD_CHAN0_BIT >> p))) continue;
        status[p].err = PAD_ERR_NONE;
        if (status[p].button & PAD_BUTTON_A) status[p].analogA = 0xFF;
        if (status[p].button & PAD_BUTTON_B) status[p].analogB = 0xFF;
    }
    return mask;
}

/* the launcher's small window (tryout.h): one hero, played with the keyboard, the mouse and every controller there is. Start does
   nothing: it is how the player lets go again there */
static u32 read_tryout(PADStatus* st) {
    static int plugged;
    unsigned held = 0;
    int d;
    if (!plugged) {
        plugged = 1;
        gamepad_init();
    }
    if (tryout_reload()) s_ctl.loaded = 0;
    if (!s_ctl.loaded) ctl_load();
    gamepad_update();
    wheel_step();
    st->err = PAD_ERR_NONE;
    read_keys(0, st, 1);
    for (d = 1; d < NDEV; d++) {
        PADStatus s;
        GamepadState g;
        if (!pad_state(d, &g)) continue;
        held |= g.buttons | (g.lt > 160 ? GP_LT : 0) | (g.rt > 160 ? GP_RT : 0);
        if (!tryout_active()) continue;
        memset(&s, 0, sizeof s);
        read_controller(d, 0, &s);
        if (s.button || s.stickX > 40 || s.stickX < -40 || s.stickY > 40 || s.stickY < -40) pc_mouse_note_controller();
        st->button |= s.button;
        st->stickX = stronger(st->stickX, s.stickX);
        st->stickY = stronger(st->stickY, s.stickY);
        st->substickX = stronger(st->substickX, s.substickX);
        st->substickY = stronger(st->substickY, s.substickY);
        if (s.triggerLeft > st->triggerLeft) st->triggerLeft = s.triggerLeft;
        if (s.triggerRight > st->triggerRight) st->triggerRight = s.triggerRight;
    }
    tryout_pad(held);
    st->button &= ~PAD_BUTTON_START;
    if (st->button & PAD_BUTTON_A) st->analogA = 0xFF;
    if (st->button & PAD_BUTTON_B) st->analogB = 0xFF;
    return PAD_CHAN0_BIT;
}

u32 PADRead(PADStatus* status) {
    int i;
    for (i = 0; i < NPORT; i++) {
        memset(&status[i], 0, sizeof status[i]);
        status[i].err = PAD_ERR_NO_CONTROLLER;
    }
    if (pc_tryout()) return read_tryout(&status[0]);
    if (g_host.headless && g_host.padtest) { /* the controller layer without a window: log what it sees */
        static unsigned last[NPORT];
        GamepadState g;
        if (!s_ctl.loaded) {
            gamepad_init();
            ctl_load();
        }
        gamepad_update();
        for (i = 0; i < NPORT; i++) {
            unsigned now = gamepad_get(i + 1, &g) ? (g.buttons | 0x80000000u) : 0;
            if (now != last[i])
                host_log("padtest: slot %d %s buttons %05X style %d lx %d ly %d\n", i + 1, now ? "on" : "off",
                         g.buttons, g.style, g.lx, g.ly);
            last[i] = now;
        }
    }
    if (g_host.input[0] && !g_host.devsim[0]) {
        u32 mask = 0;
        s_script_aim = 0;
        for (i = 0; i < NPORT; i++) {
            const char* script = i == 0 ? g_host.input : i == 1 ? g_host.input2 : g_host.input3[i - 2];
            u16 b;
            int port;
            if (!script[0]) continue;
            {
                static int wants[NPORT];   /* until which frame: the Start of a player whose place is asked for */
                s8 x = 0, y = 0;
                b = scripted_buttons(script, host_frame_number(), &x, &y);
                if (b & PAD_BUTTON_START) wants[i] = host_frame_number() + 60;
                port = script_port(i, host_frame_number() < wants[i]);
                if (port < 0) continue;
                if (host_frame_number() < wants[i] && !pc_port_active(port)) b |= host_frame_number() & 4 ? PAD_BUTTON_START : 0;
                else wants[i] = 0;
                status[port].stickX = x;
                status[port].stickY = y;
            }
            status[port].err = PAD_ERR_NONE;
            status[port].button = b;
            if (b & PAD_TRIGGER_L) status[port].triggerLeft = 0xFF;
            if (b & PAD_TRIGGER_R) status[port].triggerRight = 0xFF;
            mask |= PAD_CHAN0_BIT >> port;
        }
        aim_mode_key(s_script_aim);
        return mask;
    }
    if (!g_host.headless || g_host.devsim[0]) {
        if (!s_ctl.loaded) {
            if (!g_host.headless) gamepad_init();
            ctl_load();
        }
        if (!g_host.headless) gamepad_update();
        return read_players(status);
    }
    return 0;
}

/* ---- PADClamp: the Nintendo SDK's, so the sticks and triggers read as on the console ---- */
static void clamp_stick(s8* px, s8* py, int max, int xy, int min) {
    int x = *px, y = *py, sx = 1, sy = 1, d;
    if (x < 0) sx = -1, x = -x;
    if (y < 0) sy = -1, y = -y;
    x = x <= min ? 0 : x - min;
    y = y <= min ? 0 : y - min;
    if (x == 0 && y == 0) {
        *px = *py = 0;
        return;
    }
    if (xy * y <= xy * x) {
        d = xy * x + (max - xy) * y;
        if (xy * max < d) {
            x = xy * max * x / d;
            y = xy * max * y / d;
        }
    } else {
        d = xy * y + (max - xy) * x;
        if (xy * max < d) {
            x = xy * max * x / d;
            y = xy * max * y / d;
        }
    }
    *px = (s8)(sx * x);
    *py = (s8)(sy * y);
}
static void clamp_trigger(u8* t, int min, int max) {
    int v = *t;
    if (v <= min) v = 0;
    else {
        if (v > max) v = max;
        v -= min;
    }
    *t = (u8)v;
}
void PADClamp(PADStatus* status) {
    int i;
    for (i = 0; i < NPORT; i++) {
        PADStatus* s = &status[i];
        if (s->err != PAD_ERR_NONE) continue;
        clamp_stick(&s->stickX, &s->stickY, 72, 40, 15);
        clamp_stick(&s->substickX, &s->substickY, 59, 31, 15);
        clamp_trigger(&s->triggerLeft, 30, 180);
        clamp_trigger(&s->triggerRight, 30, 180);
    }
}

/* how hard the next rumble on a pad is: the game's vibe level (controls.c do_vibe -> scePadSetActDirect) */
static float s_rumble_level[NPORT] = {1, 1, 1, 1, 1, 1, 1, 1};
void pc_pad_rumble_level(int chan, float level) {
    if (chan >= 0 && chan < NPORT && level > 0) s_rumble_level[chan] = level;
}
void PADControlMotor(s32 chan, u32 command) {
    if (chan < 0 || chan >= NPORT || !s_ctl.loaded) return;
    {
        int d = port_pad(chan);   /* the player's own controller, if it plays with one */
        if (d >= 1) gamepad_rumble(d, command == PAD_MOTOR_RUMBLE ? s_rumble_level[chan] : 0);
    }
    if (g_host.menulog && command == PAD_MOTOR_RUMBLE) host_log("rumble: pad %d at %.1f\n", (int)chan, s_rumble_level[chan]);
}
void PADControlAllMotors(const u32* commandArray) {
    int i;
    for (i = 0; i < NPORT; i++) PADControlMotor(i, commandArray[i]);
}
