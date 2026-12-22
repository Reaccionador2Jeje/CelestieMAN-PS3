#include "celestie/config.hpp"
#include "celestie/game_library.hpp"
#include "celestie/catalog.hpp"
#include "celestie/command_shell.hpp"
#include "celestie/linux_runtime.hpp"
#include "celestie/desktop.hpp"
#include <iostream>
#include <string>

static void help() {
    std::cout<<"CelestieMan MOD - PS3 homebrew management core\n"
             <<"Usage: celestieman [--help] [--desktop] [--scan] [--shell] [--linux]\n"
             <<"  --help   Show help\n"
             <<"  --scan   Inspect library and package metadata\n"
             <<"  --shell  Start the CelestieMan management shell\n"
             <<"  --linux  Start the isolated native Linux Runtime diagnostic shell\n"
             <<"  --desktop Start the gamer-first desktop environment (default)\n";
}

static int run_linux_runtime(const celestie::AppConfig& config) {
    celestie::LinuxRuntime runtime(config.home);
    std::string error;
    if (!runtime.initialize(&error)) {
        std::cerr << "[linux-runtime] " << error << "\n";
        return 1;
    }
    std::cout << "\nCelestieMan Linux Runtime 0.1.0\n"
              << "Local native userspace; built-in applets only.\n"
              << "Type 'help' for commands, 'exit' to return.\n\n";
    std::string line;
    while (runtime.info().running) {
        std::cout << "celestie@" << "ps3:" << runtime.working_directory() << "$ " << std::flush;
        if (!std::getline(std::cin, line)) break;
        const celestie::RuntimeResult result = runtime.execute(line);
        if (!result.output.empty()) std::cout << result.output;
        if (!result.ok) continue;
        if (result.exit_requested) break;
    }
    return 0;
}

int main(int argc,char** argv) {
    bool scan=false, shell=false, linux_runtime=false, desktop=false;
    for(int i=1;i<argc;++i) {
        const std::string a(argv[i]);
        if(a=="--help"||a=="-h"){help();return 0;}
        if(a=="--scan")scan=true;
        else if(a=="--desktop")desktop=true;
        else if(a=="--shell")shell=true;
        else if(a=="--linux")linux_runtime=true;
        else {std::cerr<<"Unknown option: "<<a<<"\n";help();return 2;}
    }
    const celestie::AppConfig c=celestie::AppConfig::defaults();
    std::string error;
    if(!c.ensure_directories(&error)){std::cerr<<"[storage] "<<error<<"\n";return 1;}
    std::cout<<"\n CELESTIEMAN MOD\n ----------------\n Home: "<<c.home<<"\n";
    if(linux_runtime) return run_linux_runtime(c);
    if(desktop || (!scan && !shell)) { celestie::DesktopApplication app(c); return app.run(); }
    if(shell) {
        celestie::CommandShell terminal(c);
        return terminal.run();
    }
    if(!scan){std::cout<<"Core initialized.\n";return 0;}
    celestie::GameLibrary lib;
    if(lib.scan(c.library,&error)) {
        std::cout<<"\n[Game Center] "<<lib.entries().size()<<" entries\n";
        for(std::size_t i=0;i<lib.entries().size();++i) {
            const celestie::LibraryEntry& x=lib.entries()[i];
            std::cout<<" - "<<x.name;
            if(!x.title_id.empty())std::cout<<" ["<<x.title_id<<"]";
            if(!x.version.empty())std::cout<<" v"<<x.version;
            std::cout<<"\n";
        }
    } else std::cout<<"[Game Center] "<<error<<"\n";
    celestie::PackageCatalog catalog;
    if(catalog.scan(c.packages,&error)) {
        std::cout<<"\n[Package Manager] "<<catalog.items().size()<<" manifests\n";
        for(std::size_t i=0;i<catalog.items().size();++i) {
            const celestie::CatalogItem& x=catalog.items()[i];
            std::cout<<" - "<<x.manifest.name<<" "<<x.manifest.version
                     <<(x.package_file_present?" [file present]":" [file missing]")<<"\n";
        }
    } else std::cout<<"[Package Manager] "<<error<<"\n";
    std::cout<<"\nScan complete. No package was installed or modified.\n";
    return 0;
}
