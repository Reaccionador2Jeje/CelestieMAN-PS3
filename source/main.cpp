#include "celestie/config.hpp"
#include "celestie/game_library.hpp"
#include "celestie/catalog.hpp"
#include "celestie/command_shell.hpp"
#include <iostream>
#include <string>

static void help() {
    std::cout<<"CelestieMan MOD - PS3 homebrew management core\n"
             <<"Usage: celestieman [--help] [--scan] [--shell]\n"
             <<"  --help   Show help\n"
             <<"  --scan   Inspect library and package metadata\n"
             <<"  --shell  Start the interactive management shell\n";
}
int main(int argc,char** argv) {
    bool scan=false, shell=false;
    for(int i=1;i<argc;++i) {
        const std::string a(argv[i]);
        if(a=="--help"||a=="-h"){help();return 0;}
        if(a=="--scan")scan=true;
        else if(a=="--shell")shell=true;
        else {std::cerr<<"Unknown option: "<<a<<"\n";help();return 2;}
    }
    const celestie::AppConfig c=celestie::AppConfig::defaults();
    std::string error;
    if(!c.ensure_directories(&error)){std::cerr<<"[storage] "<<error<<"\n";return 1;}
    std::cout<<"\n CELESTIEMAN MOD\n ----------------\n Home: "<<c.home<<"\n";
    if(shell) {
        celestie::CommandShell terminal(c);
        return terminal.run();
    }
    if(!scan){std::cout<<"Core initialized. Run --scan or --shell.\n";return 0;}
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
