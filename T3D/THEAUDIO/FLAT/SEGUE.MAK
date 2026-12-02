
midpak.obj: midpak.asm
	tasm -oi /m3 midpak

vector.obj: vector.asm
	tasm -oi /m3 vector

doscalls.obj: doscalls.asm
	tasm -oi /m3 doscalls

digplay.obj: digplay.asm
	tasm -oi /m3 digplay

segue.exe: segue.c digplay.obj doscalls.obj support.c loader.c vector.obj midpak.obj
	 wcl386 /p /l=dos4g /d2 segue support loader doscalls.obj digplay.obj vector.obj midpak.obj

