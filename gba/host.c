// Arnés para probar el juego en el ordenador: simula VRAM, teclas y SRAM, y guarda capturas.
#define HOST
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
uint16_t VRAMBUF[240 * 160];
#include "main.c"

static u8 SRAMBUF[1024];
u8 sram_read(int i) { return SRAMBUF[i]; }
void sram_write(int i, u8 v) { SRAMBUF[i] = v; }
void snd_init(void) {}
void snd_note(int ch, int freq, int vol, int step) { (void)ch; (void)freq; (void)vol; (void)step; }
void plat_init(void) {}

#ifdef GENTEST
// Imprime los niveles para compararlos con el juego del móvil
int main(int argc, char **argv) {
  int a = argc > 1 ? atoi(argv[1]) : 1, b = argc > 2 ? atoi(argv[2]) : 60;
  for (int lv = a; lv <= b; lv++) {
    genLevel(lv, 0);
    printf("%d %d %d %d ", lv, N, par, nPaths);
    for (int k = 0; k < N * N; k++) printf("%d", tiles[k].type);
    printf(" ");
    for (int k = 0; k < N * N; k++) printf("%d", tiles[k].rot);
    printf("\n");
  }
  return 0;
}
#else
static u16 keyQ[20000]; static int qN, qPos;
static int frames;
static void dump(const char *name) {
  char fn[256]; snprintf(fn, sizeof fn, "out/%s.ppm", name);
  FILE *f = fopen(fn, "wb"); fprintf(f, "P6 240 160 255\n");
  for (int i = 0; i < 240 * 160; i++) { u16 c = VRAMBUF[i]; unsigned char px[3] = {(unsigned char)((c & 31) << 3), (unsigned char)(((c >> 5) & 31) << 3), (unsigned char)(((c >> 10) & 31) << 3)}; fwrite(px, 1, 3, f); }
  fclose(f);
}
static void press(u16 k) { keyQ[qN++] = k; keyQ[qN++] = 0; keyQ[qN++] = 0; }
static void wait(int n) { while (n--) keyQ[qN++] = 0; }
// Plan para resolver el nivel actual siguiendo el camino 0
static void planSolve(void) {
  { Tile save[100]; memcpy(save, tiles, sizeof save); genLevel(level, variant % 5); memcpy(tiles, save, sizeof save); }
  int px = cx, py = cy;
  for (int q = 0; q < pathLen[0]; q++) {
    Seg s = paths[0][q]; int k = s.y * N + s.x;
    int need = rotsNeeded(k, (u8)((1 << s.i) | (1 << s.o)));
    if (!need) continue;
    while (px < s.x) { press(K_RIGHT); px++; } while (px > s.x) { press(K_LEFT); px--; }
    while (py < s.y) { press(K_DOWN); py++; } while (py > s.y) { press(K_UP); py--; }
    for (int j = 0; j < need; j++) press(K_A);
  }
}
static int step;
static void script(void) {
  // Ejecuta acciones cuando la cola de teclas se vacía
  if (qPos < qN) return;
  qPos = qN = 0;
  switch (step++) {
    case 0: wait(5); break;
    case 1: dump("01_menu"); press(K_A); wait(10); break;
    case 2: dump("02_nivel1"); planSolve(); wait(5); break;
    case 3: dump("03_resuelto"); press(K_START); wait(25); break;
    case 4: dump("04_rodando"); wait(200); break;
    case 5: dump("05_victoria"); printf("tras victoria: estado=%d nivel=%d max=%d estrellas=%d\n", state, level, maxLevel, stars[1]); press(K_A); wait(10); break;
    case 6: dump("06_nivel2"); press(K_START); wait(20); break;
    case 7: dump("07_caida"); wait(90); break;
    case 8: dump("08_tras_caida"); press(K_SELECT); wait(5); break;
    case 9: dump("09_menu2"); press(K_DOWN); press(K_A); wait(5); break;
    case 10: dump("10_niveles"); press(K_B); press(K_DOWN); press(K_DOWN); press(K_A); wait(5); break;
    case 11: dump("11_sonido_no"); press(K_A); press(K_UP); press(K_A); wait(3); break;
    case 12: dump("12_ayuda"); press(K_A); wait(3); break;
    case 13: maxLevel = 40; state = ST_MENU; menuSel = 1; drawMenu(); press(K_A); wait(3); break;
    case 18: lvlSel = 12; press(K_A); wait(3); break;
    case 14: if (state != ST_PLAY) { lvlSel = 12; press(K_A); wait(3); step--; break; } dump("13_nivel37"); planSolve(); wait(3); break;
    case 15: dump("14_nivel37_resuelto"); press(K_START); wait(90); break;
    case 16: dump("15_nivel37_rodando"); wait(400); break;
    case 17: dump("16_nivel37_victoria"); printf("nivel=%d estado=%d giros=%d par=%d\n", level, state, moves, par); printf("frames=%d\n", frames); exit(0);
  }
}
void plat_vsync(void) { frames++; script(); }
u16 plat_keys(void) { return qPos < qN ? keyQ[qPos++] : 0; }
#endif
