#ifndef CELESTIE_LINUX_RUNTIME_HPP
#define CELESTIE_LINUX_RUNTIME_HPP

#include <string>
#include <vector>

namespace celestie {

struct RuntimeResult {
    bool ok;
    bool exit_requested;
    std::string output;
    RuntimeResult() : ok(true), exit_requested(false), output() {}
};

struct RuntimeInfo {
    std::string version;
    std::string rootfs;
    std::string working_directory;
    bool initialized;
    bool running;
};

class LinuxRuntime {
public:
    explicit LinuxRuntime(const std::string& data_directory);
    bool initialize(std::string* error = 0);
    RuntimeResult execute(const std::string& command_line);
    RuntimeInfo info() const;
    const std::string& rootfs_path() const;
    const std::string& working_directory() const;

private:
    std::string rootfs_;
    std::string cwd_;
    bool initialized_;
    bool running_;

    bool resolve_path(const std::string& input, std::string& absolute,
                      std::string& virtual_path, bool allow_missing,
                      std::string& error) const;
    RuntimeResult command_help() const;
    RuntimeResult command_ls(const std::vector<std::string>& args) const;
    RuntimeResult command_cd(const std::vector<std::string>& args);
    RuntimeResult command_mkdir(const std::vector<std::string>& args) const;
    RuntimeResult command_touch(const std::vector<std::string>& args) const;
    RuntimeResult command_cat(const std::vector<std::string>& args) const;
    RuntimeResult command_write(const std::vector<std::string>& args) const;
    RuntimeResult command_remove(const std::vector<std::string>& args) const;
    RuntimeResult command_copy(const std::vector<std::string>& args, bool move) const;
};

std::vector<std::string> runtime_tokenize(const std::string& line, std::string& error);

} // namespace celestie

#endif
