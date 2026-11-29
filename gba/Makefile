# Compila BOLABERINTO para Game Boy Advance con devkitARM
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CC      = $(DEVKITARM)/bin/arm-none-eabi-gcc
OBJCOPY = $(DEVKITARM)/bin/arm-none-eabi-objcopy
GBAFIX  = $(DEVKITPRO)/tools/bin/gbafix
CFLAGS  = -mthumb -mthumb-interwork -mlong-calls -mcpu=arm7tdmi -mtune=arm7tdmi -O2 -Wall -Wno-misleading-indentation -fno-strict-aliasing

bolaberinto.gba: main.c font.h levels.h
	$(CC) $(CFLAGS) -specs=gba.specs main.c -o bolaberinto.elf
	$(DEVKITARM)/bin/arm-none-eabi-size -A bolaberinto.elf | grep -E "iwram|bss|text|ewram|data"
	$(OBJCOPY) -O binary bolaberinto.elf bolaberinto.gba
	$(GBAFIX) bolaberinto.gba -tBOLABERINTO -cBOLA -m01

# Regenera la tabla de niveles (si cambia el generador)
levels.h: mklevels.c main.c
	gcc -O2 -w -o mklevels mklevels.c && ./mklevels

# Prueba en el ordenador: genera capturas en out/
host: host.c main.c font.h
	mkdir -p out && gcc -O2 -w -o host host.c && ./host

clean:
	rm -f bolaberinto.elf bolaberinto.gba host gentest mklevels
