/* Amiga sound, see sound.c */
#ifndef HG_SOUND_H
#define HG_SOUND_H
#include "hg.h"
#include <stdio.h>

typedef struct { const int8_t *loc, *loc2, *ptr; int len, len2, left, per, vol, out; double phase, wait; bool dma; const int8_t *tagp; int tagn, tag; } PChan;
typedef struct { double lp, x1, x2, y1, y2, hp; float h[128]; } PSide;
typedef struct { int n; PChan ch[VOICES]; PSide side[2]; bool led, a1200; int pos, tickper; double tickleft, lastrate, b0, b1, b2, a1, a2; } Paula;
typedef struct { int note, inum, ins, vol, cmd, qual, off, ihold, idecay, strans, trkvol, per, looplen, target, viboff, vibsize, pspeed, decay, fade; const int8_t *loop; } MTrk;
typedef struct { Paula *p; const uint8_t *mod, *song, *blocks, *smpl; MTrk t[16]; uint8_t hold[64], dec[64]; int tempo2, count, line, block, seq, next, ntrk, on, loops; bool playing; } Med;

enum { R_LOC, R_LEN, R_PER, R_VOL, R_OFF, R_ON };
extern void (*snd_trace)(int chan, int reg, const void *loc, int value);

void paula_reset(Paula *p);
void paula_render(Paula *p, float *o, int n, double rate, void (*tick)(void *), void *arg);
bool med_start(Med *m, Paula *p, const uint8_t *mod, size_t n);
void med_tick(Med *m);
bool snd_play(Paula *p, Blob bank, int num, int ch, int vol, int per);
Blob snd_songdata(int i);
Blob snd_bank(int b);
#endif
