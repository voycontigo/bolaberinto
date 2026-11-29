// Genera levels.h con el mismo generador que usa el juego (y el móvil)
#define HOST
#define NOMAIN
#define NOLEVELS
#include <stdio.h>
#include <stdint.h>
uint16_t VRAMBUF[240 * 160];
#include "main.c"
u8 sram_read(int i) { (void)i; return 0; } void sram_write(int i, u8 v) { (void)i; (void)v; }
void snd_init(void) {} void snd_note(int a, int b, int c, int d) { (void)a; (void)b; (void)c; (void)d; }
void plat_init(void) {} void plat_vsync(void) {} u16 plat_keys(void) { return 0; }
#define LMAX 200
#define VARS 5
int main(void) {
  FILE *f = fopen("levels.h", "w");
  fprintf(f, "// Generado por mklevels.c: no editar a mano\n#define LEVELS_MAX %d\n#define LEVELS_VARIANTS %d\n", LMAX, VARS);
  fprintf(f, "static const unsigned char LEVELDATA[%d][%d][102] = {\n", LMAX, VARS);
  for (int lv = 1; lv <= LMAX; lv++) {
    fprintf(f, " {");
    for (int v = 0; v < VARS; v++) {
      genLevel(lv, v);
      fprintf(f, "{%d,%d", par & 255, par >> 8);
      for (int k = 0; k < N * N; k++) fprintf(f, ",%d", (tiles[k].type << 2) | tiles[k].rot);
      fprintf(f, "}%s", v < VARS - 1 ? "," : "");
    }
    fprintf(f, "},\n");
  }
  fprintf(f, "};\n"); fclose(f);
  return 0;
}
