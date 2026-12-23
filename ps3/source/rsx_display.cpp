#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>
#include <ppu-types.h>
#include <sysutil/video.h>
#include "rsx_display.h"

#define LABEL_INDEX 255
gcmContextData *cm_context = NULL;
u32 cm_width=0, cm_height=0, cm_fb=0, cm_pitch=0, cm_offsets[2]={0,0};
static u32 depth_pitch=0, depth_offset=0, label_value=1;
static u32 *depth_buffer=NULL;
static int first_flip=1;

static void wait_finish(void) {
    rsxSetWriteBackendLabel(cm_context,LABEL_INDEX,label_value);
    rsxFlushBuffer(cm_context);
    while(*(vu32*)gcmGetLabelAddress(LABEL_INDEX)!=label_value) usleep(30);
    ++label_value;
}
static void wait_idle(void) {
    rsxSetWriteBackendLabel(cm_context,LABEL_INDEX,label_value);
    rsxSetWaitLabel(cm_context,LABEL_INDEX,label_value);
    ++label_value;
    wait_finish();
}
static void set_target(u32 index) {
    gcmSurface s;
    memset(&s,0,sizeof(s));
    s.colorFormat=GCM_SURFACE_X8R8G8B8;
    s.colorTarget=GCM_SURFACE_TARGET_0;
    s.colorLocation[0]=GCM_LOCATION_RSX;
    s.colorOffset[0]=cm_offsets[index];
    s.colorPitch[0]=cm_pitch;
    s.depthFormat=GCM_SURFACE_ZETA_Z16;
    s.depthLocation=GCM_LOCATION_RSX;
    s.depthOffset=depth_offset;
    s.depthPitch=depth_pitch;
    s.type=GCM_SURFACE_TYPE_LINEAR;
    s.antiAlias=GCM_SURFACE_CENTER_1;
    s.width=cm_width; s.height=cm_height; s.x=0; s.y=0;
    rsxSetSurface(cm_context,&s);
}
void cm_screen_init(void *host,u32 size) {
    rsxInit(&cm_context,CELESTIE_CB_SIZE,size,host);
    videoState state;
    videoGetState(0,0,&state);
    videoResolution res;
    videoGetResolution(state.displayMode.resolution,&res);
    videoConfiguration cfg;
    memset(&cfg,0,sizeof(cfg));
    cfg.resolution=state.displayMode.resolution;
    cfg.format=VIDEO_BUFFER_FORMAT_XRGB;
    cfg.pitch=res.width*sizeof(u32);
    wait_idle();
    videoConfigure(0,&cfg,NULL,0);
    gcmSetFlipMode(GCM_FLIP_VSYNC);
    cm_width=res.width; cm_height=res.height; cm_pitch=cm_width*sizeof(u32);
    for(int i=0;i<2;i++) {
        void *fb=rsxMemalign(64,cm_height*cm_pitch);
        rsxAddressToOffset(fb,&cm_offsets[i]);
        gcmSetDisplayBuffer(i,cm_offsets[i],cm_pitch,cm_width,cm_height);
    }
    depth_pitch=cm_pitch;
    depth_buffer=(u32*)rsxMemalign(64,cm_height*depth_pitch*2);
    rsxAddressToOffset(depth_buffer,&depth_offset);
    set_target(0);
}
void cm_screen_flip(void) {
    if(!first_flip) {
        while(gcmGetFlipStatus()!=0) usleep(200);
        gcmResetFlipStatus();
    } else { gcmResetFlipStatus(); first_flip=0; }
    gcmSetFlip(cm_context,cm_fb);
    rsxFlushBuffer(cm_context);
    gcmSetWaitFlip(cm_context);
    cm_fb^=1;
    set_target(cm_fb);
}
