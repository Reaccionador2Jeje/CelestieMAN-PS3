#include "celestie/config.hpp"
#include <cstdlib>
#include <cerrno>
#include <sys/stat.h>
#include <sys/types.h>
namespace celestie {
std::string path_join(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    return a[a.size()-1] == '/' ? a+b : a+"/"+b;
}
bool directory_exists(const std::string& path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}
static bool make_one(const std::string& path) {
    if (directory_exists(path)) return true;
    if (mkdir(path.c_str(), 0755) == 0) return true;
    return errno == EEXIST && directory_exists(path);
}
static bool make_tree(const std::string& path) {
    if (path.empty()) return false;
    if (directory_exists(path)) return true;
    const std::string::size_type slash = path.find_last_of('/');
    if (slash != std::string::npos && slash > 0) {
        const std::string parent = path.substr(0, slash);
        if (!directory_exists(parent) && !make_tree(parent)) return false;
    }
    return make_one(path);
}
AppConfig AppConfig::defaults() {
    AppConfig c;
    const char* override_home = std::getenv("CELESTIE_HOME");
#ifdef __PPU__
    c.home = "/dev_hdd0/CelestieMan";\n    c.inbox = "/dev_hdd0/packages";
#else
    c.home = (override_home && *override_home) ? override_home : "./celestie-data";
#endif
    c.library=path_join(c.home,"Library"); c.packages=path_join(c.home,"Packages");
    c.repositories=path_join(c.home,"Repositories"); c.themes=path_join(c.home,"Themes");
    c.logs=path_join(c.home,"Logs"); c.cache=path_join(c.home,"Cache");\n    if (c.inbox.empty()) c.inbox=path_join(c.home,"Inbox");
    return c;
}
bool AppConfig::ensure_directories(std::string* error) const {
    const std::string paths[] = {home,library,packages,repositories,themes,logs,cache,inbox};
    for (std::size_t i=0;i<sizeof(paths)/sizeof(paths[0]);++i) {
        if (!make_tree(paths[i])) {
            if (error) *error="Cannot create directory: "+paths[i];
            return false;
        }
    }
    return true;
}
}
