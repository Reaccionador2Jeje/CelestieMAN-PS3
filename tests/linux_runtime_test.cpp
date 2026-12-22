#include "celestie/linux_runtime.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (!condition) { std::cerr << "FAIL: " << message << "\n"; ++failures; }
}
bool contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}
}
int main() {
    char temp[] = "/tmp/celestie-runtime-test-XXXXXX";
    char* root = ::mkdtemp(temp);
    if (!root) { std::cerr << "mkdtemp failed\n"; return 2; }

    celestie::LinuxRuntime runtime(root);
    std::string error;
    check(runtime.initialize(&error), "runtime initializes");
    check(runtime.info().initialized, "runtime info reports initialized");

    celestie::RuntimeResult result = runtime.execute("pwd");
    check(result.ok && result.output == "/home/user\n", "starts in /home/user");

    result = runtime.execute("write notes.txt \"hello local runtime\"");
    check(result.ok, "write creates file");
    result = runtime.execute("cat notes.txt");
    check(result.ok && contains(result.output, "hello local runtime"), "cat reads written file");

    result = runtime.execute("mkdir projects");
    check(result.ok, "mkdir creates directory");
    result = runtime.execute("cd projects");
    check(result.ok, "cd enters directory");
    result = runtime.execute("pwd");
    check(result.output == "/home/user/projects\n", "pwd follows current directory");

    result = runtime.execute("cd ../../../../");
    check(result.ok, "cd clamps traversal at virtual root");
    result = runtime.execute("pwd");
    check(result.output == "/\n", "virtual root cannot be escaped");

    result = runtime.execute("touch /etc/marker");
    check(result.ok, "absolute virtual paths work");
    result = runtime.execute("ls /etc");
    check(result.ok && contains(result.output, "os-release"), "ls lists virtual root directories");

    result = runtime.execute("sudo anything");
    check(!result.ok, "sudo is disabled");
    result = runtime.execute("command-that-does-not-exist");
    check(!result.ok, "unknown command is rejected");

    result = runtime.execute("exit");
    check(result.ok && result.exit_requested, "exit ends runtime session");

    const std::string cleanup = std::string("rm -rf '") + root + "'";
    (void)cleanup;
    std::cout << (failures ? "Runtime tests failed\n" : "Runtime tests passed\n");
    return failures ? 1 : 0;
}
