// BOLABERINTO para Game Boy Advance
// Port del juego de móvil: mismos niveles (misma semilla y mismo generador),
// modo bitmap 3 (240x160, 15 bits de color).
#include <stdint.h>
#include <string.h>
#include "font.h"
#ifndef NOLEVELS
#include "levels.h"   // niveles 1..200 x 5 tableros, precalculados con genLevel
#endif

typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;
typedef uint32_t u32; typedef int32_t s32; typedef uint64_t u64;

#define SW 240
#define SH 160

/* ======================= Plataforma ======================= */
#ifdef HOST
extern u16 VRAMBUF[SW * SH];
#define VRAM VRAMBUF
#define EWRAM_BSS
#define FAST
void plat_init(void);
void plat_vsync(void);
u16 plat_keys(void);
u8 sram_read(int i);
void sram_write(int i, u8 v);
void snd_note(int ch, int freq, int vol, int step);
void snd_init(void);
#else
#define REG_DISPCNT (*(volatile u16 *)0x04000000)
#define REG_VCOUNT (*(volatile u16 *)0x04000006)
#define REG_KEYINPUT (*(volatile u16 *)0x04000130)
#define REG_SOUNDCNT_L (*(volatile u16 *)0x04000080)
#define REG_SOUNDCNT_H (*(volatile u16 *)0x04000082)
#define REG_SOUNDCNT_X (*(volatile u16 *)0x04000084)
#define REG_SOUND1CNT_L (*(volatile u16 *)0x04000060)
#define REG_SOUND1CNT_H (*(volatile u16 *)0x04000062)
#define REG_SOUND1CNT_X (*(volatile u16 *)0x04000064)
#define REG_SOUND2CNT_L (*(volatile u16 *)0x04000068)
#define REG_SOUND2CNT_H (*(volatile u16 *)0x0400006C)
#define VRAM ((u16 *)0x06000000)
#define SRAM ((volatile u8 *)0x0E000000)
#define EWRAM_BSS __attribute__((section(".sbss")))
#define REG_WAITCNT (*(volatile u16 *)0x04000204)
// Código caliente en IWRAM y en modo ARM (mucho más rápido que Thumb desde la ROM)
#define FAST __attribute__((section(".iwram"), long_call, target("arm"), noinline))
// Firma para que los emuladores detecten el guardado en SRAM
__attribute__((used, aligned(4))) const char SAVE_TAG[] = "SRAM_V113";
static void plat_init(void) { REG_WAITCNT = 0x4317; REG_DISPCNT = 0x0403; }
static void plat_vsync(void) { while (REG_VCOUNT >= 160); while (REG_VCOUNT < 160); }
static u16 plat_keys(void) { return (~REG_KEYINPUT) & 0x3FF; }
static u8 sram_read(int i) { return SRAM[i]; }
static void sram_write(int i, u8 v) { SRAM[i] = v; }
static void snd_init(void) {
  REG_SOUNDCNT_X = 0x80;          // sonido encendido
  REG_SOUNDCNT_L = 0x3377;        // canales 1 y 2 a izquierda/derecha, volumen 7
  REG_SOUNDCNT_H = 2;             // volumen DMG al 100 %
  REG_SOUND1CNT_L = 0x0008;       // sin barrido
}
static void snd_note(int ch, int freq, int vol, int step) {
  int rate = 2048 - 131072 / freq; if (rate < 0) rate = 0; if (rate > 2047) rate = 2047;
  u16 env = (u16)((vol << 12) | (step << 8) | (2 << 6));   // duty 50 %, envolvente decreciente
  if (ch == 1) { REG_SOUND1CNT_H = env; REG_SOUND1CNT_X = (u16)(rate | 0x8000); }
  else { REG_SOUND2CNT_L = env; REG_SOUND2CNT_H = (u16)(rate | 0x8000); }
}
#endif

/* ======================= Teclas ======================= */
#define K_A 1
#define K_B 2
#define K_SELECT 4
#define K_START 8
#define K_RIGHT 16
#define K_LEFT 32
#define K_UP 64
#define K_DOWN 128
#define K_R 256
#define K_L 512
static u16 keysHeld, keysPrev, keysHit;
static int repTimer;
static void readKeys(void) {
  keysPrev = keysHeld; keysHeld = plat_keys();
  keysHit = keysHeld & ~keysPrev;
  u16 dirs = keysHeld & 0xF0;
  if (dirs && (keysHit & 0xF0)) repTimer = 14;
  else if (dirs) { if (--repTimer <= 0) { keysHit |= dirs; repTimer = 5; } }
}

/* ======================= Colores ======================= */
static inline u16 RGB(int r, int g, int b) { return (u16)((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)); }
static u16 hsl(double h, double s, double l) {
  s /= 100; l /= 100;
  double c = (1 - (2 * l - 1 < 0 ? -(2 * l - 1) : 2 * l - 1)) * s;
  double hp = h / 60.0; while (hp >= 6) hp -= 6;
  double hm = hp; while (hm >= 2) hm -= 2;
  double x = c * (1 - (hm - 1 < 0 ? -(hm - 1) : hm - 1));
  double r = 0, g = 0, b = 0;
  if (hp < 1) { r = c; g = x; } else if (hp < 2) { r = x; g = c; } else if (hp < 3) { g = c; b = x; }
  else if (hp < 4) { g = x; b = c; } else if (hp < 5) { r = x; b = c; } else { r = c; b = x; }
  double m = l - c / 2;
  return RGB((int)((r + m) * 255 + 0.5), (int)((g + m) * 255 + 0.5), (int)((b + m) * 255 + 0.5));
}
static u16 mix(u16 a, u16 b, int t256) { // t256 = peso de b (0..256)
  int ra = a & 31, ga = (a >> 5) & 31, ba = (a >> 10) & 31;
  int rb = b & 31, gb = (b >> 5) & 31, bb = (b >> 10) & 31;
  int r = ra + (((rb - ra) * t256) >> 8), g = ga + (((gb - ga) * t256) >> 8), bl = ba + (((bb - ba) * t256) >> 8);
  return (u16)(r | (g << 5) | (bl << 10));
}
#define C_WHITE 0x7FFF
#define C_INK RGB(43, 35, 64)
#define C_MUTED RGB(107, 99, 133)
#define C_ORANGE RGB(255, 138, 31)
#define C_GREEN RGB(47, 207, 127)
#define C_RED RGB(255, 77, 109)
#define C_YELLOW RGB(255, 194, 26)
#define C_LOCK RGB(227, 223, 236)

static const int HUES[10] = {200, 330, 140, 275, 25, 175, 300, 95, 230, 355};
static struct { u16 tileA, tileB, hiA, hiB, wall, rim, floor, center, lit, litCenter, litRim, page, page2, btn; } P;
static void setPalette(int lv) {
  int h = HUES[(lv - 1) % 10];
  P.tileA = hsl(h, 80, 66); P.tileB = hsl(h, 74, 60);
  u16 hi = hsl(h, 100, 92);
  P.hiA = mix(P.tileA, hi, 115); P.hiB = mix(P.tileB, hi, 115);
  P.wall = hsl(h, 55, 34); P.rim = hsl(h, 70, 86); P.floor = hsl(h, 60, 96); P.center = hsl(h, 45, 84);
  P.lit = RGB(255, 226, 74); P.litCenter = RGB(255, 191, 46); P.litRim = RGB(255, 246, 184);
  P.page = hsl(h, 90, 90); P.page2 = hsl((h + 35) % 360, 90, 80);
  P.btn = hsl(h, 74, 58);
}

/* ======================= Dibujo básico ======================= */
static inline void pset(int x, int y, u16 c) { if ((unsigned)x < SW && (unsigned)y < SH) VRAM[y * SW + x] = c; }
FAST static void fillRect(int x, int y, int w, int h, u16 c) {
  if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
  if (x + w > SW) w = SW - x; if (y + h > SH) h = SH - y;
  for (int j = 0; j < h; j++) { u16 *p = &VRAM[(y + j) * SW + x]; for (int i = 0; i < w; i++) p[i] = c; }
}
FAST static void roundRect(int x, int y, int w, int h, int r, u16 c) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
    int dx = 0, dy = 0;
    if (i < r) dx = r - i; else if (i >= w - r) dx = i - (w - r - 1);
    if (j < r) dy = r - j; else if (j >= h - r) dy = j - (h - r - 1);
    if (dx && dy && dx * dx + dy * dy > r * r) continue;
    pset(x + i, y + j, c);
  }
}
static void fillCircle(int cx, int cy, int r, u16 c) {
  for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r / 2) pset(cx + i, cy + j, c);
}
FAST static void bgGradient(int y0, int y1) {
  for (int y = y0; y < y1; y++) { u16 c = mix(P.page, P.page2, y * 256 / SH); u16 *p = &VRAM[y * SW]; for (int x = 0; x < SW; x++) p[x] = c; }
}
static int textW(const char *s, int sc) { return (int)strlen(s) * 6 * sc - sc; }
FAST static void drawText(int x, int y, const char *s, u16 c, int sc) {
  for (; *s; s++, x += 6 * sc) {
    int ch = (u8)*s; if (ch < 32 || ch > 127) ch = '?';
    const u8 *g = FONT[ch - 32];
    for (int r = 0; r < 7; r++) for (int b = 0; b < 5; b++) if (g[r] & (16 >> b)) {
      if (sc == 1) pset(x + b, y + r, c); else fillRect(x + b * sc, y + r * sc, sc, sc, c);
    }
  }
}
static void drawTextC(int cx, int y, const char *s, u16 c, int sc) { drawText(cx - textW(s, sc) / 2, y, s, c, sc); }
static void drawTextSh(int x, int y, const char *s, u16 c, u16 sh, int sc) { drawText(x + sc, y + sc, s, sh, sc); drawText(x, y, s, c, sc); }
static char *itoa10(int v, char *buf) { char t[12]; int n = 0; if (!v) t[n++] = '0'; while (v) { t[n++] = (char)('0' + v % 10); v /= 10; } for (int i = 0; i < n; i++) buf[i] = t[n - 1 - i]; buf[n] = 0; return buf; }
EWRAM_BSS static u8 starMask[2][23 * 23]; static int starR[2] = {-1, -1};
static void drawStar(int cx, int cy, int R, u16 c) { // estrella de 5 puntas; la máscara se calcula una vez por radio
  static const s8 SX[10] = {0, 22, 95, 36, 59, 0, -59, -36, -95, -22}, SY[10] = {-100, -31, -31, 12, 81, 38, 81, 12, -31, -31};
  int slot = R < 6 ? 0 : 1, D = 2 * R + 1;
  if (starR[slot] != R) {
    starR[slot] = R;
    for (int j = -R; j <= R; j++) for (int i = -R; i <= R; i++) {
      int px = i * 100 / R, py = j * 100 / R, inside = 0;
      for (int a = 0, b = 9; a < 10; b = a++) {   // regla par-impar
        int ya = SY[a], yb = SY[b], xa = SX[a], xb = SX[b];
        if (((ya > py) != (yb > py)) && (px < (xb - xa) * (py - ya) / (yb - ya) + xa)) inside = !inside;
      }
      starMask[slot][(j + R) * D + (i + R)] = (u8)inside;
    }
  }
  for (int j = 0; j < D; j++) for (int i = 0; i < D; i++) if (starMask[slot][j * D + i]) pset(cx - R + i, cy - R + j, c);
}

/* ======================= Sonido ======================= */
static int soundOn = 1;
static struct { int wait, freq, ch, vol, step; } sq[16]; static int sqN;
static void note(int delay, int freq, int ch, int vol, int step) { if (!soundOn || sqN >= 16) return; sq[sqN].wait = delay; sq[sqN].freq = freq; sq[sqN].ch = ch; sq[sqN].vol = vol; sq[sqN].step = step; sqN++; }
static void soundTick(void) {
  for (int i = 0; i < sqN;) { if (sq[i].wait-- <= 0) { snd_note(sq[i].ch, sq[i].freq, sq[i].vol, sq[i].step); sq[i] = sq[--sqN]; } else i++; }
}
static void sfxTick(void) { note(0, 700, 2, 9, 1); }
static void sfxClack(int k) { note(0, 320 + (k < 60 ? k : 60) * 9, 2, 5, 1); }
static void sfxReady(void) { note(0, 880, 1, 10, 2); note(5, 1320, 1, 10, 2); }
static void sfxWin(void) { note(0, 523, 1, 12, 3); note(6, 659, 1, 12, 3); note(12, 784, 1, 12, 3); note(18, 1047, 1, 13, 4); }
static void sfxFail(void) { note(0, 300, 1, 12, 2); note(8, 200, 1, 12, 2); note(16, 120, 1, 12, 4); }

/* ======================= Lógica (idéntica al móvil) ======================= */
static int N = 3;
static const s8 DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
#define OPP(d) (((d) + 2) & 3)
static const u8 BASE[3] = {5, 3, 15};
static inline u8 rotMask(u8 m, int r) { r &= 3; return (u8)(((m << r) | (m >> (4 - r))) & 15); }
typedef struct { u8 type, rot, start; } Tile;
typedef struct { u8 x, y, i, o; } Seg;
static Tile tiles[100];
EWRAM_BSS static Seg paths[3][100]; static int pathLen[3], nPaths, par;
static inline u8 maskOf(int k) { return rotMask(BASE[tiles[k].type], tiles[k].rot); }

static u32 rs;
FAST static u32 rnext(void) { rs += 0x6D2B79F5u; u32 t = (rs ^ (rs >> 15)) * (1u | rs); t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t; return t ^ (t >> 14); }
static double rnd(void) { return rnext() / 4294967296.0; }

EWRAM_BSS static Seg simSegs[400]; static int simLen; static u8 simOk; static Seg simFail; static u8 simOut, simLoop;
FAST static int simulate(void) {
  static u8 seen[400];
  memset(seen, 0, sizeof seen); simLen = 0; simOk = 0; simOut = 0; simLoop = 0;
  int x = 0, y = 0, i = 3;
  for (;;) {
    if (x < 0 || y < 0 || x >= N || y >= N) { simFail = (Seg){(u8)x, (u8)y, (u8)i, 0}; simOut = 1; return 0; }
    int k = y * N + x; u8 m = maskOf(k);
    if (!(m & (1 << i))) { simFail = (Seg){(u8)x, (u8)y, (u8)i, 0}; return 0; }
    int o = 0;
    if (tiles[k].type == 2) o = OPP(i); else for (int d = 0; d < 4; d++) if (d != i && (m & (1 << d))) { o = d; break; }
    int key = k * 4 + i;
    if (seen[key]) { simFail = (Seg){(u8)x, (u8)y, (u8)i, 0}; simLoop = 1; return 0; }
    seen[key] = 1;
    simSegs[simLen++] = (Seg){(u8)x, (u8)y, (u8)i, (u8)o};
    if (x == N - 1 && y == N - 1 && o == 1) { simOk = 1; return 1; }
    x += DX[o]; y += DY[o]; i = OPP(o);
  }
}

static u8 types[100], usedC[100], usedOrder[100], vis[100]; static int usedN;
static Seg cur[100]; static int curLen, steps;
FAST static int fits(int k, int i, int o) { int t = types[k]; if (t == 255) return 1; int r = (i == OPP(o)) ? 0 : 1; return t == r || (t == 2 && r == 0); }
FAST static int dfs(int x, int y, int i) {
  if (++steps > 30000) return 0;
  int k = y * N + x; vis[k] = 1;
  if (x == N - 1 && y == N - 1) {
    if (fits(k, i, 1)) { cur[curLen++] = (Seg){(u8)x, (u8)y, (u8)i, 1}; return 1; }
    vis[k] = 0; return 0;
  }
  u64 w[4]; int dd[4], cnt = 0;
  for (int d = 0; d < 4; d++) {
    if (d == i) continue;
    int nx = x + DX[d], ny = y + DY[d];
    if (nx < 0 || ny < 0 || nx >= N || ny >= N || vis[ny * N + nx]) continue;
    if (!fits(k, i, d)) continue;
    u64 ww = (u64)rnext() * ((d == 1 || d == 2) ? 3 : 2) * (usedC[ny * N + nx] ? 7 : 20);
    int p = cnt++;                              // inserción estable, orden descendente
    while (p > 0 && w[p - 1] < ww) { w[p] = w[p - 1]; dd[p] = dd[p - 1]; p--; }
    w[p] = ww; dd[p] = d;
  }
  for (int q = 0; q < cnt; q++) {
    int d = dd[q], nx = x + DX[d], ny = y + DY[d];
    cur[curLen++] = (Seg){(u8)x, (u8)y, (u8)i, (u8)d};
    if (dfs(nx, ny, OPP(d))) return 1;
    curLen--;
    if (steps > 30000) break;
  }
  vis[k] = 0; return 0;
}
FAST static int genPath(void) { memset(vis, 0, sizeof vis); curLen = 0; steps = 0; return dfs(0, 0, 3); }
static int rotsNeeded(int k, u8 target) {
  if (tiles[k].type == 2) return 0;
  for (int j = 0; j < 4; j++) if (rotMask(BASE[tiles[k].type], tiles[k].rot + j) == target) return j;
  return 99;
}
static int sizeFor(int lv) { int n = 3 + (lv - 1) / 5; return n > 10 ? 10 : n; }
FAST static void genLevel(int level, int variant) {
  N = sizeFor(level);
  double nn = N * N;
  double r22 = nn * 0.22; int minLen = 2 * N - 1, rr = (int)(r22 + 0.5); if (rr > minLen) minLen = rr;   // Math.round
  int maxLen = N <= 4 ? N * N : (int)(nn * 0.6);
  double freshMin = N <= 4 ? 0.01 : N <= 6 ? 0.25 : 0.35;
  double crossFill = N <= 4 ? 0 : N <= 6 ? 0.05 : 0.1;
  double crossPath = N <= 4 ? 0 : 0.08;
  // En 3x3 nunca caben dos caminos compatibles: los intentos 0..299 siempre se descartan,
  // así que se empieza directamente en el 300 (mismo resultado que el juego del móvil).
  for (int attempt = N == 3 ? 300 : 0; attempt < 400; attempt++) {
    rs = (u32)(level * 7919 + variant * 3301 + attempt * 104729 + 17);
    memset(types, 255, sizeof types); memset(usedC, 0, sizeof usedC); usedN = 0; nPaths = 0;
    for (int p = 0; p < 3; p++) {
      int found = 0;
      for (int tries = 0; tries < 25 && !found; tries++) {
        if (!genPath()) continue;
        if (curLen < minLen || curLen > maxLen) continue;
        if (p > 0) {
          int fresh = 0; for (int q = 0; q < curLen; q++) if (!usedC[cur[q].y * N + cur[q].x]) fresh++;
          double lim = curLen * freshMin; if (lim < 1) lim = 1;
          if (fresh < lim) continue;
        }
        found = 1;
      }
      if (!found) break;
      for (int q = 0; q < curLen; q++) {
        int k = cur[q].y * N + cur[q].x;
        if (types[k] == 255) types[k] = (cur[q].i == OPP(cur[q].o)) ? 0 : 1;
        if (!usedC[k]) { usedC[k] = 1; usedOrder[usedN++] = (u8)k; }
      }
      memcpy(paths[nPaths], cur, sizeof(Seg) * curLen); pathLen[nPaths] = curLen; nPaths++;
    }
    if (nPaths < 2 && attempt < 300) continue;
    if (!nPaths) continue;
    for (int q = 0; q < usedN; q++) { int k = usedOrder[q]; if (types[k] == 0 && rnd() < crossPath) types[k] = 2; }
    for (int k = 0; k < N * N; k++) if (types[k] == 255) { double r = rnd(); types[k] = r < crossFill ? 2 : r < crossFill + 0.46 ? 1 : 0; }
    for (int k = 0; k < N * N; k++) { u8 rot = (u8)(rnext() >> 30); tiles[k].type = types[k]; tiles[k].rot = rot; tiles[k].start = rot; }
    int guard = 0;
    while (simulate() && guard++ < 20) {
      Seg s = paths[0][(int)(((u64)rnext() * (u64)pathLen[0]) >> 32)];
      Tile *t = &tiles[s.y * N + s.x];
      if (t->type != 2) { t->rot = (t->rot + 1) & 3; t->start = t->rot; }
    }
    par = 1 << 30;
    for (int p = 0; p < nPaths; p++) {
      int sum = 0;
      for (int q = 0; q < pathLen[p]; q++) { Seg s = paths[p][q]; sum += rotsNeeded(s.y * N + s.x, (u8)((1 << s.i) | (1 << s.o))); }
      if (sum < par) par = sum;
    }
    return;
  }
}

// Carga un nivel: de la tabla precalculada si existe; si no, se genera (más lento)
static int loadLevelData(int lv, int var) {
#ifndef NOLEVELS
  if (lv >= 1 && lv <= LEVELS_MAX) {
    const u8 *d = LEVELDATA[lv - 1][var % LEVELS_VARIANTS];
    N = sizeFor(lv); par = d[0] | (d[1] << 8);
    for (int k = 0; k < N * N; k++) { tiles[k].type = d[2 + k] >> 2; tiles[k].rot = d[2 + k] & 3; tiles[k].start = tiles[k].rot; }
    return 1;
  }
#endif
  genLevel(lv, var);
  return 0;
}

/* ======================= Guardado (SRAM) ======================= */
static int level = 1, variant = 0, maxLevel = 1;
EWRAM_BSS static u8 stars[256];
static void saveAll(void) {
  sram_write(0, 'B'); sram_write(1, 'O'); sram_write(2, 'L'); sram_write(3, '1');
  sram_write(4, (u8)(level & 255)); sram_write(5, (u8)(level >> 8));
  sram_write(6, (u8)(maxLevel & 255)); sram_write(7, (u8)(maxLevel >> 8));
  sram_write(8, (u8)soundOn);
  for (int i = 0; i < 256; i++) sram_write(16 + i, stars[i]);
}
static void loadAll(void) {
  if (sram_read(0) != 'B' || sram_read(1) != 'O' || sram_read(2) != 'L' || sram_read(3) != '1') { memset(stars, 0, sizeof stars); saveAll(); return; }
  level = sram_read(4) | (sram_read(5) << 8); maxLevel = sram_read(6) | (sram_read(7) << 8); soundOn = sram_read(8) & 1;
  if (level < 1 || level > 999) level = 1; if (maxLevel < level) maxLevel = level;
  for (int i = 0; i < 256; i++) { stars[i] = sram_read(16 + i); if (stars[i] > 3) stars[i] = 0; }
}

/* ======================= Gráficos del tablero ======================= */
static int cell, ox, oy, ballR;
#define MAXC 40
EWRAM_BSS static u16 chCache[16][MAXC * MAXC];   // canales (0 = transparente)
EWRAM_BSS static u16 bgCache[2][MAXC * MAXC];    // fondo de casilla (cuadros A/B)
EWRAM_BSS static u16 ballImg[5][24 * 24];        // bola: 4 direcciones + triste
EWRAM_BSS static u16 under[24 * 24];             // lo que hay debajo de la bola
static int ballD;
static u8 lit[100];
static const u8 BANDS[4] = {52, 44, 34, 14};     // anchos de pared, borde, suelo y fondo (en % de la casilla)

// Banda del canal (−1 fuera, 0..3) en coordenadas de media celda (X,Y de 0 a 2s)
FAST static int bandStraight(int X, int s) { int a = X - s; if (a < 0) a = -a; int b = -1; for (int k = 0; k < 4; k++) if (100 * a < BANDS[k] * s) b = k; return b; }
FAST static int bandCurve(int X, int Y, int s) {
  int dx = X - 2 * s, dy = Y; u32 D = (u32)(dx * dx + dy * dy) * 10000u; int b = -1;
  for (int k = 0; k < 4; k++) { int lo = 100 * s - BANDS[k] * s, hi = 100 * s + BANDS[k] * s; if (lo < 0) lo = 0; if (D > (u32)(lo * lo) && D < (u32)(hi * hi)) b = k; }
  return b;
}
static u16 bandColor(int b, int litOn) {
  switch (b) { case 0: return P.wall; case 1: return litOn ? P.litRim : P.rim; case 2: return litOn ? P.lit : P.floor; default: return litOn ? P.litCenter : P.center; }
}
// Para el píxel destino (x,y) con rotación r, coordenadas en la pieza base
static void unrot(int x, int y, int r, int s, int *bx, int *by) {
  for (int q = 0; q < r; q++) { int nx = y, ny = s - 1 - x; x = nx; y = ny; }
  *bx = x; *by = y;
}
FAST static void buildCaches(void) {
  int s = cell;
  // índices: 0..3 recto (rot&1, lit), 4..11 curva (rot, lit), 12..15 cruce (ns, ew)
  for (int img = 0; img < 16; img++) {
    u16 *dst = chCache[img];
    for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) {
      int b = -1, litOn = 0; u16 col = 0;
      if (img < 4) {
        int r = img >> 1; litOn = img & 1; int bx, by; unrot(x, y, r, s, &bx, &by);
        b = bandStraight(2 * bx + 1, s);
      } else if (img < 12) {
        int r = (img - 4) >> 1; litOn = (img - 4) & 1; int bx, by; unrot(x, y, r, s, &bx, &by);
        b = bandCurve(2 * bx + 1, 2 * by + 1, s);
      } else {
        int ns = (img - 12) & 1, ew = ((img - 12) >> 1) & 1;
        int b1 = bandStraight(2 * x + 1, s), b2 = bandStraight(2 * y + 1, s);
        if (b1 > b2 || (b1 == b2 && ns)) { b = b1; litOn = ns; } else { b = b2; litOn = ew; }
      }
      if (b >= 0) col = (u16)(bandColor(b, litOn) | 0x8000);
      dst[y * s + x] = col;
    }
  }
  int inset = s * 35 / 1000; if (inset < 1) inset = 1;
  int rad = s / 5, w = s - 2 * inset;
  for (int v = 0; v < 2; v++) {
    u16 base = v ? P.tileB : P.tileA, hi = v ? P.hiB : P.hiA;
    for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) {
      int i = x - inset, j = y - inset; u16 c = C_WHITE;
      if (i >= 0 && j >= 0 && i < w && j < w) {
        int dx = 0, dy = 0;
        if (i < rad) dx = rad - i; else if (i >= w - rad) dx = i - (w - rad - 1);
        if (j < rad) dy = rad - j; else if (j >= w - rad) dy = j - (w - rad - 1);
        if (!(dx && dy && dx * dx + dy * dy > rad * rad)) {
          c = base;
          if (y * 100 >= s * 7 && y * 100 < s * 19 && x * 10 >= s && x * 10 < s * 9) c = hi;
        }
      }
      bgCache[v][y * s + x] = c;
    }
  }
}
// Bola naranja con ojos (dir 0..3 = E,S,O,N mirando; 4 = triste)
static u16 ballColor(int dist100) { // 0 = punto de luz, 100 = borde
  static const int st[4] = {0, 35, 85, 100};
  static const u8 cr[4][3] = {{255, 224, 168}, {255, 162, 51}, {255, 111, 0}, {209, 79, 0}};
  if (dist100 >= 100) return RGB(cr[3][0], cr[3][1], cr[3][2]);
  int k = 0; while (k < 2 && dist100 > st[k + 1]) k++;
  int t = (dist100 - st[k]) * 256 / (st[k + 1] - st[k]);
  return RGB(cr[k][0] + ((cr[k + 1][0] - cr[k][0]) * t >> 8), cr[k][1] + ((cr[k + 1][1] - cr[k][1]) * t >> 8), cr[k][2] + ((cr[k + 1][2] - cr[k][2]) * t >> 8));
}
static u32 isqrt(u32 v) { u32 r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
FAST static void renderBall(u16 *dst, int D, int r, int dir) {
  int c = D / 2;
  static const s8 LX[5] = {1, 0, -1, 0, 0}, LY[5] = {0, 1, 0, -1, 0};
  for (int y = 0; y < D; y++) for (int x = 0; x < D; x++) {
    int dx = x - c, dy = y - c; u16 col = 0;
    if (dx * dx + dy * dy <= r * r + r / 2) {
      int lx = dx * 100 + r * 40, ly = dy * 100 + r * 45;            // luz arriba a la izquierda
      int dist = (int)isqrt((u32)(lx * lx + ly * ly)) / (r ? r : 1);   // 0..~140
      col = ballColor(dist * 100 / 140);
      if (dx * dx + dy * dy > (r - 1) * (r - 1) && r > 4) col = RGB(190, 70, 0);   // contorno
      col |= 0x8000;
    }
    dst[y * D + x] = col;
  }
  if (r < 4) return;
  int look = r / 6 + 1;
  int ex = LX[dir] * look, ey = LY[dir] * look;
  for (int side = -1; side <= 1; side += 2) {
    int cx = c + side * (r * 32 / 100) + ex, cy = c - r * 12 / 100 + ey;
    int rx = r * 22 / 100; if (rx < 1) rx = 1; int ry = r * 26 / 100; if (ry < 2) ry = 2;
    for (int y = -ry; y <= ry; y++) for (int x = -rx; x <= rx; x++)
      if (x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry) { int px = cx + x, py = cy + y; if (px >= 0 && py >= 0 && px < D && py < D) dst[py * D + px] = C_WHITE | 0x8000; }
    if (dir == 4) { // ojos en X
      for (int q = -rx + 1; q <= rx - 1; q++) { int px = cx + q, p1 = cy + q, p2 = cy - q; if (px >= 0 && px < D) { if (p1 >= 0 && p1 < D) dst[p1 * D + px] = C_INK | 0x8000; if (p2 >= 0 && p2 < D) dst[p2 * D + px] = C_INK | 0x8000; } }
    } else {
      int pr = r * 11 / 100; if (pr < 1) pr = 1;
      int pcx = cx + LX[dir] * (rx > 1 ? rx / 2 : 0), pcy = cy + LY[dir] * (ry > 1 ? ry / 2 : 0);
      for (int y = -pr; y <= pr; y++) for (int x = -pr; x <= pr; x++) if (x * x + y * y <= pr * pr) { int px = pcx + x, py = pcy + y; if (px >= 0 && py >= 0 && px < D && py < D) dst[py * D + px] = C_INK | 0x8000; }
    }
  }
  // boca: sonrisa (o boca triste)
  int my = c + r * 30 / 100 + ey, mw = r * 26 / 100; if (mw < 2) mw = 2;
  for (int x = -mw; x <= mw; x++) {
    int bend = (mw * mw - x * x) / (2 * mw);
    int yy = dir == 4 ? my + mw / 2 - bend + 1 : my + bend - mw / 4;
    int px = c + x + ex; if (px >= 0 && px < D && yy >= 0 && yy < D) dst[yy * D + px] = RGB(122, 46, 0) | 0x8000;
  }
}
FAST static void blitImg(const u16 *img, int x, int y, int w, int h) {
  for (int j = 0; j < h; j++) { int py = y + j; if ((unsigned)py >= SH) continue;
    for (int i = 0; i < w; i++) { u16 c = img[j * w + i]; int px = x + i; if ((c & 0x8000) && (unsigned)px < SW) VRAM[py * SW + px] = c & 0x7FFF; } }
}

static void layoutBoard(void) {
  // casilla lo más grande posible sin que la meta choque con el panel lateral (x = 182)
  for (cell = MAXC; cell > 8; cell--) {
    if (cell * N > 152) continue;
    ballR = cell / 4; if (ballR < 5) ballR = 5; if (ballR > 11) ballR = 11;
    ox = 2 * ballR + 6; if (ox < 14) ox = 14;
    int gr = cell * 36 / 100; if (gr < 5) gr = 5;
    if (ox + N * cell + cell * 32 / 100 + gr <= 178) break;
  }
  ballD = 2 * ballR + 2;
  oy = (SH - N * cell) / 2;
  buildCaches();
  for (int d = 0; d < 5; d++) renderBall(ballImg[d], ballD, ballR, d);
}

/* ======================= Estado de juego ======================= */
enum { ST_MENU, ST_HELP, ST_LEVELS, ST_PLAY, ST_ROLL, ST_WIN };
static int state, menuSel, lvlSel, lvlScroll;
static int cx, cy, moves, solved, frame;
static int flashK = -1, flashT;

static void refreshLit(void) {
  u8 old[100]; memcpy(old, lit, sizeof old);
  memset(lit, 0, sizeof lit);
  simulate();
  for (int q = 0; q < simLen; q++) lit[simSegs[q].y * N + simSegs[q].x] |= (u8)((1 << simSegs[q].i) | (1 << simSegs[q].o));
  solved = simOk;
  (void)old;
}
static int tileImg(int k) {
  Tile *t = &tiles[k]; int l = lit[k] != 0;
  if (t->type == 0) return ((t->rot & 1) << 1) | l;
  if (t->type == 1) return 4 + ((t->rot & 3) << 1) + l;
  return 12 + ((lit[k] & 5) ? 1 : 0) + ((lit[k] & 10) ? 2 : 0);
}
FAST static void drawTile(int k) {
  int x = k % N, y = k / N, px = ox + x * cell, py = oy + y * cell;
  const u16 *bg = bgCache[(x + y) & 1], *ch = chCache[tileImg(k)];
  int red = (k == flashK && flashT > 0 && ((flashT >> 3) & 1));
  for (int j = 0; j < cell; j++) {
    u16 *row = &VRAM[(py + j) * SW + px];
    for (int i = 0; i < cell; i++) { u16 c = ch[j * cell + i]; c = (c & 0x8000) ? (c & 0x7FFF) : bg[j * cell + i]; if (red) c = mix(c, C_RED, 150); row[i] = c; }
  }
}
static void drawCursor(int on) {
  int k = cy * N + cx;
  if (!on) { drawTile(k); return; }
  int px = ox + cx * cell, py = oy + cy * cell;
  u16 c1 = ((frame >> 4) & 1) ? C_WHITE : C_YELLOW;
  for (int q = 0; q < 2; q++) {
    u16 c = q ? C_INK : c1;
    int x0 = px + q, y0 = py + q, w = cell - 2 * q;
    fillRect(x0, y0, w, 1, c); fillRect(x0, y0 + w - 1, w, 1, c); fillRect(x0, y0, 1, w, c); fillRect(x0 + w - 1, y0, 1, w, c);
  }
}
static void drawStub(int x0, int x1, int yc, int on) {   // tramo horizontal de canal fuera del tablero
  for (int j = 0; j < cell; j++) {
    int b = bandStraight(2 * j + 1, cell); if (b < 0) continue;
    u16 c = bandColor(b, on);
    for (int x = x0; x < x1; x++) pset(x, yc - cell / 2 + j, c);
  }
}
static int goalX(void) { return ox + N * cell + cell * 32 / 100; }
static int goalY(void) { return oy + (N - 1) * cell + cell / 2; }
static void drawGoal(void) {
  int gx = goalX(), gy = goalY(), r = cell * 36 / 100; if (r < 5) r = 5;
  drawStub(ox + N * cell, gx, gy, solved);
  fillCircle(gx, gy, r, solved ? C_GREEN : C_RED);
  fillCircle(gx, gy, r * 2 / 3, C_INK);
  int top = gy - r - cell / 2 - 4; if (top < 1) top = 1;
  fillRect(gx, top, 1, gy - r - top + 1, C_INK);
  for (int j = 0; j < 7; j++) { int w = 8 - (j > 3 ? j - 3 : 3 - j) * 2; fillRect(gx + 1, top + j, w, 1, solved ? C_GREEN : C_YELLOW); }
}
static void drawPanel(void) {
  char b[12];
  int x = 182, w = 54;
  roundRect(x, 6, w, 148, 7, C_WHITE);
  drawTextC(x + w / 2, 12, "NIVEL", C_MUTED, 1);
  drawTextC(x + w / 2, 22, itoa10(level, b), C_INK, 2);
  char sz[8]; itoa10(N, sz); int l = (int)strlen(sz); sz[l] = 'x'; itoa10(N, sz + l + 1);
  drawTextC(x + w / 2, 40, sz, C_ORANGE, 1);
  drawTextC(x + w / 2, 58, "GIROS", C_MUTED, 1);
  fillRect(x + 4, 68, w - 8, 14, C_WHITE);
  drawTextC(x + w / 2, 68, itoa10(moves, b), C_INK, 2);
  drawTextC(x + w / 2, 92, "OBJETIVO", C_MUTED, 1);
  drawTextC(x + w / 2, 102, itoa10(par, b), C_INK, 2);
  fillRect(x + 2, 124, w - 4, 26, C_WHITE);
  if (solved && state == ST_PLAY) { roundRect(x + 4, 124, w - 8, 26, 5, C_GREEN); drawTextC(x + w / 2, 128, "START", C_WHITE, 1); drawTextC(x + w / 2, 139, "RODAR!", C_WHITE, 1); }
  else { drawTextC(x + w / 2, 128, "SELECT", C_MUTED, 1); drawTextC(x + w / 2, 139, "MENU", C_MUTED, 1); }
}
/* ----- bola ----- */
static int bx = -1000, by = -1000, ballVisible;
FAST static void ballHide(void) {
  if (!ballVisible) return;
  for (int j = 0; j < ballD; j++) for (int i = 0; i < ballD; i++) { int px = bx + i, py = by + j; if ((unsigned)px < SW && (unsigned)py < SH) VRAM[py * SW + px] = under[j * ballD + i]; }
  ballVisible = 0;
}
FAST static void ballShow(int x, int y, int img) {
  ballHide();
  bx = x - ballD / 2; by = y - ballD / 2;
  for (int j = 0; j < ballD; j++) for (int i = 0; i < ballD; i++) { int px = bx + i, py = by + j; under[j * ballD + i] = ((unsigned)px < SW && (unsigned)py < SH) ? VRAM[py * SW + px] : 0; }
  blitImg(ballImg[img], bx, by, ballD, ballD);
  ballVisible = 1;
}
static int dockX(void) { return ox - ballR - 2; }   // la bola en reposo no pisa el tablero
static int dockY(void) { return oy + cell / 2; }

static void drawPlayScreen(void) {
  ballVisible = 0;
  bgGradient(0, SH);
  roundRect(ox - 4, oy - 2, N * cell + 8, N * cell + 8, 6, mix(P.page2, C_INK, 50));
  roundRect(ox - 4, oy - 4, N * cell + 8, N * cell + 8, 6, C_WHITE);
  drawStub(0, ox, dockY(), 1);
  for (int k = 0; k < N * N; k++) drawTile(k);
  drawGoal();
  drawPanel();
  if (state == ST_PLAY) drawCursor(1);
  ballShow(dockX(), dockY(), 0);
}

/* ----- recorrido de la bola ----- */
typedef struct { u8 kind; s16 x0, y0, x1, y1; Seg s; s32 len; } Piece;   // posiciones en 1/256 de casilla
EWRAM_BSS static Piece track[410]; static int trackN; static s32 trackTotal;
static s32 rollD, rollV; static int rollPhase, rollT, rollLast, rollOk, rollFail, rollDir;
EWRAM_BSS static s16 SIN[1024];
static void initSin(void) { // tabla de seno Q12 por aproximación de Bhaskara refinada (sin coma flotante en bucle)
  for (int i = 0; i < 1024; i++) {
    double a = i * 6.283185307179586 / 1024.0, x = a; while (x > 3.141592653589793) x -= 6.283185307179586;
    double t = x, s = x, x2 = x * x; for (int k = 1; k < 12; k++) { t *= -x2 / ((2 * k) * (2 * k + 1)); s += t; }
    SIN[i] = (s16)(s * 4096 + (s >= 0 ? 0.5 : -0.5));
  }
}
static void addLine(int x0, int y0, int x1, int y1) { Piece *p = &track[trackN++]; p->kind = 0; p->x0 = (s16)x0; p->y0 = (s16)y0; p->x1 = (s16)x1; p->y1 = (s16)y1; int l = (x1 - x0) + (y1 - y0); p->len = l < 0 ? -l : l; }
static void buildTrack(void) {
  simulate(); trackN = 0;
  addLine(-(ballR + 2) * 256 / cell, 128, 0, 128);
  for (int q = 0; q < simLen; q++) { Piece *p = &track[trackN++]; p->kind = 1; p->s = simSegs[q]; p->len = simSegs[q].i == OPP(simSegs[q].o) ? 256 : 201; }
  rollOk = simOk; rollFail = -1;
  if (simOk) addLine(N * 256, (N - 1) * 256 + 128, N * 256 + 82, (N - 1) * 256 + 128);
  else {
    static const s16 MX[4] = {128, 256, 128, 0}, MY[4] = {0, 128, 256, 128};
    int px = simFail.x * 256 + MX[simFail.i], py = simFail.y * 256 + MY[simFail.i];
    int d = OPP(simFail.i);
    addLine(px, py, px + DX[d] * 77, py + DY[d] * 77);
    if (!simOut) rollFail = simFail.y * N + simFail.x;
  }
  trackTotal = 0; for (int q = 0; q < trackN; q++) trackTotal += track[q].len;
}
static void segPoint(Seg s, int t256, int *x, int *y) { // en 1/256 de casilla
  static const s16 MX[4] = {128, 256, 128, 0}, MY[4] = {0, 128, 256, 128};
  if (s.i == OPP(s.o)) { *x = s.x * 256 + MX[s.i] + (MX[s.o] - MX[s.i]) * t256 / 256; *y = s.y * 256 + MY[s.i] + (MY[s.o] - MY[s.i]) * t256 / 256; return; }
  int ccx = (s.i == 1 || s.o == 1) ? 256 : 0, ccy = (s.i == 2 || s.o == 2) ? 256 : 0;
  // ángulo (índice 0..1023) del vector desde la esquina al punto medio de un lado
  int ax = MX[s.i] - ccx, ay = MY[s.i] - ccy, bxv = MX[s.o] - ccx, byv = MY[s.o] - ccy;
  int a0 = ax > 0 ? 0 : ay > 0 ? 256 : ax < 0 ? 512 : 768, a1 = bxv > 0 ? 0 : byv > 0 ? 256 : bxv < 0 ? 512 : 768;
  int d = a1 - a0; if (d > 512) d -= 1024; if (d < -512) d += 1024;
  int an = (a0 + d * t256 / 256) & 1023;
  *x = s.x * 256 + ccx + (128 * SIN[(an + 256) & 1023] >> 12);
  *y = s.y * 256 + ccy + (128 * SIN[an] >> 12);
}
static void trackPos(s32 d, int *x, int *y, int *pi) {
  int k = 0; s32 acc = 0;
  while (k < trackN - 1 && acc + track[k].len < d) { acc += track[k].len; k++; }
  Piece *p = &track[k]; s32 t = p->len ? (d - acc) * 256 / p->len : 0; if (t < 0) t = 0; if (t > 256) t = 256;
  if (p->kind == 0) { *x = p->x0 + (p->x1 - p->x0) * t / 256; *y = p->y0 + (p->y1 - p->y0) * t / 256; }
  else segPoint(p->s, t, x, y);
  *pi = k;
}
static void toScreen(int x256, int y256, int *sx, int *sy) { *sx = ox + x256 * cell / 256; *sy = oy + y256 * cell / 256; }

/* ======================= Pantallas ======================= */
static void drawButton(int y, const char *txt, int sel) {
  int w = 150, x = (SW - w) / 2;
  roundRect(x, y + 2, w, 18, 6, sel ? RGB(194, 84, 0) : mix(P.page2, C_INK, 60));
  roundRect(x, y, w, 18, 6, sel ? C_ORANGE : C_WHITE);
  drawTextC(SW / 2, y + 6, txt, sel ? C_WHITE : C_INK, 1);
}
EWRAM_BSS static u16 logoBuf[66 * 26]; static int logoLevel = -1;
static void drawMenuButtons(void) {
  char b[32], n[8]; strcpy(b, "CONTINUAR - NIVEL "); strcat(b, itoa10(level, n));
  drawButton(60, b, menuSel == 0);
  drawButton(84, "ELEGIR NIVEL", menuSel == 1);
  drawButton(108, "~COMO SE JUEGA?", menuSel == 2);
  drawButton(132, soundOn ? "SONIDO: SI" : "SONIDO: NO", menuSel == 3);
}
static void drawMenu(void) {
  setPalette(level);
  bgGradient(0, SH);
  int s = 22, lx = SW / 2 - 33, ly = 4;
  if (logoLevel != level) {   // logo: tres casillas con canal y la bola (se calcula una vez por color)
    EWRAM_BSS static u16 big[26 * 26];
    int saveCell = cell; cell = s; buildCaches();
    for (int y = 0; y < 26; y++) for (int x = 0; x < 66; x++) {
      int k = x / s, yy = y - 2; u16 c = 0;
      if (yy >= 0 && yy < s) { u16 ch = chCache[2 + (k < 2)][yy * s + (x % s)], bg = bgCache[k & 1][yy * s + (x % s)]; c = (ch & 0x8000) ? ch : (bg == C_WHITE ? 0 : (u16)(bg | 0x8000)); }
      logoBuf[y * 66 + x] = c;
    }
    renderBall(big, 26, 12, 0);
    for (int y = 0; y < 26; y++) for (int x = 0; x < 26; x++) if (big[y * 26 + x] & 0x8000) logoBuf[y * 66 + x + 20] = big[y * 26 + x];
    cell = saveCell; if (state == ST_PLAY || state == ST_ROLL) buildCaches();
    logoLevel = level;
  }
  blitImg(logoBuf, lx, ly, 66, 26);
  drawTextSh(SW / 2 - textW("BOLABERINTO", 2) / 2, 36, "BOLA", C_WHITE, C_INK, 2);
  drawTextSh(SW / 2 - textW("BOLABERINTO", 2) / 2 + 4 * 12, 36, "BERINTO", C_ORANGE, C_INK, 2);
  drawMenuButtons();
}
static void drawHelp(void) {
  bgGradient(0, SH);
  roundRect(10, 8, 220, 144, 10, C_WHITE);
  drawTextC(SW / 2, 16, "~COMO SE JUEGA?", C_INK, 1);
  drawTextC(SW / 2, 30, "LLEVA LA BOLA HASTA LA META", C_MUTED, 1);
  drawTextC(SW / 2, 40, "GIRANDO LAS CASILLAS.", C_MUTED, 1);
  static const char *L[6][2] = {{"CRUCETA", "MOVER"}, {"A", "GIRAR CASILLA"}, {"START", "RODAR LA BOLA"}, {"B", "REINICIAR TABLERO"}, {"R", "OTRO TABLERO"}, {"SELECT", "MENU"}};
  for (int i = 0; i < 6; i++) { drawText(24, 58 + i * 12, L[i][0], C_ORANGE, 1); drawText(76, 58 + i * 12, L[i][1], C_INK, 1); }
  drawTextC(SW / 2, 136, "PULSA A PARA VOLVER", C_GREEN, 1);
}
static int lvlTotal(void) { int t = maxLevel + 5 - ((maxLevel - 1) % 5); return t < 40 ? 40 : t; }
static void drawLevelButton(int lv) {
  int row = (lv - 1) / 5, c = (lv - 1) % 5, r = row - lvlScroll;
  if (r < 0 || r > 4) return;
  int y = 24 + r * 27, x = 42 + c * 39;
  for (int j = y - 2; j < y + 28; j++) { u16 g = mix(P.page, P.page2, j * 256 / SH); fillRect(x - 2, j, 39, 1, g); }
  if (lv > maxLevel) { roundRect(x, y, 35, 24, 6, C_LOCK); fillRect(x + 14, y + 11, 8, 7, RGB(179, 171, 198)); roundRect(x + 15, y + 6, 6, 7, 2, RGB(179, 171, 198)); fillRect(x + 17, y + 8, 2, 4, C_LOCK); return; }
  char b[8]; int h = HUES[(lv - 1) % 10];
  if (lv == lvlSel) roundRect(x - 2, y - 2, 39, 28, 7, C_INK);
  roundRect(x, y + 2, 35, 24, 6, hsl(h, 74, 42));
  roundRect(x, y, 35, 24, 6, hsl(h, 74, 58));
  itoa10(lv, b); drawTextSh(x + 18 - textW(b, lv < 100 ? 2 : 1) / 2, y + 3, b, C_WHITE, hsl(h, 74, 35), lv < 100 ? 2 : 1);
  int st = lv < 256 ? stars[lv] : 0;
  for (int q = 0; q < 3; q++) drawStar(x + 10 + q * 8, y + 20, 3, q < st ? C_YELLOW : hsl(h, 60, 75));
}
static void drawLevels(void) {
  bgGradient(0, SH);
  drawTextSh(SW / 2 - textW("ELEGIR NIVEL", 2) / 2, 5, "ELEGIR NIVEL", C_WHITE, C_INK, 2);
  int rows = lvlTotal() / 5;
  for (int r = 0; r < 5 && lvlScroll + r < rows; r++) {
    int row = lvlScroll + r, y = 24 + r * 27, first = row * 5 + 1;
    char sz[8]; int n = sizeFor(first); itoa10(n, sz); int l = (int)strlen(sz); sz[l] = 'x'; itoa10(n, sz + l + 1);
    drawText(6, y + 8, sz, C_INK, 1);
    for (int c = 0; c < 5; c++) drawLevelButton(first + c);
  }
  if (lvlScroll > 0) drawTextC(SW - 8, 26, "^", C_INK, 1);
  if (lvlScroll + 5 < rows) drawTextC(SW - 8, 150, "v", C_INK, 1);
}
static void drawWin(int st) {
  char b[40], n[8];
  roundRect(32, 30, 176, 104, 12, mix(P.page2, C_INK, 80));
  roundRect(30, 26, 176, 104, 12, C_WHITE);
  drawTextC(118, 34, "^CONSEGUIDO!", C_INK, 2);
  for (int q = 0; q < 3; q++) drawStar(118 - 26 + q * 26, 66, 11, q < st ? C_YELLOW : C_LOCK);
  strcpy(b, "NIVEL "); strcat(b, itoa10(level, n)); strcat(b, " EN "); strcat(b, itoa10(moves, n)); strcat(b, " GIROS");
  drawTextC(118, 84, b, C_MUTED, 1);
  strcpy(b, "OBJETIVO: "); strcat(b, itoa10(par, n)); drawTextC(118, 95, b, C_MUTED, 1);
  drawText(46, 113, "A: SIGUIENTE", C_GREEN, 1); drawText(130, 113, "B: REPETIR", C_ORANGE, 1);
}
static void showLoading(void) { roundRect(70, 66, 100, 28, 8, C_WHITE); drawTextC(SW / 2, 77, "CARGANDO...", C_INK, 1); }

static void startLevel(int lv) {
  int prevN = sizeFor(level);
  level = lv; setPalette(level);
#ifndef NOLEVELS
  if (level > LEVELS_MAX) { showLoading(); plat_vsync(); }
#endif
  loadLevelData(level, variant);
  layoutBoard();
  moves = 0; cx = cy = 0; flashK = -1; memset(lit, 0, sizeof lit); refreshLit();
  state = ST_PLAY; drawPlayScreen();
  (void)prevN;
  saveAll();
}
static int starsFor(int m, int p) { if (m <= p) return 3; if (m <= p + (p + 1) / 2 + 2) return 2; return 1; }   // Math.ceil(par*0.5)

/* ======================= Bucle principal ======================= */
static void updatePlay(void) {
  if (keysHit & K_SELECT) { state = ST_MENU; menuSel = 0; drawMenu(); return; }
  int nx = cx, ny = cy;
  if (keysHit & K_LEFT) nx--; if (keysHit & K_RIGHT) nx++; if (keysHit & K_UP) ny--; if (keysHit & K_DOWN) ny++;
  if (nx < 0) nx = 0; if (ny < 0) ny = 0; if (nx >= N) nx = N - 1; if (ny >= N) ny = N - 1;
  if (nx != cx || ny != cy) { drawCursor(0); cx = nx; cy = ny; drawCursor(1); }
  if (keysHit & K_A) {
    int k = cy * N + cx; tiles[k].rot = (tiles[k].rot + 1) & 3; moves++; sfxTick();
    u8 old[100]; memcpy(old, lit, sizeof old); int was = solved;
    refreshLit();
    for (int q = 0; q < N * N; q++) if (q == k || old[q] != lit[q]) drawTile(q);
    if (solved != was) { drawGoal(); if (solved) sfxReady(); }
    drawCursor(1); drawPanel();
  }
  if (keysHit & K_B) {
    for (int q = 0; q < N * N; q++) tiles[q].rot = tiles[q].start;
    moves = 0; refreshLit(); drawPlayScreen();
  }
  if (keysHit & K_R) { variant++; startLevel(level); return; }
  if (keysHit & K_START) {
    drawCursor(0); buildTrack();
    rollD = 0; rollV = 3495; rollPhase = 0; rollT = 0; rollLast = -1; rollDir = 0;
    state = ST_ROLL; drawPanel();
  }
  if ((frame & 15) == 0) drawCursor(1);
}
static void endRoll(void) {
  ballHide(); flashK = -1;
  state = ST_PLAY; drawPlayScreen();
}
static void updateRoll(void) {
  rollT++;
  if (rollPhase == 0) {
    rollV += 40; if (rollV > 12015) rollV = 12015;
    rollD += rollV >> 8; if (rollD > trackTotal) rollD = trackTotal;
    int x, y, k; trackPos(rollD, &x, &y, &k);
    if (k != rollLast) { rollLast = k; sfxClack(k); }
    int sx, sy; toScreen(x, y, &sx, &sy);
    if (sx > bx + ballD / 2) rollDir = 0; else if (sx < bx + ballD / 2) rollDir = 2; else if (sy > by + ballD / 2) rollDir = 1; else if (sy < by + ballD / 2) rollDir = 3;
    ballShow(sx, sy, rollDir);
    if (rollD >= trackTotal) {
      rollPhase = rollOk ? 1 : 2; rollT = 0;
      if (rollOk) sfxWin(); else { sfxFail(); flashK = rollFail; flashT = 64; ballShow(sx, sy, 4); }
    }
  } else if (rollPhase == 1) {
    if (rollT == 12) ballHide();
    if (rollT == 40) {
      int st = starsFor(moves, par);
      if (level < 256 && st > stars[level]) stars[level] = (u8)st;
      if (level + 1 > maxLevel) maxLevel = level + 1;
      saveAll();
      state = ST_WIN; drawWin(st);
    }
  } else {
    if (flashK >= 0 && flashT > 0) { flashT--; if ((flashT & 7) == 0) { ballHide(); drawTile(flashK); ballShow(bx + ballD / 2, by + ballD / 2, 4); } }
    if (rollT == 70) endRoll();
  }
}
static void updateWin(void) {
  if (keysHit & K_A) { variant = 0; startLevel(level + 1); }
  else if (keysHit & K_B) { for (int q = 0; q < N * N; q++) tiles[q].rot = tiles[q].start; moves = 0; refreshLit(); state = ST_PLAY; drawPlayScreen(); }
}
static void updateMenu(void) {
  int old = menuSel;
  if (keysHit & K_UP) menuSel = (menuSel + 3) % 4;
  if (keysHit & K_DOWN) menuSel = (menuSel + 1) % 4;
  if (keysHit & K_A) {
    if (menuSel == 0) { variant = 0; startLevel(level); return; }
    if (menuSel == 1) { lvlSel = level; lvlScroll = (lvlSel - 1) / 5 - 2; if (lvlScroll < 0) lvlScroll = 0; state = ST_LEVELS; drawLevels(); return; }
    if (menuSel == 2) { state = ST_HELP; drawHelp(); return; }
    if (menuSel == 3) { soundOn = !soundOn; saveAll(); sfxTick(); drawMenuButtons(); return; }
  }
  if (old != menuSel) { sfxTick(); drawMenuButtons(); }
}
static void updateLevels(void) {
  int old = lvlSel, rows = lvlTotal() / 5;
  if (keysHit & K_LEFT) lvlSel--; if (keysHit & K_RIGHT) lvlSel++;
  if (keysHit & K_UP) lvlSel -= 5; if (keysHit & K_DOWN) lvlSel += 5;
  if (lvlSel < 1) lvlSel = 1; if (lvlSel > maxLevel) lvlSel = maxLevel;
  if (keysHit & K_B) { state = ST_MENU; drawMenu(); return; }
  if (keysHit & K_A) { variant = 0; startLevel(lvlSel); return; }
  if (old != lvlSel) {
    int row = (lvlSel - 1) / 5, oldScroll = lvlScroll;
    if (row < lvlScroll) lvlScroll = row; if (row > lvlScroll + 4) lvlScroll = row - 4;
    if (lvlScroll > rows - 5) lvlScroll = rows - 5 < 0 ? 0 : rows - 5;
    sfxTick();
    if (lvlScroll != oldScroll) drawLevels(); else { drawLevelButton(old); drawLevelButton(lvlSel); }
  }
}

#ifndef NOMAIN
int main(void) {
  plat_init(); snd_init(); initSin();
  loadAll();
  setPalette(level);
  state = ST_MENU; drawMenu();
  for (;;) {
    plat_vsync(); frame++;
    readKeys(); soundTick();
    switch (state) {
      case ST_MENU: updateMenu(); break;
      case ST_HELP: if (keysHit & (K_A | K_B)) { state = ST_MENU; drawMenu(); } break;
      case ST_LEVELS: updateLevels(); break;
      case ST_PLAY: updatePlay(); break;
      case ST_ROLL: updateRoll(); break;
      case ST_WIN: updateWin(); break;
    }
  }
}
#endif
