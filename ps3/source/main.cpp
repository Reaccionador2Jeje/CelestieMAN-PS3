#include <ppu-types.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>
#include <io/pad.h>
#include <rsx/rsx.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "rsx_display.h"

SYS_PROCESS_PARAM(1001, 0x100000);

static volatile int running=1;
static unsigned int *canvas=0, *rsx_canvas=0;
static int selected=0, page=-1, scroll=0, theme=0;
static char current_path[256]="/dev_hdd0";
static char status_line[72]="READY";
static const char *items[]={"GAME CENTER","APPLICATIONS","FILE MANAGER","SYSTEM STATUS","SETTINGS","ADVANCED TERMINAL","PACKAGE CENTER"};
static const int item_count=7;

struct Entry { char name[96]; int directory; unsigned long size; };
static Entry entries[64];
static int entry_count=0;
static int game_count=0;
static void upper_copy(char *dst,const char *src,int cap);
static int detail_cached_page=-9, detail_cached_index=-9;
static const char *game_roots[]={"/dev_hdd0/GAMES","/dev_usb000/GAMES","/dev_usb001/GAMES","/dev_bdvd"};
static const char *app_roots[]={"/dev_hdd0/game","/dev_usb000/game","/dev_usb001/game"};
static const char *package_roots[]={"/dev_hdd0/packages","/dev_usb000/packages","/dev_usb001/packages"};

static char detail_title[64]="NO METADATA";
static char detail_id[32]="UNKNOWN";
static char detail_version[24]="UNKNOWN";
static int detail_valid=0;
static unsigned short read_le16(const unsigned char *p){return (unsigned short)(p[0]|(p[1]<<8));}
static unsigned int read_le32(const unsigned char *p){return (unsigned int)p[0]|((unsigned int)p[1]<<8)|((unsigned int)p[2]<<16)|((unsigned int)p[3]<<24);}
static int parse_sfo(const char *path) {
    unsigned char data[65536];
    FILE *fp=fopen(path,"rb"); if(!fp)return 0;
    size_t n=fread(data,1,sizeof(data),fp); fclose(fp);
    if(n<20||data[0]!=0x00||data[1]!=0x50||data[2]!=0x53||data[3]!=0x46)return 0;
    unsigned int key_off=read_le32(data+8), value_off=read_le32(data+12), count=read_le32(data+16);
    if(count>512||key_off>=n||value_off>=n||20+count*16>n)return 0;
    detail_title[0]=0; detail_id[0]=0; detail_version[0]=0;
    for(unsigned int i=0;i<count;i++){
        const unsigned char *e=data+20+i*16;
        unsigned int ko=read_le16(e), fmt=read_le16(e+2), len=read_le32(e+4), vo=read_le32(e+12);
        if(key_off+ko>=n||value_off+vo>=n||len>n-(value_off+vo))continue;
        const char *key=(const char *)(data+key_off+ko);
        const char *val=(const char *)(data+value_off+vo);
        char out[64]; unsigned int j=0;
        while(j<len&&j<sizeof(out)-1&&val[j]){out[j]=val[j];j++;} out[j]=0;
        if(fmt==0x0204){
            if(!strcmp(key,"TITLE"))upper_copy(detail_title,out,sizeof(detail_title));
            else if(!strcmp(key,"TITLE_ID"))upper_copy(detail_id,out,sizeof(detail_id));
            else if(!strcmp(key,"APP_VER")||!strcmp(key,"VERSION"))upper_copy(detail_version,out,sizeof(detail_version));
        }
    }
    if(!detail_title[0])strcpy(detail_title,"UNTITLED");
    if(!detail_id[0])strcpy(detail_id,"UNKNOWN");
    if(!detail_version[0])strcpy(detail_version,"UNKNOWN");
    return 1;
}
static int resolve_child_path(const char *parent,const char *wanted,char *out,unsigned int cap) {
    DIR *d=opendir(parent); if(!d)return 0;
    struct dirent *de; int found=0;
    while((de=readdir(d))!=NULL){
        char u[96];upper_copy(u,de->d_name,sizeof(u));
        if(!strcmp(u,wanted)){
            snprintf(out,cap,"%s/%s",parent,de->d_name);found=1;break;
        }
    }
    closedir(d);return found;
}
static void load_selected_metadata(void) {
    if(detail_cached_page==page&&detail_cached_index==selected)return;
    detail_cached_page=page; detail_cached_index=selected;
    detail_valid=0;strcpy(detail_title,"NO METADATA");strcpy(detail_id,"UNKNOWN");strcpy(detail_version,"UNKNOWN");
    if(selected<0||selected>=entry_count)return;
    const char **roots=(page==0)?game_roots:app_roots;
    unsigned int count=(page==0)?sizeof(game_roots)/sizeof(game_roots[0]):sizeof(app_roots)/sizeof(app_roots[0]);
    for(unsigned int r=0;r<count;r++){
        char folder[512],sfo[640];
        if(!resolve_child_path(roots[r],entries[selected].name,folder,sizeof(folder)))continue;
        if(page==0){
            snprintf(sfo,sizeof(sfo),"%s/PS3_GAME/PARAM.SFO",folder);
            if(parse_sfo(sfo)){detail_valid=1;return;}
        }
        snprintf(sfo,sizeof(sfo),"%s/PARAM.SFO",folder);
        if(parse_sfo(sfo)){detail_valid=1;return;}
    }
}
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
    static const unsigned char dash[7]={0,0,0,31,0,0,0};
    static const unsigned char colon[7]={0,4,4,0,4,4,0};
    static const unsigned char dot[7]={0,0,0,0,0,4,4};
    static const unsigned char slash[7]={1,2,2,4,8,8,16};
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
    if(c=='-')return dash; if(c==':')return colon; if(c=='.')return dot; if(c=='/')return slash;
    return c==' '?blank:question;
}
static void text_draw(int x,int y,const char *s,unsigned int color,int scale) {
    while(*s){const unsigned char *g=glyph(*s++);for(int row=0;row<7;row++)for(int col=0;col<5;col++)if(g[row]&(1<<(4-col)))rect(x+col*scale,y+row*scale,scale,scale,color);x+=6*scale;}
}
static void upper_copy(char *dst,const char *src,int cap) {
    int i=0; for(;src[i]&&i<cap-1;i++){char c=src[i];dst[i]=(c>='a'&&c<='z')?c-32:c;} dst[i]=0;
}
static int is_dot_entry(const char *n){return !strcmp(n,".")||!strcmp(n,"..");}
static void add_entry(const char *name,int isdir,unsigned long size) {
    if(entry_count>=64)return;
    upper_copy(entries[entry_count].name,name,sizeof(entries[entry_count].name));
    entries[entry_count].directory=isdir; entries[entry_count].size=size; entry_count++;
}
static void scan_directory(const char *path,int dirs_only) {
    entry_count=0;
    DIR *d=opendir(path);
    if(!d)return;
    struct dirent *de;
    while((de=readdir(d))!=NULL){
        if(is_dot_entry(de->d_name))continue;
        char full[512]; snprintf(full,sizeof(full),"%s/%s",path,de->d_name);
        struct stat st; if(stat(full,&st)!=0)continue;
        int isdir=S_ISDIR(st.st_mode);
        if(dirs_only&&!isdir)continue;
        add_entry(de->d_name,isdir,(unsigned long)st.st_size);
    }
    closedir(d);
}
static void scan_game_roots(void) {
    entry_count=0; game_count=0;
    for(unsigned int r=0;r<sizeof(game_roots)/sizeof(game_roots[0]);r++){
        DIR *d=opendir(game_roots[r]); if(!d)continue;
        struct dirent *de;
        while((de=readdir(d))!=NULL){
            if(is_dot_entry(de->d_name))continue;
            char full[512]; snprintf(full,sizeof(full),"%s/%s",game_roots[r],de->d_name);
            struct stat st; if(stat(full,&st)!=0||!S_ISDIR(st.st_mode))continue;
            game_count++;
            if(entry_count<64)add_entry(de->d_name,1,0);
        }
        closedir(d);
    }
}
static void scan_apps(void) {
    entry_count=0;
    for(unsigned int r=0;r<sizeof(app_roots)/sizeof(app_roots[0]);r++){
        DIR *d=opendir(app_roots[r]); if(!d)continue;
        struct dirent *de;
        while((de=readdir(d))!=NULL){
            if(is_dot_entry(de->d_name))continue;
            char full[512]; snprintf(full,sizeof(full),"%s/%s",app_roots[r],de->d_name);
            struct stat st; if(stat(full,&st)!=0||!S_ISDIR(st.st_mode))continue;
            add_entry(de->d_name,1,0);
        }
        closedir(d);
    }
}
static int has_pkg_extension(const char *name) {
    size_t n=strlen(name); if(n<4)return 0;
    char ext[5]; upper_copy(ext,name+n-4,sizeof(ext)); return !strcmp(ext,".PKG");
}
static void scan_packages(void) {
    entry_count=0;
    for(unsigned int r=0;r<sizeof(package_roots)/sizeof(package_roots[0]);r++){
        DIR *d=opendir(package_roots[r]); if(!d)continue;
        struct dirent *de;
        while((de=readdir(d))!=NULL){
            if(is_dot_entry(de->d_name)||!has_pkg_extension(de->d_name))continue;
            char full[512]; snprintf(full,sizeof(full),"%s/%s",package_roots[r],de->d_name);
            struct stat st; if(stat(full,&st)!=0||!S_ISREG(st.st_mode))continue;
            add_entry(de->d_name,0,(unsigned long)st.st_size);
        }
        closedir(d);
    }
}
static void set_status(const char *s){upper_copy(status_line,s,sizeof(status_line));}
static void open_file_entry(void) {
    if(selected<0||selected>=entry_count)return;
    if(!entries[selected].directory){set_status("READ ONLY - FILE PREVIEW NOT AVAILABLE");return;}
    char next[256]; snprintf(next,sizeof(next),"%s/%s",current_path,entries[selected].name);
    /* Preserve the original on-disk spelling by resolving the selected name case-insensitively. */
    DIR *d=opendir(current_path); if(d){struct dirent *de;while((de=readdir(d))!=NULL){char u[96];upper_copy(u,de->d_name,sizeof(u));if(!strcmp(u,entries[selected].name)){snprintf(next,sizeof(next),"%s/%s",current_path,de->d_name);break;}}closedir(d);}
    if(strlen(next)<sizeof(current_path)){strcpy(current_path,next);selected=0;scroll=0;scan_directory(current_path,0);set_status("FOLDER OPENED");}
}
static void parent_directory(void) {
    if(!strcmp(current_path,"/"))return;
    char *slash=strrchr(current_path,'/');
    if(!slash)return;
    if(slash==current_path)current_path[1]=0;else *slash=0;
    selected=0;scroll=0;scan_directory(current_path,0);set_status("PARENT FOLDER");
}
static void activate_page(void) {
    if(page==0){scan_game_roots();selected=0;scroll=0;set_status("LOCAL GAME FOLDERS");}
    else if(page==1){scan_apps();selected=0;scroll=0;set_status("INSTALLED APPLICATION FOLDERS");}
    else if(page==2){strcpy(current_path,"/dev_hdd0");scan_directory(current_path,0);selected=0;scroll=0;set_status("READ ONLY FILE BROWSER");}
    else if(page==4){set_status("PRESS CROSS TO CHANGE THEME");}
    else if(page==5){set_status("ADVANCED TERMINAL IS NOT ENABLED YET");}
    else if(page==6){scan_packages();selected=0;scroll=0;set_status("LOCAL PKG FILES");}
}
static void draw_list(int x,int y,int max_rows) {
    int visible=entry_count<max_rows?entry_count:max_rows;
    if(selected<scroll)scroll=selected;
    if(selected>=scroll+max_rows)scroll=selected-max_rows+1;
    for(int i=0;i<visible;i++){
        int idx=scroll+i, yy=y+i*31;
        if(idx==selected){rect(x-8,yy-5,cm_width-x-30,27,theme?0x285d78:0x12618a);rect(x-8,yy-5,3,27,0x56d7ff);}
        text_draw(x,yy,entries[idx].name,idx==selected?0xffffff:0xb7cbd5,1);
        text_draw(cm_width-88,yy,entries[idx].directory?"DIR":"FILE",0x78b8ce,1);
    }
    if(entry_count==0)text_draw(x,y,"NO ITEMS FOUND",0xd2e4ec,1);
}
static void draw(void) {
    unsigned int bg=theme?0x102b3b:0x00131f, panel=theme?0x173b50:0x071b2a;
    rect(0,0,cm_width,cm_height,bg);
    rect(0,0,cm_width,58,0x092b43); rect(0,58,cm_width,4,0x28b9e8);
    text_draw(28,18,"CELESTIEMAN MOD",0xffffff,2);
    text_draw(cm_width-205,22,"PLAYSTATION 3",0xb9dce9,1);
    rect(18,82,cm_width-36,cm_height-112,panel); rect(18,82,220,cm_height-112,0x0c2d42);
    text_draw(38,104,"MAIN MENU",0x78d9f5,1);
    for(int i=0;i<item_count;i++){int y=139+i*49;if(i==selected&&page==-1){rect(28,y-8,200,39,0x12618a);rect(28,y-8,4,39,0x56d7ff);}text_draw(43,y,items[i],i==selected&&page==-1?0xffffff:0xb7cbd5,1);}
    rect(255,96,cm_width-273,cm_height-140,theme?0x1b4055:0x0b2638);
    if(page==0){
        text_draw(280,116,"GAME CENTER",0xffffff,2); text_draw(280,153,"LOCAL GAME DIRECTORIES",0x70d8f5,1);
        char count[40];snprintf(count,sizeof(count),"FOLDERS FOUND: %d",game_count);text_draw(280,177,count,0xd2e4ec,1);
        draw_list(280,207,6);load_selected_metadata();
        text_draw(280,420,detail_title,0x70d8f5,1);text_draw(280,442,detail_id,0xd2e4ec,1);text_draw(280,464,detail_version,0xd2e4ec,1);
        text_draw(280,cm_height-48,"CIRCLE: MENU  CROSS: RESCAN",0x9db9c7,1);
    } else if(page==1){
        text_draw(280,116,"APPLICATIONS",0xffffff,2);text_draw(280,153,"GAMEOS APPLICATION FOLDERS",0x70d8f5,1);
        draw_list(280,185,7);load_selected_metadata();
        text_draw(280,420,detail_title,0x70d8f5,1);text_draw(280,442,detail_id,0xd2e4ec,1);text_draw(280,464,detail_version,0xd2e4ec,1);
        text_draw(280,cm_height-48,"CIRCLE: MENU  CROSS: RESCAN",0x9db9c7,1);
    } else if(page==2){
        text_draw(280,116,"FILE MANAGER",0xffffff,2);text_draw(280,153,current_path,0x70d8f5,1);
        draw_list(280,185,7);text_draw(280,cm_height-48,"UP/DOWN: SELECT  CROSS: OPEN  CIRCLE: BACK",0x9db9c7,1);
    } else if(page==6){
        text_draw(280,116,"PACKAGE CENTER",0xffffff,2);
        text_draw(280,153,"PKG FILES ON INTERNAL HDD AND USB",0x70d8f5,1);
        draw_list(280,185,7);
        if(entry_count>0&&selected<entry_count){
            char size_line[64];snprintf(size_line,sizeof(size_line),"SIZE BYTES: %lu",entries[selected].size);
            text_draw(280,420,entries[selected].name,0x70d8f5,1);
            text_draw(280,442,size_line,0xd2e4ec,1);
        }
        text_draw(280,cm_height-48,"INSTALL USING THE XMB PACKAGE MANAGER",0x9db9c7,1);
    } else if(page==3){
        text_draw(280,116,"SYSTEM STATUS",0xffffff,2);text_draw(280,165,"CELESTIEMAN MOD - GAMEOS",0x70d8f5,1);
        text_draw(280,205,"DISPLAY: ACTIVE",0xd2e4ec,1);text_draw(280,232,"CONTROLLER: PAD INPUT",0xd2e4ec,1);
        text_draw(280,259,"STORAGE: BROWSE AVAILABLE",0xd2e4ec,1);text_draw(280,286,"HEN: RUNNING IF LAUNCHED",0xd2e4ec,1);
    } else if(page==4){
        text_draw(280,116,"SETTINGS",0xffffff,2);text_draw(280,165,"CROSS: CHANGE COLOR THEME",0xd2e4ec,1);
        text_draw(280,195,theme?"THEME: LIGHTER BLUE":"THEME: DARK BLUE",0x70d8f5,1);
    } else {
        text_draw(280,116,"ADVANCED TERMINAL",0xffffff,2);text_draw(280,165,"TERMINAL COMMANDS ARE NOT",0xd2e4ec,1);
        text_draw(280,188,"AVAILABLE IN THIS BUILD.",0xd2e4ec,1);text_draw(280,235,"THIS AREA WILL REMAIN SAFE",0x70d8f5,1);
        text_draw(280,258,"UNTIL A REAL COMMAND LAYER",0x70d8f5,1);text_draw(280,281,"IS IMPLEMENTED.",0x70d8f5,1);
    }
    rect(18,cm_height-24,cm_width-36,1,0x2d5268);text_draw(28,cm_height-18,status_line,0x9db9c7,1);
}
int main(void) {
    padInfo pads; padData data; u32 previous=0;
    void *host=memalign(1024*1024,CELESTIE_HOST_SIZE);if(!host)return 1;
    if(cm_screen_init(host,CELESTIE_HOST_SIZE)!=0){free(host);return 4;}
    rsx_canvas=(unsigned int*)rsxMemalign(64,cm_width*cm_height*4);if(!rsx_canvas)return 2;
    u32 source_offset=0;if(rsxAddressToOffset(rsx_canvas,&source_offset)!=0){free(host);return 5;}
    canvas=(unsigned int*)malloc(cm_width*cm_height*4);if(!canvas)return 3;
    int pad_ready=(ioPadInit(7)==0);if(!pad_ready)set_status("CONTROLLER INIT FAILED");sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0,exit_callback,NULL);
    while(running){
        sysUtilCheckCallback();if(pad_ready)ioPadGetInfo(&pads);
        for(int i=0;i<MAX_PADS;i++)if(pad_ready&&pads.status[i]&&ioPadGetData(i,&data)==0){
            u32 now=data.BTN_UP|data.BTN_DOWN|data.BTN_LEFT|data.BTN_RIGHT|data.BTN_CROSS|data.BTN_CIRCLE|data.BTN_START;
            u32 pressed=now&~previous;previous=now;
            if(page==-1){
                if(pressed&data.BTN_UP){if(selected>0)selected--;}
                if(pressed&data.BTN_DOWN){if(selected<item_count-1)selected++;}
                if(pressed&data.BTN_CROSS){page=selected;selected=0;scroll=0;activate_page();}
            } else {
                if(pressed&data.BTN_UP){if(selected>0)selected--;}
                if(pressed&data.BTN_DOWN){int limit=(page==0||page==1||page==2||page==6)?entry_count:0;if(selected<limit-1)selected++;}
                if(pressed&data.BTN_LEFT||pressed&data.BTN_CIRCLE){
                    if(page==2&& (pressed&data.BTN_CIRCLE) && strcmp(current_path,"/dev_hdd0")!=0)parent_directory();
                    else {page=-1;selected=0;set_status("MAIN MENU");}
                }
                if(pressed&data.BTN_CROSS){
                    if(page==0){scan_game_roots();selected=0;detail_cached_page=-9;set_status("GAME LIST REFRESHED");}
                    else if(page==1){scan_apps();selected=0;detail_cached_page=-9;set_status("APPLICATION LIST REFRESHED");}
                    else if(page==2){if(entry_count>0)open_file_entry();}
                    else if(page==6){scan_packages();selected=0;set_status("PKG LIST REFRESHED");}
                    else if(page==4){theme^=1;set_status(theme?"LIGHTER BLUE THEME":"DARK BLUE THEME");}
                }
            }
            if(pressed&data.BTN_START)running=0;
        }
        draw();memcpy(rsx_canvas,canvas,cm_width*cm_height*4);
        rsxSetTransferData(cm_context,GCM_TRANSFER_LOCAL_TO_LOCAL,cm_offsets[cm_fb],cm_pitch,source_offset,cm_width*4,cm_width*4,cm_height);
        cm_screen_flip();usleep(16000);
    }
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);free(canvas);free(host);return 0;
}
