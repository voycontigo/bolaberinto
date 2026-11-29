# Compila BOLABERINTO para Game Boy Advance con devkitARM
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CC      = $(DEVKITARM)/bin/arm-none-eabi-gcc
OBJCOPY = $(DEVKITARM)/bin/arm-none-eabi-objcopy
GBAFIX  = $(DEVKITPRO)/tools/bin/gbafix
CFLAGS  = -mthumb -mthumb-interwork -mlong-calls -mcpu=arm7tdmi -mtune=arm7tdmi -O2 -Wall -Wno-misleading-indentation -fno-strict-aliasing

bolaberinto.gba: main.c font.h
	$(CC) $(CFLAGS) -specs=gba.specs main.c -o bolaberinto.elf
	$(OBJCOPY) -O binary bolaberinto.elf bolaberinto.gba
	$(GBAFIX) bolaberinto.gba -tBOLABERINTO -cBOLA -m01

# Prueba en el ordenador: genera capturas en out/
host: host.c main.c font.h
	mkdir -p out && gcc -O2 -w -o host host.c && ./host

clean:
	rm -f bolaberinto.elf bolaberinto.gba host gentest
