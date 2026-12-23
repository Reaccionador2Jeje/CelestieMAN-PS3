#include "update.h"
#include "version.h"
#include <ppu-types.h>
#include <sysmodule/sysmodule.h>
#include <net/net.h>
#include <http/http.h>
#include <http/https.h>
#include <ssl/ssl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define INSTALLED_VERSION CELESTI_VERSION
#define API_URL "https://api.github.com/repos/Reaccionador2Jeje/CelestieMAN-PS3/releases?per_page=1"
#define PKG_FILE "/dev_hdd0/packages/celestieman-update.pkg"
#define SUM_FILE "/dev_hdd0/packages/celestieman-update.pkg.sha256"
static char latest[32]="UNKNOWN", pkg_url[512]="", sum_url[512]="", message[96]="NOT CHECKED";
static int available=0;

typedef struct { u32 h[8]; uint64_t bits; unsigned char b[64]; size_t used; } SHA256;
static const u32 K[64]={
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static u32 rotr(u32 x,u32 n){return(x>>n)|(x<<(32-n));}
static void sha_transform(SHA256*s,const unsigned char*p){
 u32 w[64],a,b,c,d,e,f,g,h;
 for(int i=0;i<16;i++)w[i]=((u32)p[i*4]<<24)|((u32)p[i*4+1]<<16)|((u32)p[i*4+2]<<8)|p[i*4+3];
 for(int i=16;i<64;i++){u32 x=w[i-15],y=w[i-2];w[i]=(rotr(x,7)^rotr(x,18)^(x>>3))+w[i-16]+(rotr(y,17)^rotr(y,19)^(y>>10))+w[i-7];}
 a=s->h[0];b=s->h[1];c=s->h[2];d=s->h[3];e=s->h[4];f=s->h[5];g=s->h[6];h=s->h[7];
 for(int i=0;i<64;i++){u32 t=h+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^(~e&g))+K[i]+w[i],v=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&b)^(a&c)^(b&c));h=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+v;}
 s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;s->h[4]+=e;s->h[5]+=f;s->h[6]+=g;s->h[7]+=h;
}
static void sha_start(SHA256*s){u32 v[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};memcpy(s->h,v,sizeof(v));s->bits=0;s->used=0;}
static void sha_feed(SHA256*s,const unsigned char*p,size_t n){s->bits+=(uint64_t)n*8;while(n){size_t z=64-s->used;if(z>n)z=n;memcpy(s->b+s->used,p,z);s->used+=z;p+=z;n-=z;if(s->used==64){sha_transform(s,s->b);s->used=0;}}}
static void sha_finish(SHA256*s,unsigned char out[32]){s->b[s->used++]=0x80;if(s->used>56){while(s->used<64)s->b[s->used++]=0;sha_transform(s,s->b);s->used=0;}while(s->used<56)s->b[s->used++]=0;for(int i=7;i>=0;i--)s->b[s->used++]=(unsigned char)(s->bits>>(i*8));sha_transform(s,s->b);for(int i=0;i<8;i++){out[4*i]=s->h[i]>>24;out[4*i+1]=s->h[i]>>16;out[4*i+2]=s->h[i]>>8;out[4*i+3]=s->h[i];}}
static int sha_file(const char*path,char out[65]){FILE*f=fopen(path,"rb");if(!f)return 0;SHA256 s;sha_start(&s);unsigned char b[8192],d[32];size_t n;while((n=fread(b,1,sizeof(b),f)))sha_feed(&s,b,n);int ok=!ferror(f);fclose(f);if(!ok)return 0;sha_finish(&s,d);const char*h="0123456789abcdef";for(int i=0;i<32;i++){out[2*i]=h[d[i]>>4];out[2*i+1]=h[d[i]&15];}out[64]=0;return 1;}
static int load_module(sysModuleId id){s32 r=sysModuleLoad(id);return r==SYSMODULE_OK||r==SYSMODULE_ERR_DUPLICATE;}

static int parse_https_uri(const char *url,httpUri *uri,char *host,size_t host_cap,char *path,size_t path_cap){
 const char *authority,*slash,*end,*colon=NULL;size_t host_len,path_len;unsigned int port=443;
 if(!url||strncmp(url,"https://",8)!=0||!uri||!host||!path)return 0;
 authority=url+8;slash=strpbrk(authority,"/?#");end=slash?slash:authority+strlen(authority);
 host_len=(size_t)(end-authority);if(!host_len||host_len>=host_cap)return 0;
 for(const char *p=authority;p<end;p++)if(*p==':')colon=p;
 if(colon){char port_text[8];size_t n=(size_t)(end-colon-1);if(!n||n>=sizeof(port_text))return 0;memcpy(port_text,colon+1,n);port_text[n]=0;int parsed=atoi(port_text);if(parsed<1||parsed>65535)return 0;port=(unsigned int)parsed;host_len=(size_t)(colon-authority);}
 if(!host_len||host_len>=host_cap)return 0;
 memcpy(host,authority,host_len);host[host_len]=0;
 if(!slash||*slash=='#'){if(path_cap<2)return 0;path[0]='/';path[1]=0;}
 else if(*slash=='?'){int n=snprintf(path,path_cap,"/%s",slash);if(n<0||(size_t)n>=path_cap)return 0;}
 else{const char *fragment=strchr(slash,'#');path_len=fragment?(size_t)(fragment-slash):strlen(slash);if(path_len+1>path_cap)return 0;memcpy(path,slash,path_len);path[path_len]=0;}
 uri->scheme="https";uri->hostname=host;uri->username=NULL;uri->password=NULL;uri->path=path;uri->port=port;return 1;
}

static int https_get(const char*url,FILE*file,char*mem,size_t cap){
 int net=0,http=0,ssl=0,https=0,ok=0;void *hp=NULL,*sp=NULL,*cert=NULL,*up=NULL;
 httpClientId client=0;httpTransId trans=0;httpUri uri;char host[256],path[1024];s32 cert_size=0;httpsData ca;char buf[8192];size_t total=0;int code=0;
 if(!load_module(SYSMODULE_NET)||!load_module(SYSMODULE_HTTP)||!load_module(SYSMODULE_SSL)||!load_module(SYSMODULE_HTTPS))goto done;
 if(netInitialize()<0)goto done;net=1;
 hp=malloc(0x10000);sp=malloc(0x40000);if(!hp||!sp)goto done;
 if(httpInit(hp,0x10000)<0)goto done;http=1;
 if(sslInit(sp,0x40000)<0)goto done;ssl=1;
 if(sslCertificateLoader(SSL_LOAD_CERT_ALL,NULL,0,(u32*)&cert_size)<0||cert_size<=0)goto done;
 cert=malloc(cert_size);if(!cert||sslCertificateLoader(SSL_LOAD_CERT_ALL,(char*)cert,(u32)cert_size,NULL)<0)goto done;
 ca.ptr=(char*)cert;ca.size=(u32)cert_size;if(httpsInit(1,&ca)<0)goto done;https=1;
 if(httpCreateClient(&client)<0)goto done;
 httpClientSetAutoRedirect(client,1);httpClientSetKeepAlive(client,0);
 httpClientSetRecvTimeout(client,30000000);httpClientSetConnTimeout(client,30000000);
 httpClientSetUserAgent(client,"CelestieMan-MOD/" CELESTI_VERSION " PS3");
 if(!parse_https_uri(url,&uri,host,sizeof(host),path,sizeof(path)))goto done;
 if(httpCreateTransaction(&trans,client,HTTP_METHOD_GET,&uri)<0||httpSendRequest(trans,NULL,0,NULL)<0)goto done;
 if(httpResponseGetStatusCode(trans,&code)<0||code!=HTTP_STATUS_CODE_OK)goto done;
 for(;;){u32 n=0;s32 r=httpRecvResponse(trans,buf,sizeof(buf),&n);if(r>0)goto done;if(!n)break;
  if(file&&fwrite(buf,1,n,file)!=n)goto done;
  if(mem){if(total+n>=cap)goto done;memcpy(mem+total,buf,n);}total+=n;
 }
 if(mem&&cap)mem[total]=0;ok=1;
done:
 if(trans)httpDestroyTransaction(trans);if(client)httpDestroyClient(client);
 if(https)httpsEnd();if(ssl)sslEnd();if(http)httpEnd();if(net)netDeinitialize();
 if(up)free(up);if(cert)free(cert);if(sp)free(sp);if(hp)free(hp);return ok;
}
static const char *json_key_value(const char *base,const char *key){
 char needle[80];snprintf(needle,sizeof(needle),"\"%s\"",key);
 const char *p=base;
 while((p=strstr(p,needle))!=NULL){
  p+=strlen(needle);while(*p==' '||*p=='\\t'||*p=='\\r'||*p=='\\n')p++;
  if(*p!=':')continue;p++;while(*p==' '||*p=='\\t'||*p=='\\r'||*p=='\\n')p++;
  if(*p=='\"')return p+1;
 }
 return NULL;
}
static int json_string(const char*base,const char*key,char*out,size_t cap){
 const char*p=json_key_value(base,key);if(!p||!cap)return 0;size_t i=0;
 while(*p&&*p!='\"'&&i+1<cap){if(*p=='\\\\'&&p[1])p++;out[i++]=*p++;}
 out[i]=0;return i>0;
}
static int json_asset_url(const char*json,const char*asset,char*out,size_t cap){
 const char*p=json;char name[128];
 while((p=json_key_value(p,"name"))!=NULL){
  const char *after=p;size_t n=0;while(*after&&*after!='\"'&&n+1<sizeof(name)){if(*after=='\\\\'&&after[1])after++;name[n++]=*after++;}
  name[n]=0;if(!strcmp(name,asset))return json_string(p,"browser_download_url",out,cap);
  p=after;
 }
 return 0;
}
static int compare_versions(const char *a,const char *b){
 unsigned long av[3]={0,0,0},bv[3]={0,0,0};const char *ap=a,*bp=b,*as=NULL,*bs=NULL;
 for(int i=0;i<3;i++){
  if(*ap<'0'||*ap>'9'||*bp<'0'||*bp>'9')return strcmp(a,b);
  av[i]=strtoul(ap,(char**)&ap,10);bv[i]=strtoul(bp,(char**)&bp,10);
  if(i<2){if(*ap!='.'||*bp!='.')return strcmp(a,b);ap++;bp++;}
 }
 as=ap;bs=bp;
 for(int i=0;i<3;i++)if(av[i]!=bv[i])return av[i]>bv[i]?1:-1;
 if(!*as&&*bs)return 1;
 if(*as&&!*bs)return -1;
 return strcmp(as,bs);
}
int update_check(void){
 available=0;latest[0]=pkg_url[0]=sum_url[0]=0;char*j=(char*)malloc(131072);if(!j){strcpy(message,"OUT OF MEMORY");return 0;}
 if(!https_get(API_URL,NULL,j,131072)){free(j);strcpy(message,"GITHUB CONNECTION FAILED");return 0;}
 if(!json_string(j,"tag_name",latest,sizeof(latest))){free(j);strcpy(message,"NO RELEASE FOUND");return 0;}
 json_asset_url(j,"celestieman.pkg",pkg_url,sizeof(pkg_url));
 json_asset_url(j,"celestieman.pkg.sha256",sum_url,sizeof(sum_url));free(j);
 if(!pkg_url[0]||!sum_url[0]){strcpy(message,"RELEASE HAS NO PS3 PKG");return 0;}
 const char*v=latest[0]=='v'?latest+1:latest;
 if(compare_versions(v,INSTALLED_VERSION)<=0){snprintf(message,sizeof(message),"ALREADY UP TO DATE (%s)",latest);return 1;}
 available=1;snprintf(message,sizeof(message),"UPDATE AVAILABLE: %s",latest);return 1;
}
int update_download(void){
 if(!available){strcpy(message,"CHECK FOR UPDATES FIRST");return 0;}
 FILE*f=fopen(PKG_FILE,"wb");if(!f){strcpy(message,"CANNOT OPEN /DEV_HDD0/PACKAGES");return 0;}
 int ok=https_get(pkg_url,f,NULL,0);if(fclose(f))ok=0;
 if(!ok){remove(PKG_FILE);strcpy(message,"PKG DOWNLOAD FAILED");return 0;}
 f=fopen(SUM_FILE,"wb");if(!f){remove(PKG_FILE);strcpy(message,"CHECKSUM SAVE FAILED");return 0;}
 ok=https_get(sum_url,f,NULL,0);if(fclose(f))ok=0;
 if(!ok){remove(PKG_FILE);remove(SUM_FILE);strcpy(message,"CHECKSUM DOWNLOAD FAILED");return 0;}
 char actual[65],expected[96];f=fopen(SUM_FILE,"rb");if(!f){remove(PKG_FILE);strcpy(message,"CHECKSUM READ FAILED");return 0;}
 size_t n=fread(expected,1,sizeof(expected)-1,f);fclose(f);expected[n]=0;
 if(!sha_file(PKG_FILE,actual)){remove(PKG_FILE);strcpy(message,"HASH CALCULATION FAILED");return 0;}
 for(int i=0;i<64;i++)if(expected[i]>='A'&&expected[i]<='F')expected[i]+=32;
 if(strncmp(actual,expected,64)){remove(PKG_FILE);strcpy(message,"CHECKSUM MISMATCH - PKG REMOVED");return 0;}
 strcpy(message,"PKG VERIFIED - READY IN XMB PACKAGE MANAGER");return 1;
}
int update_is_available(void){return available;}
const char*update_latest_version(void){return latest[0]?latest:"LATEST VERSION UNKNOWN";}
const char*update_status(void){return message;}

const char *update_installed_version(void){return INSTALLED_VERSION;}
