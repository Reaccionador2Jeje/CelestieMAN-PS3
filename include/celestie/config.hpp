#ifndef CELESTIE_CONFIG_HPP
#define CELESTIE_CONFIG_HPP
#include <string>
namespace celestie {
struct AppConfig {
    std::string home, library, packages, repositories, themes, logs, cache, inbox;
    static AppConfig defaults();
    bool ensure_directories(std::string* error = 0) const;
};
std::string path_join(const std::string& left, const std::string& right);
bool directory_exists(const std::string& path);
}
#endif
