#include "celestie/desktop.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
#include <unistd.h>

int main() {
    char temp[]="/tmp/celestie-desktop-test-XXXXXX";
    char* dir=::mkdtemp(temp);
    if(!dir) return 2;
    celestie::AppConfig config=celestie::AppConfig::defaults();
    config.home=dir;
    celestie::DesktopModel desktop(config);
    std::string error;
    int failures=0;
    if(!desktop.initialize(&error)){std::cerr<<error<<"\n";return 2;}
    if(desktop.active_app()!=celestie::DesktopApp::Launcher) ++failures;
    desktop.handle(celestie::DesktopAction::OpenFiles);
    if(desktop.active_app()!=celestie::DesktopApp::Files) ++failures;
    bool found_home=false;
    for(std::size_t i=0;i<desktop.files().size();++i)
        if(desktop.files()[i].name=="home" && desktop.files()[i].directory) found_home=true;
    if(!found_home) ++failures;
    desktop.handle(celestie::DesktopAction::OpenTerminal);
    celestie::RuntimeResult result;
    if(!desktop.run_terminal_command("write desktop-test.txt hello",&result) || !result.ok) ++failures;
    if(desktop.terminal_output().find("desktop-test.txt")==std::string::npos) ++failures;
    desktop.handle(celestie::DesktopAction::OpenSystem);
    if(desktop.active_app()!=celestie::DesktopApp::System) ++failures;
    desktop.handle(celestie::DesktopAction::Close);
    if(desktop.active_app()!=celestie::DesktopApp::Launcher) ++failures;
    desktop.stop();
    std::cout<<(failures?"Desktop tests failed\n":"Desktop tests passed\n");
    return failures?1:0;
}
