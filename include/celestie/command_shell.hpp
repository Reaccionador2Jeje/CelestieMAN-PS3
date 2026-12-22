#ifndef CELESTIE_COMMAND_SHELL_HPP
#define CELESTIE_COMMAND_SHELL_HPP
#include "celestie/config.hpp"
#include <string>
namespace celestie {
class CommandShell {
public:
    explicit CommandShell(const AppConfig& config);
    int run();
private:
    const AppConfig& config_;
    void print_help() const;
    void show_library() const;
    void show_packages() const;
    void package_command(const std::string& line) const;
};
}
#endif
