
video.obj: video.asm
	tasm -oi /m3 video

midpak.obj: midpak.asm
	tasm -oi /m3 midpak

vector.obj: vector.asm
	tasm -oi /m3 vector

doscalls.obj: doscalls.asm
	tasm -oi /m3 doscalls

digplay.obj: digplay.asm
	tasm -oi /m3 digplay

pend.exe: pend.c digplay.obj doscalls.obj support.c loader.c vector.obj midpak.obj video.obj
	 wcl386 /p /l=dos4g /d2 pend support loader doscalls.obj digplay.obj vector.obj midpak.obj video.obj

