#include <ppu-types.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>
#include <io/pad.h>
#include <rsx/rsx.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "rsx_display.h"

SYS_PROCESS_PARAM(1001, 0x100000);
static volatile int running=1;
static unsigned int *canvas=0, *rsx_canvas=0;
static int selected=0, page=0;
static const char *items[]={"GAME CENTER","APPLICATIONS","FILE MANAGER","SYSTEM STATUS","SETTINGS","ADVANCED TERMINAL"};
static const int item_count=6;

static void exit_callback(u64 status,u64 param,void *userdata) {
    (void)param; (void)userdata;
    if(status==SYSUTIL_EXIT_GAME) running=0;
}
static void rect(int x,int y,int w,int h,unsigned int c) {
    if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;}
    if(x+(int)w>(int)cm_width)w=cm_width-x;
    if(y+(int)h>(int)cm_height)h=cm_height-y;
    if(w<=0||h<=0)return;
    for(int yy=y;yy<y+h;yy++){unsigned int *p=canvas+yy*cm_width+x;for(int xx=0;xx<w;xx++)p[xx]=c;}
}
static const unsigned char *glyph(char c) {
    static const unsigned char blank[7]={0,0,0,0,0,0,0};
    static const unsigned char question[7]={14,17,1,2,4,0,4};
    static const unsigned char table[36][7]={
      {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
      {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,17,14},
      {6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
      {14,17,17,15,1,2,12},{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},
      {14,17,16,16,16,17,14},{28,18,17,17,17,18,28},{31,16,16,30,16,16,31},
      {31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
      {14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},
      {16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},
      {14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},
      {30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
      {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},
      {17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
    };
    if(c>='0'&&c<='9')return table[c-'0'];
    if(c>='A'&&c<='Z')return table[10+c-'A'];
    if(c=='-')return (const unsigned char[]){0,0,0,31,0,0,0};
    if(c==':')return (const unsigned char[]){0,4,4,0,4,4,0};
    return c==' '?blank:question;
}
static void text_draw(int x,int y,const char *s,unsigned int color,int scale) {
    while(*s){const unsigned char *g=glyph(*s++);for(int row=0;row<7;row++)for(int col=0;col<5;col++)if(g[row]&(1<<(4-col)))rect(x+col*scale,y+row*scale,scale,scale,color);x+=6*scale;}
}
static void draw(void) {
    rect(0,0,cm_width,cm_height,0x00131f);
    rect(0,0,cm_width,58,0x092b43);
    rect(0,58,cm_width,4,0x28b9e8);
    text_draw(28,18,"CELESTIEMAN MOD",0xffffff,2);
    text_draw(cm_width-205,22,"PLAYSTATION 3",0xb9dce9,1);
    rect(18,82,cm_width-36,cm_height-112,0x071b2a);
    rect(18,82,220,cm_height-112,0x0c2d42);
    text_draw(38,104,"MAIN MENU",0x78d9f5,1);
    for(int i=0;i<item_count;i++){
        int y=139+i*49;
        if(i==selected){rect(28,y-8,200,39,0x12618a);rect(28,y-8,4,39,0x56d7ff);}
        text_draw(43,y,items[i],i==selected?0xffffff:0xb7cbd5,1);
    }
    rect(255,96,cm_width-273,cm_height-140,0x0b2638);
    text_draw(280,116,page==0?"WELCOME BACK":items[selected],0xffffff,2);
    text_draw(280,164,"YOUR CONSOLE, YOUR GAMES.",0x70d8f5,1);
    text_draw(280,211,"SELECT A SECTION WITH THE D-PAD",0xd2e4ec,1);
    text_draw(280,236,"CROSS: OPEN    CIRCLE: BACK",0xd2e4ec,1);
    text_draw(280,261,"START: RETURN TO XMB",0xd2e4ec,1);
    rect(18,cm_height-24,cm_width-36,1,0x2d5268);
    text_draw(28,cm_height-18,"CELESTIEMAN MOD  |  NATIVE GAMEOS DESKTOP",0x9db9c7,1);
    rsxSetTransferData(cm_context,GCM_TRANSFER_LOCAL_TO_LOCAL,cm_offsets[cm_fb],cm_pitch,0,cm_width*4,cm_width*4,cm_height);
}
int main(void) {
    padInfo pads; padData data;
    void *host=memalign(1024*1024,CELESTIE_HOST_SIZE);
    if(!host)return 1;
    cm_screen_init(host,CELESTIE_HOST_SIZE);
    rsx_canvas=(unsigned int*)rsxMemalign(64,cm_width*cm_height*4);
    if(!rsx_canvas)return 2;
    rsxAddressToOffset(rsx_canvas,(u32*)&(u32){0});
    /* The transfer source is an RSX-local allocation; resolve its offset once. */
    u32 source_offset=0;
    rsxAddressToOffset(rsx_canvas,&source_offset);
    canvas=(unsigned int*)malloc(cm_width*cm_height*4);
    if(!canvas)return 3;
    ioPadInit(7);
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0,exit_callback,NULL);
    while(running){
        sysUtilCheckCallback();
        ioPadGetInfo(&pads);
        for(int i=0;i<MAX_PADS;i++)if(pads.status[i]&&ioPadGetData(i,&data)==0){
            if((data.BTN_UP)&&selected>0)selected--;
            if((data.BTN_DOWN)&&selected<item_count-1)selected++;
            if(data.BTN_CROSS)page=selected+1;
            if(data.BTN_CIRCLE)page=0;
            if(data.BTN_START)running=0;
        }
        draw();
        rsxSetTransferData(cm_context,GCM_TRANSFER_LOCAL_TO_LOCAL,cm_offsets[cm_fb],cm_pitch,source_offset,cm_width*4,cm_width*4,cm_height);
        cm_screen_flip();
        usleep(16000);
    }
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    free(canvas);
    free(host);
    return 0;
}
