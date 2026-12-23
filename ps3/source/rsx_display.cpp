#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>
#include <ppu-types.h>
#include <sysutil/video.h>
#include "rsx_display.h"

gcmContextData *cm_context = NULL;
u32 cm_width=0, cm_height=0, cm_fb=0, cm_pitch=0, cm_offsets[2]={0,0};
static void *framebuffers[2]={NULL,NULL};

int cm_screen_init(void *host,u32 size) {
    if(!host || size<CELESTIE_CB_SIZE || (reinterpret_cast<uintptr_t>(host) & static_cast<uintptr_t>(0xfffff))) return -1;
    if(rsxInit(&cm_context,CELESTIE_CB_SIZE,size,host)!=0 || !cm_context) return -2;

    videoState state;
    memset(&state,0,sizeof(state));
    if(videoGetState(0,0,&state)!=0) return -3;

    videoResolution res;
    memset(&res,0,sizeof(res));
    if(videoGetResolution(state.displayMode.resolution,&res)!=0) return -4;
    if(!res.width || !res.height) return -5;

    videoConfiguration cfg;
    memset(&cfg,0,sizeof(cfg));
    cfg.resolution=state.displayMode.resolution;
    cfg.format=VIDEO_BUFFER_FORMAT_XRGB;
    cfg.pitch=res.width*sizeof(u32);
    if(videoConfigure(0,&cfg,NULL,0)!=0) return -6;

    cm_width=res.width;
    cm_height=res.height;
    cm_pitch=cm_width*sizeof(u32);
    cm_fb=0;
    gcmSetFlipMode(GCM_FLIP_VSYNC);

    for(u32 i=0;i<2;i++) {
        framebuffers[i]=rsxMemalign(64,cm_height*cm_pitch);
        if(!framebuffers[i]) return -7;
        if(rsxAddressToOffset(framebuffers[i],&cm_offsets[i])!=0) return -8;
        if(gcmSetDisplayBuffer(i,cm_offsets[i],cm_pitch,cm_width,cm_height)!=0) return -9;
        memset(framebuffers[i],0,cm_height*cm_pitch);
    }
    gcmResetFlipStatus();
    return 0;
}

void cm_screen_flip(void) {
    if(!cm_context) return;
    gcmSetFlip(cm_context,cm_fb);
    rsxFlushBuffer(cm_context);
    gcmSetWaitFlip(cm_context);
    /* GCM reports 1 while the flip is pending and 0 after it completes. */
    while(gcmGetFlipStatus()!=0) usleep(200);
    gcmResetFlipStatus();
    cm_fb^=1;
}
