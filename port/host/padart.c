/* The controllers and the keyboard of the bind screens (padart.h). Everything is made of rounded boxes, discs and lines whose distance
 * to a point is known, so the edges are smooth at any size. */
#include "padart.h"
#include <math.h>
#include <string.h>

enum { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, START = 0x10, BACK = 0x20, LS = 0x40, RS = 0x80, LB = 0x100, RB = 0x200,
       A = 0x1000, B = 0x2000, X = 0x4000, Y = 0x8000, LT = 0x10000, RT = 0x20000 };

const char* padart_family(int f) {
    static const char* const names[PADART_FAMILIES] = {"Steam Deck", "Xbox", "PlayStation", "Switch", "Keyboard"};
    return f >= 0 && f < PADART_FAMILIES ? names[f] : "";
}

/* ---- where the buttons are ---- */
typedef struct { PadPart* p; int n; } List;
static void add(List* l, unsigned id, float x, float y, float w, float h, float r) {
    PadPart* p = &l->p[l->n];
    if (l->n >= PADART_PARTS) return;
    l->n++;
    p->id = id; p->x = x; p->y = y; p->w = w; p->h = h; p->r = r;
}
static void round_at(List* l, unsigned id, float cx, float cy, float r) { add(l, id, cx - r, cy - r, 2 * r, 2 * r, r); }
static void cross(List* l, float cx, float cy) {
    add(l, UP, cx - 11, cy - 33, 22, 24, 4);
    add(l, DOWN, cx - 11, cy + 9, 22, 24, 4);
    add(l, LEFT, cx - 33, cy - 11, 24, 22, 4);
    add(l, RIGHT, cx + 9, cy - 11, 24, 22, 4);
}
static void face(List* l, float cx, float cy, float size, float apart) {
    round_at(l, Y, cx, cy - apart, size / 2);
    round_at(l, A, cx, cy + apart, size / 2);
    round_at(l, X, cx - apart, cy, size / 2);
    round_at(l, B, cx + apart, cy, size / 2);
}
typedef struct { unsigned id; float wide; } Key;
static void keys(List* l) {
    static const Key rows[5][15] = {
        {{27, 1}, {'1', 1}, {'2', 1}, {'3', 1}, {'4', 1}, {'5', 1}, {'6', 1}, {'7', 1}, {'8', 1}, {'9', 1}, {'0', 1}, {189, 1}, {187, 1}, {8, 2}},
        {{9, 1.5f}, {'Q', 1}, {'W', 1}, {'E', 1}, {'R', 1}, {'T', 1}, {'Y', 1}, {'U', 1}, {'I', 1}, {'O', 1}, {'P', 1}, {219, 1}, {221, 1}, {220, 1.5f}},
        {{20, 1.75f}, {'A', 1}, {'S', 1}, {'D', 1}, {'F', 1}, {'G', 1}, {'H', 1}, {'J', 1}, {'K', 1}, {'L', 1}, {186, 1}, {222, 1}, {13, 2.25f}},
        {{160, 2.25f}, {'Z', 1}, {'X', 1}, {'C', 1}, {'V', 1}, {'B', 1}, {'N', 1}, {'M', 1}, {188, 1}, {190, 1}, {191, 1}, {161, 2.75f}},
        {{162, 1.5f}, {91, 1.25f}, {164, 1.25f}, {32, 6.5f}, {165, 1.25f}, {93, 1.5f}, {163, 1.75f}}};
    int i, k;
    for (i = 0; i < 5; i++) {
        float x = 10;
        for (k = 0; k < 15 && rows[i][k].id; k++) {
            add(l, rows[i][k].id, x, 62 + i * 31.0f, rows[i][k].wide * 28 - 3, 28, 4);
            x += rows[i][k].wide * 28;
        }
    }
    add(l, 1, 462, 66, 34, 66, 14);
    add(l, 2, 518, 66, 34, 66, 14);
    add(l, 256, 498, 68, 18, 20, 5);
    add(l, 4, 498, 90, 18, 20, 5);
    add(l, 257, 498, 112, 18, 20, 5);
    add(l, 6, 455, 140, 12, 26, 4);
    add(l, 5, 455, 170, 12, 26, 4);
}
int padart_parts(int f, PadPart out[PADART_PARTS]) {
    List l = {out, 0};
    if (f == PADART_KEYS) {
        keys(&l);
    } else if (f == PADART_DECK) {
        add(&l, LT, 20, 0, 76, 21, 8);
        add(&l, LB, 12, 22, 96, 19, 6);
        add(&l, RT, 464, 0, 76, 21, 8);
        add(&l, RB, 452, 22, 96, 19, 6);
        cross(&l, 39, 100);
        round_at(&l, LS, 101, 104, 22);
        add(&l, BACK, 88, 56, 36, 16, 8);
        face(&l, 521, 100, 25, 23);
        round_at(&l, RS, 459, 104, 22);
        add(&l, START, 436, 56, 40, 16, 8);
    } else {
        add(&l, LT, 126, 4, 76, 26, 10);
        add(&l, LB, 112, 32, 104, 20, 8);
        add(&l, RT, 358, 4, 76, 26, 10);
        add(&l, RB, 344, 32, 104, 20, 8);
        if (f == PADART_PS) {
            cross(&l, 158, 114);
            round_at(&l, LS, 218, 176, 25);
            add(&l, BACK, 188, 64, 46, 16, 8);
            add(&l, START, 326, 64, 50, 16, 8);
        } else {
            round_at(&l, LS, 158, 114, 25);
            cross(&l, 218, 176);
            add(&l, BACK, 220, 90, 40, 18, 9);
            add(&l, START, 300, 90, 40, 18, 9);
        }
        face(&l, 402, 114, 30, 29);
        round_at(&l, RS, 342, 176, 25);
    }
    return l.n;
}
int padart_same_key(unsigned key, unsigned part) {
    return key == part || (key == 16 && (part == 160 || part == 161)) || (key == 17 && (part == 162 || part == 163)) ||
           (key == 18 && (part == 164 || part == 165));
}

/* ---- what is on them ---- */
int padart_round(int f, unsigned id) { return f != PADART_KEYS && (id & (A | B | X | Y)) != 0; }
int padart_sign(int f, unsigned id) {
    if (f == PADART_KEYS) return SIGN_NONE;
    if (f == PADART_PS && padart_round(f, id)) return id == A ? SIGN_CROSS : id == B ? SIGN_CIRCLE : id == X ? SIGN_SQUARE : SIGN_TRIANGLE;
    return id == UP ? SIGN_UP : id == DOWN ? SIGN_DOWN : id == LEFT ? SIGN_LEFT : id == RIGHT ? SIGN_RIGHT : SIGN_NONE;
}
const char* padart_label(int f, unsigned id) {
    static const struct { unsigned id; const char* name[4]; } pads[] = {   /* Deck, Xbox, PlayStation, Switch (named by place) */
        {A, {"A", "A", "", "B"}}, {B, {"B", "B", "", "A"}}, {X, {"X", "X", "", "Y"}}, {Y, {"Y", "Y", "", "X"}},
        {LB, {"L1", "LB", "L1", "L"}}, {RB, {"R1", "RB", "R1", "R"}}, {LT, {"L2", "LT", "L2", "ZL"}}, {RT, {"R2", "RT", "R2", "ZR"}},
        {BACK, {"View", "View", "Create", "Minus"}}, {START, {"Menu", "Menu", "Options", "Plus"}},
        {LS, {"L3", "LS", "L3", "LS"}}, {RS, {"R3", "RS", "R3", "RS"}}};
    static const struct { unsigned id; const char* name; } names[] = {
        {1, "Left"}, {2, "Right"}, {4, "Middle"}, {5, "Side 1"}, {6, "Side 2"}, {256, "Wheel Up"}, {257, "Wheel Down"},
        {8, "Back"}, {9, "Tab"}, {13, "Enter"}, {16, "Shift"}, {160, "Shift"}, {161, "Shift"}, {17, "Ctrl"}, {162, "Ctrl"}, {163, "Ctrl"},
        {18, "Alt"}, {164, "Alt"}, {165, "Alt"}, {20, "Caps"}, {27, "Esc"}, {32, "Space"}, {91, "Win"}, {93, "Menu"}, {186, ";"}, {187, "="},
        {188, ","}, {189, "-"}, {190, "."}, {191, "/"}, {219, "["}, {220, "\\"}, {221, "]"}, {222, "'"}};
    static const char chars[] = "0\0001\0002\0003\0004\0005\0006\0007\0008\0009\0A\0B\0C\0D\0E\0F\0G\0H\0I\0J\0K\0L\0M\0N\0O\0P\0Q\0R\0S\0T\0U\0V\0W\0X\0Y\0Z";
    int i;
    if (f != PADART_KEYS) {
        for (i = 0; i < (int)(sizeof pads / sizeof pads[0]); i++)
            if (pads[i].id == id) return pads[i].name[f < 0 || f > 3 ? 1 : f];
        return "";
    }
    if (id >= '0' && id <= '9') return chars + (id - '0') * 2;
    if (id >= 'A' && id <= 'Z') return chars + (id - 'A' + 10) * 2;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++)
        if (names[i].id == id) return names[i].name;
    return "";
}
void padart_colours(int f, unsigned id, unsigned* back, unsigned* ink) {
    int k = id == A ? 0 : id == B ? 1 : id == X ? 2 : 3;
    static const unsigned xbox[4][2] = {{0x1F7A35, 0xFFFFFF}, {0xB3261E, 0xFFFFFF}, {0x1F4FB5, 0xFFFFFF}, {0xE0B21C, 0x1B1506}};
    static const unsigned ps[4] = {0x9CC3FF, 0xFF9A94, 0xF3A8DC, 0x7FE3C2};
    *back = f == PADART_KEYS ? 0xD8D4CA : 0x3A3C46;
    *ink = f == PADART_KEYS ? 0x17151B : 0xFFFFFF;
    if (!padart_round(f, id)) return;
    if (f == PADART_XBOX) *back = xbox[k][0], *ink = xbox[k][1];
    if (f == PADART_PS) *ink = ps[k];
}

/* ---- drawing ---- */
typedef struct { int w, h; float k; float* c; unsigned char* out; } Canvas;   /* k: units per pixel */
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float len(float x, float y) { return (float)sqrt(x * x + y * y); }
static float box(float px, float py, float x, float y, float w, float h, float r) {   /* below 0: inside */
    float dx = (float)fabs(px - x - w / 2) - w / 2 + r, dy = (float)fabs(py - y - h / 2) - h / 2 + r;
    float in = dx > dy ? dx : dy;
    return len(dx > 0 ? dx : 0, dy > 0 ? dy : 0) + (in < 0 ? in : 0) - r;
}
static float capsule(float px, float py, float ax, float ay, float bx, float by, float ra, float rb) {   /* thick at a, thinner at b */
    float ex = bx - ax, ey = by - ay, t = clamp01(((px - ax) * ex + (py - ay) * ey) / (ex * ex + ey * ey));
    return len(px - ax - ex * t, py - ay - ey * t) - (ra + (rb - ra) * t);
}
static float join(float a, float b, float k) {   /* two shapes that flow into each other */
    float h = clamp01(0.5f + 0.5f * (b - a) / k);
    return b + (a - b) * h - k * h * (1 - h);
}
static void put(float c[4], unsigned rgb, float a) {
    float out = a + c[3] * (1 - a), s[3];
    int i;
    if (out <= 0) return;
    s[0] = (rgb >> 16 & 255) / 255.0f; s[1] = (rgb >> 8 & 255) / 255.0f; s[2] = (rgb & 255) / 255.0f;
    for (i = 0; i < 3; i++) c[i] = (s[i] * a + c[i] * c[3] * (1 - a)) / out;
    c[3] = out;
}
static unsigned shade(unsigned rgb, float by) {   /* above 0 lighter, below 0 darker */
    int i, v, r = 0;
    for (i = 16; i >= 0; i -= 8) {
        v = rgb >> i & 255;
        v = (int)(by > 0 ? v + (255 - v) * by : v * (1 + by));
        r |= v << i;
    }
    return (unsigned)r;
}
#define FILL(d) clamp01(0.5f - (d) / px)
#define LINE(d, t) clamp01(((t) - (float)fabs(d)) / px + 0.5f)

static float body(int f, float x, float y) {
    float l, r, d;
    if (f == PADART_DECK) return box(x, y, 1, 40, 558, 232, 30);
    if (f == PADART_KEYS) return box(x, y, 1, 53, 436, 170, 10);
    x = 280 - (float)fabs(x - 280);                       /* both halves are the same */
    d = box(x, y, 118, 52, 400, 146, 46);                 /* the middle, past the mirror line */
    if (f == PADART_PS) {
        l = capsule(x, y, 146, 130, 112, 246, 48, 30);
        r = len(x - 218, y - 176) - 38;
        return join(join(d, l, 26), r, 14);
    }
    l = capsule(x, y, 150, 122, 104, 240, 58, 34);
    return join(d, l, 26);
}

static void device_pixel(int f, const PadPart* p, int n, float x, float y, float px, float c[4]) {
    float d = body(f, x, y), up = clamp01(y / PADART_H);
    unsigned skin = f == PADART_PS ? 0x2A2C36 : f == PADART_SWITCH ? 0x26272D : 0x22232A;
    int i;
    /* triggers and bumpers are behind the body */
    for (i = 0; i < n && f != PADART_KEYS; i++) {
        float e;
        if (!(p[i].id & (LT | RT | LB | RB))) continue;
        e = box(x, y, p[i].x, p[i].y, p[i].w, p[i].h + 6, p[i].r);
        put(c, shade(0x3A3C46, 0.10f - 0.25f * clamp01((y - p[i].y) / p[i].h)), FILL(e));
        put(c, 0x6A6D7B, LINE(e + 1, 1) * 0.8f);
    }
    put(c, shade(skin, 0.09f - 0.22f * up), FILL(d));
    if (f == PADART_KEYS) {
        float m = box(x, y, 458, 60, 98, 164, 46);
        put(c, shade(skin, 0.09f - 0.22f * up), FILL(m));
        put(c, 0x5A5D6B, LINE(m + 1, 1));
    }
    put(c, 0xFFFFFF, 0.10f * clamp01(1 + d / 9) * FILL(d) * clamp01(1.2f - 2 * up));   /* light on the upper edge */
    put(c, 0x5A5D6B, LINE(d + 1, 1));
    if (f == PADART_DECK) {
        float s = box(x, y, 132, 52, 296, 208, 8), in = box(x, y, 140, 60, 280, 192, 3);
        put(c, 0x0B0B10, FILL(s));
        put(c, 0x3A3C46, LINE(s, 1));
        put(c, shade(0x2A2233, 0.10f - 0.4f * clamp01((y - 60) / 192)), FILL(in));
        for (i = 0; i < 2; i++) {   /* the trackpads */
            float t = box(x, y, i ? 444.0f : 44.0f, 158, 72, 72, 10);
            put(c, 0x2B2D36, FILL(t));
            put(c, 0x565966, LINE(t + 1, 1));
        }
    } else if (f == PADART_PS) {
        float t = box(x, y, 240, 62, 80, 50, 8);
        put(c, 0x343744, FILL(t));
        put(c, 0x565966, LINE(t + 1, 1));
        put(c, 0x4C8DFF, LINE(box(x, y, 237, 59, 86, 56, 10), 1) * 0.8f);
    } else if (f != PADART_KEYS) {
        put(c, 0x3A3C46, FILL(len(x - 280, y - 74) - 10));
        put(c, f == PADART_XBOX ? 0xE8E8F0 : 0xE0453A, FILL(len(x - 280, y - 74) - 6));
    }
    for (i = 0; i < n; i++) {
        const PadPart* q = &p[i];
        float e, t;
        unsigned back, ink;
        if (x < q->x - 6 || x > q->x + q->w + 6 || y < q->y - 6 || y > q->y + q->h + 6) continue;
        e = box(x, y, q->x, q->y, q->w, q->h, q->r);
        t = clamp01((y - q->y) / q->h);
        if (e > 6 || (f != PADART_KEYS && (q->id & (LT | RT | LB | RB)))) continue;
        padart_colours(f, q->id, &back, &ink);
        if (f == PADART_KEYS && (q->id < 8 || q->id > 255)) back = q->id == 1 || q->id == 2 ? 0x33353F : 0x565966;
        if (f != PADART_KEYS && (q->id & (LS | RS))) {   /* a stick: its ring, its cap */
            float o = len(x - q->x - q->r, y - q->y - q->r);
            put(c, 0x0E0E13, FILL(o - q->r - 3));
            put(c, 0x5A5D6B, LINE(o - q->r - 2, 1));
            put(c, shade(0x3A3C46, 0.14f - 0.3f * t), FILL(o - q->r + 3));
            put(c, shade(0x2A2B33, 0.05f), FILL(o - q->r + 9));
            continue;
        }
        put(c, 0x08080B, 0.55f * clamp01(1 - box(x, y - 2, q->x, q->y, q->w, q->h, q->r) / 3));   /* its shadow */
        put(c, shade(back, 0.10f - 0.24f * t), FILL(e));
        put(c, 0xFFFFFF, 0.16f * LINE(e + 1, 0.7f) * (1 - t));
    }
}

static void store(unsigned char* o, const float c[4]) {
    int i;
    for (i = 0; i < 4; i++) o[i] = (unsigned char)(clamp01(c[i]) * 255 + 0.5f);
}
void padart_draw(int f, int w, int h, unsigned char* rgba) {
    PadPart p[PADART_PARTS];
    int x, y, n = padart_parts(f, p);
    float px = (float)PADART_W / w;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            float c[4] = {0, 0, 0, 0};
            device_pixel(f, p, n, (x + 0.5f) * PADART_W / w, (y + 0.5f) * PADART_H / h, px, c);
            store(rgba + (y * w + x) * 4, c);
        }
}
static float edge(float x, float y, float ax, float ay, float bx, float by) {   /* the side of a line, below 0 inside */
    float ex = bx - ax, ey = by - ay;
    return ((x - ax) * ey - (y - ay) * ex) / len(ex, ey);
}
void padart_draw_sign(int s, int size, unsigned char* rgba) {
    int i, j;
    float px = 2.0f / size;
    for (j = 0; j < size; j++)
        for (i = 0; i < size; i++) {
            float x = (i + 0.5f) * 2 / size - 1, y = (j + 0.5f) * 2 / size - 1, c[4] = {1, 1, 1, 0}, d = 1, a, b, e, t = 0.12f;
            if (s == SIGN_CROSS) {
                a = capsule(x, y, -0.5f, -0.5f, 0.5f, 0.5f, t, t);
                b = capsule(x, y, -0.5f, 0.5f, 0.5f, -0.5f, t, t);
                d = a < b ? a : b;
            } else if (s == SIGN_CIRCLE) {
                d = (float)fabs(len(x, y) - 0.6f) - t;
            } else if (s == SIGN_SQUARE) {
                d = (float)fabs(box(x, y, -0.55f, -0.55f, 1.1f, 1.1f, 0.05f)) - t;
            } else if (s == SIGN_TRIANGLE) {
                a = capsule(x, y, 0, -0.66f, 0.64f, 0.46f, t, t);
                b = capsule(x, y, 0, -0.66f, -0.64f, 0.46f, t, t);
                e = capsule(x, y, -0.64f, 0.46f, 0.64f, 0.46f, t, t);
                d = a < b ? a : b;
                if (e < d) d = e;
            } else {   /* an arrow: a filled triangle, turned */
                float u = s == SIGN_UP || s == SIGN_DOWN ? x : y, v = s == SIGN_UP ? y : s == SIGN_DOWN ? -y : s == SIGN_LEFT ? x : -x;
                a = edge(u, v, 0.62f, 0.42f, 0, -0.52f);
                b = edge(-u, v, 0.62f, 0.42f, 0, -0.52f);
                d = v - 0.42f;
                a = -a; b = -b;
                if (a < 0 && b < 0 && d < 0) d = d > a ? (d > b ? d : b) : a > b ? a : b;
                else { if (a > d) d = a; if (b > d) d = b; }
            }
            c[3] = FILL(d);
            store(rgba + (j * size + i) * 4, c);
        }
}
void padart_draw_disc(int size, unsigned char* rgba) {
    int i, j;
    float px = 2.0f / size;
    for (j = 0; j < size; j++)
        for (i = 0; i < size; i++) {
            float x = (i + 0.5f) * 2 / size - 1, y = (j + 0.5f) * 2 / size - 1, c[4] = {1, 1, 1, 0};
            c[3] = FILL(len(x, y) - 0.98f);
            store(rgba + (j * size + i) * 4, c);
        }
}

/* ---- the room of the try-out window ---- */
static float noise(int x, int y) {   /* 0-1, the same for the same stone */
    unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
    n = (n ^ n >> 13) * 1274126177u;
    return (float)((n ^ n >> 16) & 1023) / 1023;
}
void padart_draw_room(int w, int h, float up, float back, float down, float tan_y, unsigned char* rgba) {
    const float wall = 9.0f, stone = 2.0f, sn = (float)sin(down), cs = (float)cos(down);
    int i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            float a = (1 - (j + 0.5f) * 2 / h) * tan_y, b = ((i + 0.5f) * 2 / w - 1) * tan_y * w / h, c[4] = {0, 0, 0, 1};
            float dy = a * cs - sn, dz = cs + a * sn, t, x, z, u, v, light, g, line, far;   /* the ray through this pixel, z away from the camera */
            int row, col, floor_here = dy < -1e-4f && (t = up / -dy, dz * t < back + wall);
            if (!floor_here) t = (back + wall) / dz;
            x = b * t;
            z = dz * t - back;
            u = x;
            v = floor_here ? z : up + dy * t;
            row = (int)floor(v / (floor_here ? stone : 1.4f));
            u += (row & 1) * stone / 2;
            col = (int)floor(u / stone);
            u -= col * stone;
            v -= row * (floor_here ? stone : 1.4f);
            g = u < stone - u ? u : stone - u;
            line = (floor_here ? stone : 1.4f) - v;
            if (v < line) line = v;
            if (line < g) g = line;
            far = floor_here ? len(x, z * 0.9f) : len(x, 6) + 3;
            light = clamp01(1.15f - far / 15);
            light *= light;
            put(c, floor_here ? 0x8A7762 : 0x6A5F70, 1);
            {
                float s = (0.80f + 0.20f * noise(col, row + (floor_here ? 0 : 50))) * (0.45f + 0.55f * clamp01(g / 0.12f)) * (0.12f + 0.80f * light);
                c[0] *= s; c[1] *= s; c[2] *= s;
            }
            store(rgba + (j * w + i) * 4, c);
        }
}
