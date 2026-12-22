#include "celestie/command_shell.hpp"
#include "celestie/game_library.hpp"
#include "celestie/catalog.hpp"
#include "celestie/package_manager.hpp"
#include <iostream>
#include <sstream>
#include <string>
namespace celestie {
CommandShell::CommandShell(const AppConfig& config):config_(config) {}
void CommandShell::print_help() const {
    std::cout
      <<"Commands\n"
      <<"  help                         Show this list\n"
      <<"  status                       Show configured storage locations\n"
      <<"  library                      List discovered library folders\n"
      <<"  packages                     List local homebrew package manifests\n"
      <<"  packages verify <package-id> Verify payload SHA-256\n"
      <<"  packages stage <package-id>  Verify and copy payload to the install inbox\n"
      <<"  rescan                       Refresh library and package metadata\n"
      <<"  exit                         Leave the CelestieMan shell\n";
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
        std::cout<<"  "<<(i+1)<<". "<<p.manifest.id<<" - "<<p.manifest.name<<" "<<p.manifest.version
                 <<(p.package_file_present?" [payload found]":" [payload missing]")<<"\n";
    }
}
void CommandShell::package_command(const std::string& line) const {
    std::istringstream args(line);std::string root,action,id,extra;
    args>>root>>action>>id;
    if(action!="verify"&&action!="stage"){std::cout<<"Usage: packages verify <package-id> | packages stage <package-id>\n";return;}
    if(id.empty()||(args>>extra)){std::cout<<"Provide exactly one package id.\n";return;}
    PackageCatalog catalog;std::string error;
    if(!catalog.scan(config_.packages,&error)){std::cout<<error<<"\n";return;}
    const CatalogItem* selected=0;
    for(std::size_t i=0;i<catalog.items().size();++i)
        if(catalog.items()[i].manifest.id==id){selected=&catalog.items()[i];break;}
    if(!selected){std::cout<<"Package id not found: "<<id<<"\n";return;}
    PackageManager manager(config_.inbox);
    if(action=="verify"){
        if(manager.verify(*selected,&error))std::cout<<"Verified: "<<selected->manifest.name<<" (SHA-256 OK)\n";
        else std::cout<<"Verification failed: "<<error<<"\n";
        return;
    }
    std::string destination;
    if(manager.stage(*selected,&destination,&error))
        std::cout<<"Staged safely: "<<destination<<"\nNext: review the package, then install it through the PS3 XMB Package Manager.\n";
    else std::cout<<"Staging failed: "<<error<<"\n";
}
int CommandShell::run() {
    std::string line;
    std::cout<<"CelestieMan MOD shell. Type 'help' for commands.\n";
    for(;;) {
        std::cout<<"celestie> "<<std::flush;
        if(!std::getline(std::cin,line)) break;
        std::istringstream input(line);std::string command;input>>command;
        if(command.empty())continue;
        if(command=="exit"||command=="quit")return 0;
        if(command=="help")print_help();
        else if(command=="status")std::cout<<"Home: "<<config_.home<<"\nLibrary: "<<config_.library<<"\nPackages: "<<config_.packages<<"\nInbox: "<<config_.inbox<<"\nRepositories: "<<config_.repositories<<"\n";
        else if(command=="library")show_library();
        else if(command=="packages"){if(line.find_first_not_of(" \t",8)==std::string::npos)show_packages();else package_command(line);}
        else if(command=="rescan"){show_library();show_packages();}
        else std::cout<<"Unknown command: "<<command<<". Type 'help'.\n";
    }
    return 0;
}
}
