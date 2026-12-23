#ifndef CELESTIEMAN_RSX_H
#define CELESTIEMAN_RSX_H
#include <ppu-types.h>
#include <rsx/rsx.h>
#define CELESTIE_CB_SIZE 0x100000
#define CELESTIE_HOST_SIZE (32*1024*1024)
extern gcmContextData *cm_context;
extern u32 cm_width, cm_height, cm_fb, cm_pitch, cm_offsets[2];
void cm_screen_init(void *host, u32 size);
void cm_screen_flip(void);
#endif
