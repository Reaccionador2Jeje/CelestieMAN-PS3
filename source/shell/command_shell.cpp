#include "celestie/command_shell.hpp"
#include "celestie/game_library.hpp"
#include "celestie/catalog.hpp"
#include <iostream>
#include <sstream>
#include <string>
namespace celestie {
CommandShell::CommandShell(const AppConfig& config):config_(config) {}
void CommandShell::print_help() const {
    std::cout
      <<"Commands\n"
      <<"  help       Show this list\n"
      <<"  status     Show configured storage locations\n"
      <<"  library    List discovered library folders\n"
      <<"  packages   List local homebrew package manifests\n"
      <<"  rescan     Refresh library and package metadata\n"
      <<"  exit       Leave the CelestieMan shell\n";
}
void CommandShell::show_library() const {
    GameLibrary library; std::string error;
    if(!library.scan(config_.library,&error)){std::cout<<"Library: "<<error<<"\n";return;}
    std::cout<<"Library entries: "<<library.entries().size()<<"\n";
    for(std::size_t i=0;i<library.entries().size();++i) {
        const LibraryEntry& e=library.entries()[i];
        std::cout<<"  "<<(i+1)<<". "<<e.name;
        if(!e.title_id.empty())std::cout<<" ["<<e.title_id<<"]";
        if(!e.version.empty())std::cout<<" v"<<e.version;
        std::cout<<"\n";
    }
}
void CommandShell::show_packages() const {
    PackageCatalog catalog; std::string error;
    if(!catalog.scan(config_.packages,&error)){std::cout<<"Packages: "<<error<<"\n";return;}
    std::cout<<"Local manifests: "<<catalog.items().size()<<"\n";
    for(std::size_t i=0;i<catalog.items().size();++i) {
        const CatalogItem& p=catalog.items()[i];
        std::cout<<"  "<<(i+1)<<". "<<p.manifest.name<<" "<<p.manifest.version
                 <<(p.package_file_present?" [payload found]":" [payload missing]")<<"\n";
    }
}
int CommandShell::run() {
    std::string line;
    std::cout<<"CelestieMan MOD shell. Type 'help' for commands.\n";
    for(;;) {
        std::cout<<"celestie> "<<std::flush;
        if(!std::getline(std::cin,line)) break;
        std::istringstream input(line);
        std::string command; input>>command;
        if(command.empty()) continue;
        if(command=="exit"||command=="quit") return 0;
        if(command=="help") print_help();
        else if(command=="status") {
            std::cout<<"Home: "<<config_.home<<"\n"
                     <<"Library: "<<config_.library<<"\n"
                     <<"Packages: "<<config_.packages<<"\n"
                     <<"Repositories: "<<config_.repositories<<"\n";
        } else if(command=="library") show_library();
        else if(command=="packages") show_packages();
        else if(command=="rescan") { show_library(); show_packages(); }
        else std::cout<<"Unknown command: "<<command<<". Type 'help'.\n";
    }
    return 0;
}
}
