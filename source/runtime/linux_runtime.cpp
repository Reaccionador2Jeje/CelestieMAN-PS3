#include "celestie/linux_runtime.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace celestie {
namespace {
const char* RUNTIME_VERSION = "0.1.0";

bool is_directory(const std::string& path) {
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
bool is_regular_file(const std::string& path) {
    struct stat st;
    return ::lstat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}
bool is_symlink(const std::string& path) {
    struct stat st;
    return ::lstat(path.c_str(), &st) == 0 && S_ISLNK(st.st_mode);
}
bool make_directory(const std::string& path) {
    if (is_directory(path)) return true;
    if (::mkdir(path.c_str(), 0755) == 0) return true;
    return errno == EEXIST && is_directory(path);
}
bool make_tree(const std::string& path) {
    if (path.empty() || path == "/") return false;
    if (is_directory(path)) return true;
    const std::string::size_type slash = path.find_last_of('/');
    if (slash != std::string::npos && slash > 0) {
        const std::string parent = path.substr(0, slash);
        if (!is_directory(parent) && !make_tree(parent)) return false;
    }
    return make_directory(path);
}
bool write_text(const std::string& path, const std::string& value) {
    std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << value;
    return out.good();
}
std::string join(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    return a[a.size()-1] == '/' ? a + b : a + "/" + b;
}
std::string parent_path(const std::string& path) {
    const std::string::size_type slash = path.find_last_of('/');
    if (slash == std::string::npos) return ".";
    if (slash == 0) return "/";
    return path.substr(0, slash);
}
std::string base_name(const std::string& path) {
    const std::string::size_type slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}
std::string normalize_virtual(const std::string& input, const std::string& cwd) {
    std::vector<std::string> parts;
    std::string combined = (!input.empty() && input[0] == '/') ? input : join(cwd, input);
    std::istringstream stream(combined);
    std::string part;
    while (std::getline(stream, part, '/')) {
        if (part.empty() || part == ".") continue;
        if (part == "..") {
            if (!parts.empty()) parts.pop_back();
            continue;
        }
        parts.push_back(part);
    }
    std::string result = "/";
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) result += "/";
        result += parts[i];
    }
    return result;
}
std::string join_root(const std::string& root, const std::string& virtual_path) {
    return virtual_path == "/" ? root : root + virtual_path;
}
std::string read_file(const std::string& path, bool& ok) {
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) { ok = false; return std::string(); }
    std::ostringstream data;
    data << in.rdbuf();
    ok = in.good() || in.eof();
    return data.str();
}
RuntimeResult failure(const std::string& message) {
    RuntimeResult result;
    result.ok = false;
    result.output = "linux: " + message + "\n";
    return result;
}
RuntimeResult success(const std::string& message) {
    RuntimeResult result;
    result.output = message;
    return result;
}
} // namespace

std::vector<std::string> runtime_tokenize(const std::string& line, std::string& error) {
    std::vector<std::string> tokens;
    std::string token;
    char quote = 0;
    bool escaped = false;
    bool active = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (escaped) { token += c; escaped = false; active = true; continue; }
        if (c == '\\' && quote != '\'') { escaped = true; active = true; continue; }
        if (quote) {
            if (c == quote) quote = 0;
            else token += c;
            active = true;
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; active = true; continue; }
        if (c == ' ' || c == '\t') {
            if (active) { tokens.push_back(token); token.clear(); active = false; }
            continue;
        }
        token += c;
        active = true;
    }
    if (escaped) token += '\\';
    if (quote) { error = "unclosed quote"; return std::vector<std::string>(); }
    if (active) tokens.push_back(token);
    return tokens;
}

LinuxRuntime::LinuxRuntime(const std::string& data_directory)
    : rootfs_(join(data_directory, "Linux/rootfs")), cwd_("/home/user"),
      initialized_(false), running_(true) {}

bool LinuxRuntime::initialize(std::string* error) {
    const char* directories[] = {
        "/", "/bin", "/dev", "/etc", "/home", "/home/user", "/tmp",
        "/usr", "/usr/bin", "/usr/share", "/var", "/var/log", "/opt"
    };
    if (!make_tree(rootfs_)) {
        if (error) *error = "cannot create runtime root: " + rootfs_;
        return false;
    }
    for (std::size_t i = 0; i < sizeof(directories)/sizeof(directories[0]); ++i) {
        if (std::string(directories[i]) == "/") continue;
        if (!make_tree(join_root(rootfs_, directories[i]))) {
            if (error) *error = "cannot create rootfs directory: " + std::string(directories[i]);
            return false;
        }
    }
    const std::string os_release = join_root(rootfs_, "/etc/os-release");
    if (!is_regular_file(os_release) &&
        !write_text(os_release,
            "NAME=\"CelestieMan Linux Runtime\"\n"
            "ID=celestieman\n"
            "PRETTY_NAME=\"CelestieMan Linux Runtime 0.1.0\"\n"
            "VERSION_ID=\"0.1.0\"\n"
            "ANSI_COLOR=\"0;34\"\n")) {
        if (error) *error = "cannot create /etc/os-release";
        return false;
    }
    const std::string hostname = join_root(rootfs_, "/etc/hostname");
    if (!is_regular_file(hostname) && !write_text(hostname, "celestie-ps3\n")) {
        if (error) *error = "cannot create /etc/hostname";
        return false;
    }
    const std::string welcome = join_root(rootfs_, "/home/user/README.txt");
    if (!is_regular_file(welcome) &&
        !write_text(welcome,
            "Welcome to the local CelestieMan Linux Runtime.\n"
            "This is a native homebrew userspace environment, not a Linux kernel.\n"
            "Type 'help' to see the available built-in commands.\n")) {
        if (error) *error = "cannot create /home/user/README.txt";
        return false;
    }
    initialized_ = true;
    running_ = true;
    cwd_ = "/home/user";
    return true;
}

bool LinuxRuntime::resolve_path(const std::string& input, std::string& absolute,
                                std::string& virtual_path, bool allow_missing,
                                std::string& error) const {
    if (input.empty()) { error = "empty path"; return false; }
    virtual_path = normalize_virtual(input, cwd_);
    absolute = join_root(rootfs_, virtual_path);
    // Reject symlinks in every existing path component so the virtual root
    // cannot be escaped through a pre-existing link.
    std::string cursor = rootfs_;
    std::istringstream parts(virtual_path);
    std::string part;
    while (std::getline(parts, part, '/')) {
        if (part.empty()) continue;
        cursor = join(cursor, part);
        struct stat st;
        if (::lstat(cursor.c_str(), &st) == 0) {
            if (S_ISLNK(st.st_mode)) { error = "symbolic links are not allowed in the runtime root"; return false; }
        } else if (errno != ENOENT) {
            error = "cannot inspect path: " + virtual_path;
            return false;
        } else if (!allow_missing) {
            error = "path not found: " + virtual_path;
            return false;
        }
    }
    return true;
}

RuntimeResult LinuxRuntime::command_help() const {
    return success(
        "CelestieMan Linux Runtime 0.1.0\n"
        "Built-in commands:\n"
        "  help                 Show commands\n"
        "  pwd                  Print virtual working directory\n"
        "  ls [path]            List a directory\n"
        "  cd [path]            Change directory\n"
        "  mkdir <path>         Create one directory\n"
        "  touch <file>         Create an empty file\n"
        "  cat <file>           Print a text file\n"
        "  write <file> <text>  Replace a text file\n"
        "  rm <file>            Remove a regular file\n"
        "  cp <src> <dst>       Copy a regular file\n"
        "  mv <src> <dst>       Move a regular file\n"
        "  uname [-a]           Show runtime platform\n"
        "  hostname             Show virtual hostname\n"
        "  whoami               Show current runtime user\n"
        "  clear                Clear terminal output\n"
        "  exit                 Stop this runtime session\n"
        "\nThis first native runtime executes built-in applets only; it does not yet\n"
        "load arbitrary Linux ELF binaries or provide a Linux kernel/syscall ABI.\n");
}

RuntimeResult LinuxRuntime::command_ls(const std::vector<std::string>& args) const {
    const std::string target = args.size() > 1 ? args[1] : ".";
    std::string absolute, virtual_path, error;
    if (!resolve_path(target, absolute, virtual_path, false, error)) return failure(error);
    if (!is_directory(absolute)) return failure(virtual_path + " is not a directory");
    DIR* directory = ::opendir(absolute.c_str());
    if (!directory) return failure("cannot open directory: " + virtual_path);
    std::vector<std::string> names;
    struct dirent* entry;
    while ((entry = ::readdir(directory)) != 0) {
        const std::string name(entry->d_name);
        if (name != "." && name != "..") names.push_back(name);
    }
    ::closedir(directory);
    std::string output;
    for (std::size_t i = 0; i < names.size(); ++i) output += names[i] + "\n";
    if (names.empty()) output = "(empty)\n";
    return success(output);
}

RuntimeResult LinuxRuntime::command_cd(const std::vector<std::string>& args) {
    if (args.size() > 2) return failure("usage: cd [directory]");
    const std::string target = args.size() == 1 ? "/home/user" : args[1];
    std::string absolute, virtual_path, error;
    if (!resolve_path(target, absolute, virtual_path, false, error)) return failure(error);
    if (!is_directory(absolute)) return failure(virtual_path + " is not a directory");
    cwd_ = virtual_path;
    return success(std::string());
}

RuntimeResult LinuxRuntime::command_mkdir(const std::vector<std::string>& args) const {
    if (args.size() != 2) return failure("usage: mkdir <directory>");
    std::string absolute, virtual_path, error;
    if (!resolve_path(args[1], absolute, virtual_path, true, error)) return failure(error);
    if (make_directory(absolute)) return success(std::string());
    return failure("cannot create directory: " + virtual_path);
}

RuntimeResult LinuxRuntime::command_touch(const std::vector<std::string>& args) const {
    if (args.size() != 2) return failure("usage: touch <file>");
    std::string absolute, virtual_path, error;
    if (!resolve_path(args[1], absolute, virtual_path, true, error)) return failure(error);
    if (is_directory(absolute)) return failure(virtual_path + " is a directory");
    if (is_regular_file(absolute)) return success(std::string());
    if (!write_text(absolute, std::string())) return failure("cannot create file: " + virtual_path);
    return success(std::string());
}

RuntimeResult LinuxRuntime::command_cat(const std::vector<std::string>& args) const {
    if (args.size() != 2) return failure("usage: cat <file>");
    std::string absolute, virtual_path, error;
    if (!resolve_path(args[1], absolute, virtual_path, false, error)) return failure(error);
    if (!is_regular_file(absolute)) return failure(virtual_path + " is not a regular file");
    bool ok = false;
    const std::string contents = read_file(absolute, ok);
    if (!ok) return failure("cannot read file: " + virtual_path);
    return success(contents);
}

RuntimeResult LinuxRuntime::command_write(const std::vector<std::string>& args) const {
    if (args.size() < 3) return failure("usage: write <file> <text>");
    std::string absolute, virtual_path, error;
    if (!resolve_path(args[1], absolute, virtual_path, true, error)) return failure(error);
    if (is_directory(absolute)) return failure(virtual_path + " is a directory");
    std::string contents;
    for (std::size_t i = 2; i < args.size(); ++i) {
        if (i > 2) contents += " ";
        contents += args[i];
    }
    if (!write_text(absolute, contents + "\n")) return failure("cannot write file: " + virtual_path);
    return success(std::string());
}

RuntimeResult LinuxRuntime::command_remove(const std::vector<std::string>& args) const {
    if (args.size() != 2) return failure("usage: rm <file> (directories are not supported)");
    std::string absolute, virtual_path, error;
    if (!resolve_path(args[1], absolute, virtual_path, false, error)) return failure(error);
    if (!is_regular_file(absolute)) return failure("rm only removes regular files");
    if (::unlink(absolute.c_str()) != 0) return failure("cannot remove file: " + virtual_path);
    return success(std::string());
}

RuntimeResult LinuxRuntime::command_copy(const std::vector<std::string>& args, bool move) const {
    if (args.size() != 3) return failure(move ? "usage: mv <source> <destination>" : "usage: cp <source> <destination>");
    std::string source, source_virtual, error;
    if (!resolve_path(args[1], source, source_virtual, false, error)) return failure(error);
    if (!is_regular_file(source)) return failure("source must be a regular file");
    std::string destination, destination_virtual;
    if (!resolve_path(args[2], destination, destination_virtual, true, error)) return failure(error);
    if (is_directory(destination)) destination = join(destination, base_name(source));
    if (is_symlink(destination)) return failure("destination symbolic links are not allowed");
    if (move) {
        if (::rename(source.c_str(), destination.c_str()) != 0) return failure("move failed");
        return success(std::string());
    }
    bool ok = false;
    const std::string contents = read_file(source, ok);
    if (!ok || !write_text(destination, contents)) return failure("copy failed");
    return success(std::string());
}

RuntimeResult LinuxRuntime::execute(const std::string& command_line) {
    if (!initialized_) return failure("runtime is not initialized");
    if (!running_) return failure("runtime session has exited");
    std::string parse_error;
    const std::vector<std::string> args = runtime_tokenize(command_line, parse_error);
    if (!parse_error.empty()) return failure(parse_error);
    if (args.empty()) return success(std::string());
    const std::string& command = args[0];
    if (command == "help") return command_help();
    if (command == "pwd") return success(cwd_ + "\n");
    if (command == "ls") return command_ls(args);
    if (command == "cd") return command_cd(args);
    if (command == "mkdir") return command_mkdir(args);
    if (command == "touch") return command_touch(args);
    if (command == "cat") return command_cat(args);
    if (command == "write") return command_write(args);
    if (command == "rm") return command_remove(args);
    if (command == "cp") return command_copy(args, false);
    if (command == "mv") return command_copy(args, true);
    if (command == "uname") return success(args.size() > 1 && args[1] == "-a"
        ? "CelestieMan celestie-ps3 0.1.0 native-homebrew ppu\n"
        : "CelestieMan\n");
    if (command == "hostname") return success("celestie-ps3\n");
    if (command == "whoami") return success("user\n");
    if (command == "clear") return success("\x1b[2J\x1b[H");
    if (command == "exit") {
        running_ = false;
        RuntimeResult result = success("Leaving Linux Runtime session.\n");
        result.exit_requested = true;
        return result;
    }
    if (command == "sudo" || command == "su")
        return failure("privilege escalation is not available in this isolated runtime");
    return failure("command not found: " + command);
}

RuntimeInfo LinuxRuntime::info() const {
    RuntimeInfo result;
    result.version = RUNTIME_VERSION;
    result.rootfs = rootfs_;
    result.working_directory = cwd_;
    result.initialized = initialized_;
    result.running = running_;
    return result;
}
const std::string& LinuxRuntime::rootfs_path() const { return rootfs_; }
const std::string& LinuxRuntime::working_directory() const { return cwd_; }

} // namespace celestie
