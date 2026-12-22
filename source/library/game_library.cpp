#include "celestie/game_library.hpp"
#include <dirent.h>
#include <sys/stat.h>
#include <fstream>
namespace celestie {
static bool is_dir(const std::string& p) {
    struct stat s; return stat(p.c_str(),&s)==0 && S_ISDIR(s.st_mode);
}
static std::string join(const std::string& a,const std::string& b) {
    return !a.empty() && a[a.size()-1]=='/' ? a+b : a+"/"+b;
}
static std::string trim(const std::string& s) {
    const std::string::size_type a=s.find_first_not_of(" \t\r\n");
    if(a==std::string::npos) return "";
    return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
static void metadata(const std::string& dir,LibraryEntry& e) {
    std::ifstream f(join(dir,"celestie.ini").c_str()); std::string line;
    while(std::getline(f,line)) {
        if(line.empty() || line[0]=='#' || line[0]==';') continue;
        const std::string::size_type p=line.find('=');
        if(p==std::string::npos) continue;
        const std::string k=trim(line.substr(0,p)),v=trim(line.substr(p+1));
        if(k=="name") e.name=v; else if(k=="title_id") e.title_id=v;
        else if(k=="category") e.category=v; else if(k=="version") e.version=v;
    }
}
bool GameLibrary::scan(const std::string& root,std::string* error) {
    entries_.clear();
    if(!is_dir(root)) { if(error)*error="Library directory does not exist: "+root; return false; }
    DIR* d=opendir(root.c_str());
    if(!d) { if(error)*error="Cannot open library directory: "+root; return false; }
    struct dirent* item=0;
    while((item=readdir(d))!=0) {
        const std::string n(item->d_name);
        if(n=="." || n=="..") continue;
        const std::string full=join(root,n);
        if(!is_dir(full)) continue;
        LibraryEntry e; e.name=n; e.category="homebrew"; e.directory=full;
        metadata(full,e); entries_.push_back(e);
    }
    closedir(d); return true;
}
const std::vector<LibraryEntry>& GameLibrary::entries() const { return entries_; }
}
