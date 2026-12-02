
t16.obj: t16.asm
	tasm -oi /m3 t16

midpak.obj: midpak.asm
	tasm -oi /m3 midpak

vector.obj: vector.asm
	tasm -oi /m3 vector

doscalls.obj: doscalls.asm
	tasm -oi /m3 doscalls

digplay.obj: digplay.asm
	tasm -oi /m3 digplay

test16.exe: test16.c digplay.obj doscalls.obj support.c loader.c vector.obj midpak.obj t16.obj
	 wcl386 /p /l=dos4g /d2 test16 support loader doscalls.obj digplay.obj vector.obj midpak.obj t16.obj

