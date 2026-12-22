#include "celestie/catalog.hpp"
#include <dirent.h>
#include <sys/stat.h>
namespace celestie {
static std::string join(const std::string& a,const std::string& b) {
    return !a.empty()&&a[a.size()-1]=='/'?a+b:a+"/"+b;
}
static bool is_dir(const std::string& p) {
    struct stat s; return stat(p.c_str(),&s)==0&&S_ISDIR(s.st_mode);
}
static bool is_file(const std::string& p) {
    struct stat s; return stat(p.c_str(),&s)==0&&S_ISREG(s.st_mode);
}
bool PackageCatalog::scan(const std::string& root,std::string* error) {
    items_.clear();
    if(!is_dir(root)){if(error)*error="Package directory does not exist: "+root;return false;}
    DIR* d=opendir(root.c_str());
    if(!d){if(error)*error="Cannot open package directory: "+root;return false;}
    struct dirent* e=0;
    while((e=readdir(d))!=0) {
        const std::string n(e->d_name);
        if(n.size()<5 || n.substr(n.size()-4)!=".cpm") continue;
        PackageManifest m; std::string ignored;
        if(!load_manifest(join(root,n),m,&ignored)) continue;
        CatalogItem item; item.manifest=m; item.package_path=join(root,m.file);
        item.package_file_present=is_file(item.package_path); items_.push_back(item);
    }
    closedir(d); return true;
}
const std::vector<CatalogItem>& PackageCatalog::items() const { return items_; }
}
