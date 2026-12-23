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
#include "update.h"

SYS_PROCESS_PARAM(1001, 0x100000);

static volatile int running=1;
static unsigned int *canvas=0, *rsx_canvas=0;
static int selected=0, page=-1, scroll=0, theme=0;
static char current_path[256]="/dev_hdd0";
static char status_line[72]="READY";
static const char *items[]={"GAME CENTER","APPLICATIONS","FILE MANAGER","SYSTEM STATUS","SETTINGS","ADVANCED TERMINAL","PACKAGE CENTER","UPDATES"};
static const int item_count=8;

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
    x=(int)((long long)x*cm_width/1280); w=(int)((long long)w*cm_width/1280);
    y=(int)((long long)y*cm_height/720); h=(int)((long long)h*cm_height/720);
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
    x=(int)((long long)x*cm_width/1280); y=(int)((long long)y*cm_height/720);
    int sx=(int)((long long)scale*cm_width/1280); int sy=(int)((long long)scale*cm_height/720);
    scale=sx<sy?sx:sy; if(scale<1)scale=1;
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
    else if(page==7){set_status("CHECKING GITHUB RELEASES"); update_check(); set_status(update_status());}
}
static void draw_list(int x,int y,int max_rows) {
    int visible=entry_count<max_rows?entry_count:max_rows;
    if(selected<scroll)scroll=selected;
    if(selected>=scroll+max_rows)scroll=selected-max_rows+1;
    for(int i=0;i<visible;i++){
        int idx=scroll+i, yy=y+i*31;
        if(idx==selected){rect(x-8,yy-5,1280-x-30,27,theme?0x285d78:0x12618a);rect(x-8,yy-5,3,27,0x56d7ff);}
        text_draw(x,yy,entries[idx].name,idx==selected?0xffffff:0xb7cbd5,1);
        text_draw(1192,yy,entries[idx].directory?"DIR":"FILE",0x78b8ce,1);
    }
    if(entry_count==0)text_draw(x,y,"NO ITEMS FOUND",0xd2e4ec,1);
}
static void draw(void) {
    const unsigned int bg=theme?0x101f2b:0x07121f;
    const unsigned int panel=theme?0x1b3040:0x102338;
    const unsigned int cyan=0x55cfff, muted=0xa8c0d0, white=0xf4f8fc;
    rect(0,0,1280,720,bg);
    /* Native-console inspired XMB layout, drawn in a 1280x720 virtual canvas. */
    rect(0,0,1280,116,0x071a2b);
    text_draw(54,25,"CELESTIEMAN",white,2);
    text_draw(54,55,"MODIFICATION - GAMEOS",muted,1);
    text_draw(1050,32,"PLAYSTATION 3",muted,1);
    rect(0,112,1280,2,0x2b799b);

    const int cat_x[8]={42,190,338,486,634,782,930,1078};
    const char *cat_short[8]={"GAMES","APPS","FILES","SYSTEM","SETTINGS","TOOLS","PACKAGES","UPDATE"};
    for(int i=0;i<item_count;i++){
        int x=cat_x[i];
        if((page==-1&&selected==i)||(page==i)){
            rect(x-12,128,145,54,0x164d6c);
            rect(x-12,178,145,3,cyan);
        }
        text_draw(x,148,cat_short[i],(page==-1&&selected==i)||(page==i)?white:muted,1);
    }
    rect(42,205,1196,430,panel);
    if(page==-1){
        text_draw(82,248,"WELCOME",cyan,2);
        text_draw(82,300,"SELECT A CATEGORY WITH LEFT OR RIGHT.",white,1);
        text_draw(82,330,"PRESS CROSS OR DOWN TO OPEN IT.",muted,1);
        text_draw(82,390,items[selected],white,2);
        const char *desc[7]={
            "Browse local game folders and inspect PARAM.SFO metadata.",
            "Browse installed GameOS application folders.",
            "Browse files and directories on the console.",
            "View basic console and runtime status.",
            "Change the appearance of this interface.",
            "Advanced command interface is not available yet.",
            "Find local PKG files and open the XMB installation guide."
        };
        text_draw(82,438,desc[selected],muted,1);
        text_draw(82,520,"THIS BUILD DOES NOT LAUNCH GAMES OR INSTALL PKGS DIRECTLY.",0x83b8ce,1);
    } else if(page==0){
        text_draw(78,235,"GAME CENTER",white,2);
        char count[48];snprintf(count,sizeof(count),"LOCAL FOLDERS: %d",game_count);
        text_draw(78,272,count,cyan,1);
        draw_list(90,315,8);load_selected_metadata();
        text_draw(760,320,"SELECTED GAME",cyan,1);
        text_draw(760,356,detail_title,white,1);
        text_draw(760,386,detail_id,muted,1);
        text_draw(760,416,detail_version,muted,1);
        text_draw(760,478,"CROSS  RESCAN LIBRARY",white,1);
        text_draw(760,508,"GAME LAUNCH IS NOT IMPLEMENTED",muted,1);
    } else if(page==1){
        text_draw(78,235,"APPLICATIONS",white,2);
        text_draw(78,272,"INSTALLED GAMEOS APPLICATION FOLDERS",muted,1);
        draw_list(90,315,8);load_selected_metadata();
        text_draw(760,320,"APPLICATION DETAILS",cyan,1);
        text_draw(760,356,detail_title,white,1);
        text_draw(760,386,detail_id,muted,1);
        text_draw(760,416,detail_version,muted,1);
        text_draw(760,478,"CROSS  RESCAN APPLICATIONS",white,1);
    } else if(page==2){
        text_draw(78,235,"FILE BROWSER",white,2);
        text_draw(78,272,current_path,cyan,1);
        draw_list(90,315,9);
        text_draw(760,478,"CROSS  OPEN FOLDER",white,1);
        text_draw(760,508,"CIRCLE  GO TO PARENT",muted,1);
        text_draw(760,538,"FILES ARE READ ONLY IN THIS BUILD",muted,1);
    } else if(page==6){
        text_draw(78,235,"PACKAGE CENTER",white,2);
        text_draw(78,272,"LOCAL INSTALLER FILES",muted,1);
        draw_list(90,315,9);
        if(entry_count>0&&selected<entry_count){
            char size_line[64];snprintf(size_line,sizeof(size_line),"SIZE: %lu BYTES",entries[selected].size);
            text_draw(760,356,entries[selected].name,white,1);
            text_draw(760,386,size_line,muted,1);
        }
        text_draw(760,478,"CROSS  REFRESH PKG LIST",white,1);
        text_draw(760,508,"INSTALL USING XMB PACKAGE MANAGER",cyan,1);
    } else if(page==7){
        text_draw(78,235,"SOFTWARE UPDATES",white,2);
        text_draw(90,285,"INSTALLED VERSION: 0.1.0",muted,1);
        text_draw(90,325,update_latest_version(),cyan,2);
        text_draw(90,375,update_status(),white,1);
        text_draw(90,445,update_is_available()?"CROSS  DOWNLOAD AND VERIFY PKG":"CROSS  CHECK GITHUB AGAIN",muted,1);
        text_draw(90,485,"SAVED TO /DEV_HDD0/PACKAGES/",muted,1);
        text_draw(90,525,"THEN INSTALL WITH XMB PACKAGE MANAGER",cyan,1);
    } else if(page==3){
        text_draw(78,235,"SYSTEM STATUS",white,2);
        text_draw(90,310,"DISPLAY: ACTIVE",muted,1);
        text_draw(90,350,"CONTROLLER: PAD INPUT",muted,1);
        text_draw(90,390,"STORAGE: BROWSE AVAILABLE",muted,1);
        text_draw(90,430,"HEN: REQUIRED FOR HOMEBREW",muted,1);
    } else if(page==4){
        text_draw(78,235,"SETTINGS",white,2);
        text_draw(90,310,"APPEARANCE",cyan,1);
        text_draw(90,350,theme?"THEME: LIGHT BLUE":"THEME: DARK BLUE",white,1);
        text_draw(90,410,"CROSS  CHANGE THEME",muted,1);
    } else {
        text_draw(78,235,"TOOLS",white,2);
        text_draw(90,310,"ADVANCED TERMINAL",cyan,1);
        text_draw(90,350,"NOT AVAILABLE IN THIS BUILD",muted,1);
        text_draw(90,410,"CIRCLE  BACK TO CATEGORIES",muted,1);
    }
    rect(42,654,1196,1,0x31546b);
    text_draw(58,674,"UP/DOWN SELECT     CROSS OPEN / ACTION     CIRCLE BACK     START HOME",muted,1);
    text_draw(990,674,status_line,cyan,1);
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
                if(pressed&data.BTN_LEFT){if(selected>0)selected--;}
                if(pressed&data.BTN_RIGHT){if(selected<item_count-1)selected++;}
                if((pressed&data.BTN_CROSS)||(pressed&data.BTN_DOWN)){
                    page=selected;selected=0;scroll=0;activate_page();
                }
            } else {
                if(pressed&data.BTN_UP){if(selected>0)selected--;}
                if(pressed&data.BTN_DOWN){int limit=(page==0||page==1||page==2||page==6)?entry_count:0;if(selected<limit-1)selected++;}
                if(pressed&data.BTN_LEFT||pressed&data.BTN_CIRCLE){
                    if(page==2&&(pressed&data.BTN_CIRCLE)&&strcmp(current_path,"/dev_hdd0")!=0)parent_directory();
                    else {page=-1;selected=0;set_status("CATEGORY MENU");}
                }
                if(pressed&data.BTN_CROSS){
                    if(page==0){scan_game_roots();selected=0;detail_cached_page=-9;set_status("GAME LIST REFRESHED");}
                    else if(page==1){scan_apps();selected=0;detail_cached_page=-9;set_status("APPLICATION LIST REFRESHED");}
                    else if(page==2){if(entry_count>0)open_file_entry();}
                    else if(page==6){scan_packages();selected=0;set_status("PKG LIST REFRESHED");}
                    else if(page==7){
                        if(update_is_available()){
                            set_status("DOWNLOADING UPDATE PKG");
                            if(update_download())set_status("PKG VERIFIED - OPEN XMB PACKAGE MANAGER");
                            else set_status(update_status());
                        } else {set_status("CHECKING GITHUB RELEASES");update_check();set_status(update_status());}
                    }
                    else if(page==4){theme^=1;set_status(theme?"LIGHT BLUE THEME":"DARK BLUE THEME");}
                    else if(page==5){set_status("TERMINAL NOT AVAILABLE");}
                    else if(page==3){set_status("STATUS VIEW - NO SYSTEM CHANGES");}
                }
            }
            if(pressed&data.BTN_START){page=-1;selected=0;set_status("HOME");}
        }
        draw();memcpy(rsx_canvas,canvas,cm_width*cm_height*4);
        rsxSetTransferData(cm_context,GCM_TRANSFER_LOCAL_TO_LOCAL,cm_offsets[cm_fb],cm_pitch,source_offset,cm_width*4,cm_width*4,cm_height);
        cm_screen_flip();usleep(16000);
    }
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);free(canvas);free(host);return 0;
}
