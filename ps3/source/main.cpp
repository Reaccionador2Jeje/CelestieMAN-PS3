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
static const char *items[]={"GAME CENTER","APPLICATIONS","FILE MANAGER","SYSTEM STATUS","SETTINGS","TOOLS","PACKAGE CENTER","UPDATES","PLUGIN MANAGER"};
static const int item_count=9;

struct Entry { char name[96]; int directory; unsigned long size; };
static Entry entries[64];
static int entry_count=0;
static int sort_mode=0, show_details=1, package_valid=-1;
static int game_count=0, app_count=0, package_count=0, plugin_count=0;
static void upper_copy(char *dst,const char *src,int cap);
static int detail_cached_page=-9, detail_cached_index=-9;
static const char *game_roots[]={"/dev_hdd0/GAMES","/dev_hdd0/GAMEZ","/dev_hdd0/PS3ISO","/dev_usb000/GAMES","/dev_usb000/GAMEZ","/dev_usb000/PS3ISO","/dev_usb001/GAMES","/dev_usb001/GAMEZ","/dev_usb001/PS3ISO","/dev_bdvd"};
static const char *app_roots[]={"/dev_hdd0/game","/dev_usb000/game","/dev_usb001/game"};
static const char *package_roots[]={"/dev_hdd0/packages","/dev_usb000/packages","/dev_usb001/packages"};
static const char *plugin_roots[]={"/dev_hdd0/plugins","/dev_usb000/plugins","/dev_usb001/plugins"};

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
static int has_iso_extension(const char *n);
static void load_selected_metadata(void) {
    if(detail_cached_page==page&&detail_cached_index==selected)return;
    detail_cached_page=page; detail_cached_index=selected;
    detail_valid=0;strcpy(detail_title,"NO METADATA");strcpy(detail_id,"UNKNOWN");strcpy(detail_version,"UNKNOWN");
    if(selected<0||selected>=entry_count)return;
    if(page==0&&!entries[selected].directory&&has_iso_extension(entries[selected].name)){strcpy(detail_title,"PS3 ISO IMAGE");strcpy(detail_id,"DISC IMAGE");snprintf(detail_version,sizeof(detail_version),"%lu BYTES",entries[selected].size);detail_valid=1;return;}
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
    scale=sx<sy?sx:sy; if(scale<2)scale=2;
    while(*s){const unsigned char *g=glyph(*s++);for(int row=0;row<7;row++)for(int col=0;col<5;col++)if(g[row]&(1<<(4-col)))rect(x+col*scale,y+row*scale,scale,scale,color);x+=6*scale;}
}
static void upper_copy(char *dst,const char *src,int cap) {
    int i=0; for(;src[i]&&i<cap-1;i++){char c=src[i];dst[i]=(c>='a'&&c<='z')?c-32:c;} dst[i]=0;
}
static int is_dot_entry(const char *n){return !strcmp(n,".")||!strcmp(n,"..");}
static int has_iso_extension(const char *n);
static int has_iso_extension(const char *n){size_t z=strlen(n);if(z<4)return 0;char ext[5];upper_copy(ext,n+z-4,sizeof(ext));return !strcmp(ext,".ISO");}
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
            struct stat st; if(stat(full,&st)!=0)continue;
            int isdir=S_ISDIR(st.st_mode);if(!isdir&&!has_iso_extension(de->d_name))continue;
            game_count++;
            if(entry_count<64)add_entry(de->d_name,isdir,(unsigned long)st.st_size);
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
    app_count=entry_count;
}
static int has_sprx_extension(const char *name) { size_t n=strlen(name);if(n<5)return 0;char ext[6];upper_copy(ext,name+n-5,sizeof(ext));return !strcmp(ext,".SPRX"); }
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
    package_count=entry_count;
}

static void scan_plugins(void) {
    entry_count=0;
    for(unsigned int r=0;r<sizeof(plugin_roots)/sizeof(plugin_roots[0]);r++){
        DIR*d=opendir(plugin_roots[r]);if(!d)continue;struct dirent*de;
        while((de=readdir(d))!=NULL){
            if(is_dot_entry(de->d_name)||!has_sprx_extension(de->d_name))continue;
            char full[512];int n=snprintf(full,sizeof(full),"%s/%s",plugin_roots[r],de->d_name);
            if(n<=0||(size_t)n>=sizeof(full))continue;
            struct stat st;if(stat(full,&st)!=0||!S_ISREG(st.st_mode))continue;
            add_entry(de->d_name,0,(unsigned long)st.st_size);
        }
        closedir(d);
    }
    plugin_count=entry_count;
}

static void sort_entries(void) {
    for(int i=1;i<entry_count;i++){
        Entry value=entries[i];int j=i-1;
        while(j>=0){
            int cmp=strcmp(entries[j].name,value.name);
            if(sort_mode)cmp=-cmp;
            if(cmp<=0)break;
            entries[j+1]=entries[j];j--;
        }
        entries[j+1]=value;
    }
}
static int validate_selected_package(void) {
    if(selected<0||selected>=entry_count||!has_pkg_extension(entries[selected].name))return 0;
    for(unsigned int r=0;r<sizeof(package_roots)/sizeof(package_roots[0]);r++){
        DIR*d=opendir(package_roots[r]);if(!d)continue;struct dirent*de;int found=0;
        while((de=readdir(d))!=NULL){char upper[96];upper_copy(upper,de->d_name,sizeof(upper));if(strcmp(upper,entries[selected].name))continue;
            char path[512];int n=snprintf(path,sizeof(path),"%s/%s",package_roots[r],de->d_name);
            if(n>0&&(size_t)n<sizeof(path)){FILE*fp=fopen(path,"rb");if(fp){unsigned char magic[4];size_t got=fread(magic,1,4,fp);fclose(fp);package_valid=(got==4&&magic[0]==0x7f&&magic[1]=='P'&&magic[2]=='K'&&magic[3]=='G');found=1;}}
            break;
        }
        closedir(d);if(found)return package_valid;
    }
    package_valid=0;return 0;
}
static void draw_circle(int cx,int cy,int radius,unsigned int color) {
    for(int y=-radius;y<=radius;y++)for(int x=-radius;x<=radius;x++)if(x*x+y*y<=radius*radius)rect(cx+x,cy+y,1,1,color);
}
static void draw_category_icon(int x,int y,int kind,int active) {
    unsigned int color=active?0x70dfff:0x7192a8;
    draw_circle(x,y,22,active?0x174d69:0x142b3b);
    if(kind==0){rect(x-10,y-8,20,16,color);rect(x-6,y-12,12,4,color);rect(x-4,y-4,8,8,0x102338);}
    else if(kind==1){rect(x-10,y-11,20,22,color);rect(x-6,y-7,12,2,0x102338);rect(x-6,y-2,12,2,0x102338);rect(x-6,y+3,8,2,0x102338);}
    else if(kind==2){rect(x-11,y-8,22,16,color);rect(x-7,y-12,9,4,color);rect(x-7,y-4,14,2,0x102338);}
    else if(kind==3){draw_circle(x,y,12,color);draw_circle(x,y,5,0x102338);}
    else if(kind==4){draw_circle(x,y,10,color);draw_circle(x,y,4,0x102338);rect(x-2,y-15,4,5,color);rect(x-2,y+10,4,5,color);rect(x-15,y-2,5,4,color);rect(x+10,y-2,5,4,color);}
    else if(kind==5){rect(x-10,y-10,20,20,color);rect(x-5,y-5,10,10,0x102338);}
    else if(kind==6){rect(x-11,y-12,22,24,color);rect(x-7,y-7,14,3,0x102338);rect(x-7,y-1,14,3,0x102338);rect(x-7,y+5,9,3,0x102338);}
    else {rect(x-10,y-10,20,20,color);rect(x-2,y-7,4,14,0x102338);rect(x-7,y-2,14,4,0x102338);}
}

static void load_settings(void) {
    FILE*f=fopen("/dev_hdd0/CelestieMan/settings.ini","r");if(!f)return;
    int t=0,s=0,d=1;
    if(fscanf(f,"%d %d %d",&t,&s,&d)==3){if(t>=0&&t<=2)theme=t;if(s==0||s==1)sort_mode=s;show_details=d?1:0;}
    fclose(f);
}
static void save_settings(void) {
    mkdir("/dev_hdd0/CelestieMan",0777);
    FILE*f=fopen("/dev_hdd0/CelestieMan/settings.ini","w");if(!f)return;
    fprintf(f,"%d %d %d\n",theme,sort_mode,show_details);fclose(f);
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
    else if(page==8){scan_plugins();selected=0;scroll=0;set_status("INSTALLED SPRX PLUGINS");}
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
    const unsigned int bg=theme==0?0x07131f:(theme==1?0x10202c:0x151b28);
    const unsigned int panel=theme==0?0x10283a:(theme==1?0x1b3443:0x292b3d);
    const unsigned int cyan=0x62d7ff, muted=0xb0c4d0, white=0xf4f8fc;
    const int active=(page<0?selected:page);
    const int cat_x[9]={70,212,354,496,638,780,922,1064,1206};
    const char *cat_short[9]={"GAMES","APPS","FILES","SYSTEM","SETTINGS","TOOLS","PKG","UPDATE","PLUGINS"};
    rect(0,0,1280,720,bg);
    /* Soft horizontal bands recreate the calm blue XMB background without copying Sony assets. */
    for(int y=0;y<720;y+=4){unsigned int shade=(unsigned int)(y/4);unsigned int base=theme==2?0x1b2232:0x081725;rect(0,y,1280,4,base+(shade%9)*0x000101);}
    rect(0,0,1280,82,0x07121e);
    text_draw(54,20,"CELESTIEMAN MOD",white,2);
    text_draw(55,48,"GAMEOS  /  HOME BREW MANAGEMENT",muted,1);
    text_draw(1030,28,"PLAYSTATION 3",muted,1);
    rect(0,80,1280,2,0x315a70);

    for(int i=0;i<item_count;i++){
        int x=cat_x[i],is_active=(active==i);
        draw_category_icon(x,122,i,is_active);
        text_draw(x-38,157,cat_short[i],is_active?white:muted,1);
        if(is_active)rect(x-48,176,96,3,cyan);
    }
    if(page==-1){
        rect(54,218,1172,390,panel);
        text_draw(92,258,"WELCOME BACK",cyan,2);
        text_draw(92,310,"YOUR PLAYSTATION 3",white,2);
        text_draw(92,365,"Choose a section above to manage games, homebrew and files.",muted,1);
        text_draw(92,414,"GAME LIBRARY",cyan,1);
        char line[96];snprintf(line,sizeof(line),"GAMES FOUND: %d",game_count);text_draw(92,448,line,white,1);
        snprintf(line,sizeof(line),"INSTALLED APPS: %d",app_count);text_draw(92,480,line,muted,1);
        snprintf(line,sizeof(line),"PKG FILES: %d",package_count);text_draw(92,512,line,muted,1);
        text_draw(690,414,"QUICK ACCESS",cyan,1);
        text_draw(690,448,"GAME CENTER       Browse local game folders",white,1);
        text_draw(690,480,"PACKAGE CENTER    Inspect local PKG files",white,1);
        text_draw(690,512,"FILE MANAGER      Browse HDD and USB storage",white,1);
        text_draw(690,544,"SOFTWARE UPDATE   Check the GitHub release",white,1);
        text_draw(92,560,"CROSS OPEN SECTION     LEFT / RIGHT CHANGE CATEGORY",0x7eb4ca,1);
    } else {
        rect(48,218,1184,390,panel);
        text_draw(82,244,items[page],cyan,2);
        text_draw(82,278,"CELESTIEMAN CONTROL CENTER",muted,1);
        if(page==0){
            char count[64];snprintf(count,sizeof(count),"LOCAL GAME FOLDERS: %d",game_count);text_draw(82,312,count,white,1);
            draw_list(92,352,7);load_selected_metadata();
            if(show_details){
                rect(730,310,460,254,theme==2?0x34364a:0x142f42);
                text_draw(760,338,"GAME INFORMATION",cyan,1);
                text_draw(760,382,detail_title,white,2);
                text_draw(760,420,detail_id,muted,1);
                text_draw(760,450,detail_version,muted,1);
                text_draw(760,500,"CROSS  RESCAN LIBRARY",white,1);
                text_draw(760,528,sort_mode?"SQUARE  SORT: Z - A":"SQUARE  SORT: A - Z",muted,1);
            }
        } else if(page==1){
            text_draw(82,312,"INSTALLED GAMEOS APPLICATIONS",white,1);draw_list(92,352,7);load_selected_metadata();
            if(show_details){rect(730,310,460,254,theme==2?0x34364a:0x142f42);text_draw(760,338,"APPLICATION DETAILS",cyan,1);text_draw(760,382,detail_title,white,2);text_draw(760,420,detail_id,muted,1);text_draw(760,450,detail_version,muted,1);text_draw(760,520,"SQUARE  CHANGE SORT ORDER",muted,1);}
        } else if(page==2){
            text_draw(82,312,current_path,cyan,1);draw_list(92,352,8);
            if(show_details&&entry_count>0&&selected<entry_count){rect(730,310,460,254,theme==2?0x34364a:0x142f42);text_draw(760,338,"SELECTED ITEM",cyan,1);text_draw(760,382,entries[selected].name,white,2);char size[64];snprintf(size,sizeof(size),"SIZE: %lu BYTES",entries[selected].size);text_draw(760,424,size,muted,1);text_draw(760,500,"CROSS  OPEN FOLDER",white,1);text_draw(760,528,"CIRCLE  PARENT DIRECTORY",muted,1);}
        } else if(page==6){
            text_draw(82,312,"LOCAL PLAYSTATION PACKAGE FILES",white,1);draw_list(92,352,8);
            if(show_details){rect(730,310,460,254,theme==2?0x34364a:0x142f42);text_draw(760,338,"PACKAGE INSPECTOR",cyan,1);
                if(entry_count>0&&selected<entry_count){text_draw(760,382,entries[selected].name,white,1);char size[64];snprintf(size,sizeof(size),"SIZE: %lu BYTES",entries[selected].size);text_draw(760,416,size,muted,1);text_draw(760,454,package_valid<0?"CROSS  REFRESH LIST":(package_valid?"PKG HEADER: VALID":"PKG HEADER: INVALID"),package_valid==0?0xffa080:muted,1);text_draw(760,500,"TRIANGLE  INSPECT SELECTED PKG",white,1);}
                text_draw(760,536,"INSTALL WITH XMB PACKAGE MANAGER",cyan,1);
            }
        } else if(page==8){
            text_draw(82,312,"LOCAL SPRX PLUGINS",white,1);draw_list(92,352,8);
            if(show_details&&entry_count>0&&selected<entry_count){rect(730,310,460,254,theme==2?0x34364a:0x142f42);text_draw(760,338,"PLUGIN INFORMATION",cyan,1);text_draw(760,382,entries[selected].name,white,2);char size[64];snprintf(size,sizeof(size),"SIZE: %lu BYTES",entries[selected].size);text_draw(760,424,size,muted,1);text_draw(760,486,"READ-ONLY PLUGIN VIEWER",muted,1);}
            text_draw(760,536,"NO PLUGINS ARE LOADED OR MODIFIED",cyan,1);
        } else if(page==7){
            char installed[64];snprintf(installed,sizeof(installed),"INSTALLED VERSION: %s",update_installed_version());text_draw(90,330,installed,muted,1);text_draw(90,374,update_latest_version(),cyan,2);text_draw(90,418,update_status(),white,1);
            text_draw(90,482,update_is_available()?"CROSS  DOWNLOAD AND VERIFY UPDATE":"CROSS  CHECK FOR UPDATES",white,1);
            text_draw(90,526,"VERIFIED PKG IS SAVED IN /DEV_HDD0/PACKAGES",muted,1);
        } else if(page==3){
            text_draw(90,330,"DISPLAY: ACTIVE",white,1);text_draw(90,370,"CONTROLLER: DUALSHOCK INPUT",muted,1);text_draw(90,410,"HOMEBREW: PS3HEN REQUIRED",muted,1);
            char status[80];snprintf(status,sizeof(status),"GAME FOLDERS: %d",game_count);text_draw(90,460,status,cyan,1);text_draw(90,500,"CROSS  REFRESH LIBRARY COUNTS",white,1);
        } else if(page==4){
            text_draw(90,330,"INTERFACE APPEARANCE",cyan,1);text_draw(90,378,theme==0?"THEME: MIDNIGHT BLUE":(theme==1?"THEME: SLATE":"THEME: PURPLE NIGHT"),white,2);
            text_draw(90,440,"CROSS  CYCLE COLOUR THEME",white,1);text_draw(90,480,"TRIANGLE  SHOW / HIDE DETAIL PANELS",muted,1);
        } else if(page==5){
            text_draw(90,330,"LIBRARY TOOLS",cyan,1);text_draw(90,378,"CROSS      RESCAN GAMES + APPLICATIONS",white,1);text_draw(90,418,"SQUARE     REFRESH LOCAL PKG LIST",white,1);text_draw(90,458,"TRIANGLE   CHECK SOFTWARE UPDATE",white,1);
            text_draw(90,518,"TOOLS RUN LOCAL SCANS; THEY DO NOT MODIFY GAME DATA.",muted,1);
        }
    }
    rect(48,638,1184,1,0x31546b);
    text_draw(62,660,"UP/DOWN SELECT  CROSS ACTION  SQUARE SORT  TRIANGLE INFO",muted,1);
    text_draw(62,688,"CIRCLE BACK  L1 HDD  R1 USB0  L2 USB1  R2 DISC  START HOME",muted,1);
    text_draw(1000,660,status_line,cyan,1);
    text_draw(1000,688,"XMB STYLE  /  CELESTIEMAN",muted,1);
}
int main(void) {
    padInfo pads; padData data; u32 previous=0;
    void *host=memalign(1024*1024,CELESTIE_HOST_SIZE);if(!host)return 1;
    if(cm_screen_init(host,CELESTIE_HOST_SIZE)!=0){free(host);return 4;}
    rsx_canvas=(unsigned int*)rsxMemalign(64,cm_width*cm_height*4);if(!rsx_canvas)return 2;
    u32 source_offset=0;if(rsxAddressToOffset(rsx_canvas,&source_offset)!=0){free(host);return 5;}
    canvas=(unsigned int*)malloc(cm_width*cm_height*4);if(!canvas)return 3;
    int pad_ready=(ioPadInit(7)==0);load_settings();if(!pad_ready)set_status("CONTROLLER INIT FAILED");sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0,exit_callback,NULL);
    while(running){
        sysUtilCheckCallback();if(pad_ready)ioPadGetInfo(&pads);
        for(int i=0;i<MAX_PADS;i++)if(pad_ready&&pads.status[i]&&ioPadGetData(i,&data)==0){
            u32 now=data.BTN_UP|data.BTN_DOWN|data.BTN_LEFT|data.BTN_RIGHT|data.BTN_CROSS|data.BTN_CIRCLE|data.BTN_START|data.BTN_SQUARE|data.BTN_TRIANGLE|data.BTN_L1|data.BTN_R1|data.BTN_L2|data.BTN_R2;
            u32 pressed=now&~previous;previous=now;
            if(page==-1){
                if(pressed&data.BTN_LEFT){if(selected>0)selected--;}
                if(pressed&data.BTN_RIGHT){if(selected<item_count-1)selected++;}
                if((pressed&data.BTN_CROSS)||(pressed&data.BTN_DOWN)){
                    page=selected;selected=0;scroll=0;activate_page();
                }
            } else {
                if(pressed&data.BTN_UP){if(selected>0)selected--;}
                if(pressed&data.BTN_DOWN){int limit=(page==0||page==1||page==2||page==6||page==8)?entry_count:0;if(selected<limit-1)selected++;}
                if(pressed&data.BTN_LEFT||pressed&data.BTN_CIRCLE){
                    if(page==2&&(pressed&data.BTN_CIRCLE)&&strcmp(current_path,"/dev_hdd0")!=0)parent_directory();
                    else {page=-1;selected=0;set_status("CATEGORY MENU");}
                }
                if(pressed&data.BTN_SQUARE){
                    if(page==0||page==1||page==2||page==6||page==8){
                        sort_mode^=1;sort_entries();selected=0;package_valid=-1;detail_cached_page=-9;save_settings();
                        set_status(sort_mode?"SORTED Z TO A":"SORTED A TO Z");
                    } else if(page==5){scan_packages();selected=0;set_status("PACKAGE LIST REFRESHED");}
                }
                if(pressed&data.BTN_TRIANGLE){
                    if(page==6){if(validate_selected_package())set_status("PKG HEADER VALID");else set_status("PKG HEADER INVALID OR UNREADABLE");}
                    else if(page==4||page==0||page==1||page==2||page==8){show_details^=1;save_settings();set_status(show_details?"DETAIL PANELS SHOWN":"DETAIL PANELS HIDDEN");}
                    else if(page==5){update_check();set_status(update_status());}
                }
                if(page==2&&(pressed&data.BTN_L1)){strcpy(current_path,"/dev_hdd0");scan_directory(current_path,0);selected=0;set_status("HDD0 ROOT");}
                if(page==2&&(pressed&data.BTN_R1)){strcpy(current_path,"/dev_usb000");scan_directory(current_path,0);selected=0;set_status("USB000 ROOT");}
                if(page==2&&(pressed&data.BTN_L2)){strcpy(current_path,"/dev_usb001");scan_directory(current_path,0);selected=0;set_status("USB001 ROOT");}
                if(page==2&&(pressed&data.BTN_R2)){strcpy(current_path,"/dev_bdvd");scan_directory(current_path,0);selected=0;set_status("DISC ROOT");}
                if(pressed&data.BTN_CROSS){
                    if(page==0){scan_game_roots();selected=0;detail_cached_page=-9;set_status("GAME LIST REFRESHED");}
                    else if(page==1){scan_apps();selected=0;detail_cached_page=-9;set_status("APPLICATION LIST REFRESHED");}
                    else if(page==2){if(entry_count>0)open_file_entry();}
                    else if(page==6){scan_packages();selected=0;package_valid=-1;detail_cached_page=-9;set_status("PKG LIST REFRESHED");}
                    else if(page==8){scan_plugins();selected=0;detail_cached_page=-9;set_status("PLUGIN LIST REFRESHED");}
                    else if(page==7){
                        if(update_is_available()){
                            set_status("DOWNLOADING UPDATE PKG");
                            if(update_download())set_status("PKG VERIFIED - OPEN XMB PACKAGE MANAGER");
                            else set_status(update_status());
                        } else {set_status("CHECKING GITHUB RELEASES");update_check();set_status(update_status());}
                    }
                    else if(page==4){theme=(theme+1)%3;save_settings();set_status(theme==0?"MIDNIGHT BLUE":(theme==1?"SLATE THEME":"PURPLE NIGHT"));}
                    else if(page==5){scan_game_roots();int games=game_count;scan_apps();int apps=app_count;scan_packages();int pkgs=package_count;char summary[72];snprintf(summary,sizeof(summary),"SCANNED: %d GAMES / %d APPS / %d PKGS",games,apps,pkgs);set_status(summary);}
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
