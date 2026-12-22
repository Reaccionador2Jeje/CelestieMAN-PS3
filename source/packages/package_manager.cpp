#include "celestie/package_manager.hpp"
#include <cstdio>
#include <fstream>
#include <stdint.h>
#include <sys/stat.h>
#include <vector>

namespace celestie {
namespace {
static const uint32_t K[64] = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
static uint32_t rr(uint32_t x,unsigned n){return (x>>n)|(x<<(32-n));}
class Sha256 {
    uint32_t h[8]; uint64_t bits; unsigned used; unsigned char block[64];
    void transform(const unsigned char* b) {
        uint32_t w[64];
        for(unsigned i=0;i<16;++i) w[i]=(uint32_t(b[i*4])<<24)|(uint32_t(b[i*4+1])<<16)|(uint32_t(b[i*4+2])<<8)|b[i*4+3];
        for(unsigned i=16;i<64;++i){uint32_t a=rr(w[i-15],7)^rr(w[i-15],18)^(w[i-15]>>3);uint32_t z=rr(w[i-2],17)^rr(w[i-2],19)^(w[i-2]>>10);w[i]=w[i-16]+a+w[i-7]+z;}
        uint32_t a=h[0],b0=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],x=h[7];
        for(unsigned i=0;i<64;++i){uint32_t s1=rr(e,6)^rr(e,11)^rr(e,25),ch=(e&f)^(~e&g),t1=x+s1+ch+K[i]+w[i];uint32_t s0=rr(a,2)^rr(a,13)^rr(a,22),maj=(a&b0)^(a&c)^(b0&c),t2=s0+maj;x=g;g=f;f=e;e=d+t1;d=c;c=b0;b0=a;a=t1+t2;}
        h[0]+=a;h[1]+=b0;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=x;
    }
public:
    Sha256():bits(0),used(0){const uint32_t init[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};for(int i=0;i<8;++i)h[i]=init[i];}
    void update(const unsigned char* p,std::size_t n){bits+=uint64_t(n)*8;while(n){unsigned take=64-used;if(take>n)take=unsigned(n);for(unsigned i=0;i<take;++i)block[used+i]=p[i];used+=take;p+=take;n-=take;if(used==64){transform(block);used=0;}}}
    std::string finish(){uint64_t total=bits;unsigned char one=0x80;update(&one,1);unsigned char zero=0;while(used!=56)update(&zero,1);unsigned char len[8];for(int i=0;i<8;++i)len[7-i]=static_cast<unsigned char>(total>>(i*8));update(len,8);static const char* hex="0123456789abcdef";std::string out;for(int i=0;i<8;++i)for(int j=7;j>=0;--j){unsigned v=(h[i]>>(j*4))&15;out+=hex[v];}return out;}
};
static bool hash_file(const std::string& path,std::string& hash,std::string* error){
    std::ifstream in(path.c_str(),std::ios::binary);if(!in){if(error)*error="Cannot open package payload: "+path;return false;}
    Sha256 sha;char buffer[32768];while(in){in.read(buffer,sizeof(buffer));std::streamsize n=in.gcount();if(n>0)sha.update(reinterpret_cast<const unsigned char*>(buffer),std::size_t(n));}
    if(!in.eof()){if(error)*error="Error while reading package payload";return false;}hash=sha.finish();return true;
}
static bool regular_file(const std::string& p){struct stat s;return stat(p.c_str(),&s)==0&&S_ISREG(s.st_mode);}
static bool make_dir(const std::string& p){struct stat s;if(stat(p.c_str(),&s)==0)return S_ISDIR(s.st_mode);return mkdir(p.c_str(),0755)==0;}
}
PackageManager::PackageManager(const std::string& inbox):inbox_(inbox){}
bool PackageManager::verify(const CatalogItem& item,std::string* error) const {
    if(!item.manifest.valid(error))return false;
    if(!regular_file(item.package_path)){if(error)*error="Package payload is missing: "+item.package_path;return false;}
    std::string actual;if(!hash_file(item.package_path,actual,error))return false;
    if(actual!=item.manifest.sha256){if(error)*error="SHA-256 mismatch for "+item.manifest.name;return false;}
    return true;
}
bool PackageManager::stage(const CatalogItem& item,std::string* destination,std::string* error) const {
    if(!verify(item,error))return false;
    if(!make_dir(inbox_)){if(error)*error="Cannot create package inbox: "+inbox_;return false;}
    const std::string target=inbox_+"/"+item.manifest.file;
    if(regular_file(target)){if(error)*error="A file with that name is already staged: "+target;return false;}
    std::ifstream in(item.package_path.c_str(),std::ios::binary);
    std::ofstream out(target.c_str(),std::ios::binary|std::ios::out|std::ios::trunc);
    if(!in||!out){if(error)*error="Cannot open source or destination while staging";return false;}
    char buffer[32768];while(in){in.read(buffer,sizeof(buffer));std::streamsize n=in.gcount();if(n>0)out.write(buffer,n);}
    out.close();
    if(!in.eof()||!out){std::remove(target.c_str());if(error)*error="Package copy failed; incomplete file removed";return false;}
    std::string copied;if(!hash_file(target,copied,error)||copied!=item.manifest.sha256){std::remove(target.c_str());if(error&&error->empty())*error="Staged copy failed SHA-256 verification";return false;}
    if(destination)*destination=target;return true;
}
}
