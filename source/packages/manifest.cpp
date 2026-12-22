#include "celestie/manifest.hpp"
#include <fstream>
namespace celestie {
static std::string trim(const std::string& s) {
    const std::string::size_type a=s.find_first_not_of(" \t\r\n");
    if(a==std::string::npos) return "";
    return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
bool PackageManifest::valid(std::string* reason) const {
    if(id.empty()){if(reason)*reason="Missing package id";return false;}
    if(name.empty()){if(reason)*reason="Missing package name";return false;}
    if(version.empty()){if(reason)*reason="Missing package version";return false;}
    if(publisher.empty()){if(reason)*reason="Missing publisher";return false;}
    if(type!="homebrew"){if(reason)*reason="Only homebrew packages are accepted";return false;}
    if(file.empty() || file=="." || file==".." || file.find('/')!=std::string::npos ||
       file.find('\\')!=std::string::npos) {
        if(reason)*reason="Package file must be a filename, not a path"; return false;
    }
    if(sha256.size()!=64){if(reason)*reason="SHA-256 must contain 64 hex characters";return false;}
    for(std::size_t i=0;i<sha256.size();++i) {
        const char c=sha256[i];
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F'))) {
            if(reason)*reason="SHA-256 contains a non-hexadecimal character"; return false;
        }
    }
    return true;
}
bool load_manifest(const std::string& path,PackageManifest& m,std::string* error) {
    std::ifstream in(path.c_str());
    if(!in){if(error)*error="Cannot open manifest: "+path;return false;}
    m=PackageManifest(); m.source_file=path;
    std::string line; unsigned int number=0;
    while(std::getline(in,line)) {
        ++number; line=trim(line);
        if(line.empty()||line[0]=='#'||line[0]==';') continue;
        const std::string::size_type p=line.find('=');
        if(p==std::string::npos){if(error)*error="Malformed manifest line "+std::to_string(number);return false;}
        const std::string k=trim(line.substr(0,p)),v=trim(line.substr(p+1));
        if(k=="id")m.id=v; else if(k=="name")m.name=v; else if(k=="version")m.version=v;
        else if(k=="publisher")m.publisher=v; else if(k=="type")m.type=v;
        else if(k=="file")m.file=v; else if(k=="sha256")m.sha256=v;
    }
    return m.valid(error);
}
}
