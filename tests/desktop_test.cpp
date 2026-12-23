#include "celestie/desktop.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

int main() {
    char temp[]="/tmp/celestie-desktop-test-XXXXXX";
    char* dir=::mkdtemp(temp);
    if(!dir) return 2;
    celestie::AppConfig config=celestie::AppConfig::defaults();
    config.home=dir;
    config.library=std::string(dir)+"/Library";
    if(!config.ensure_directories()) return 2;
    const std::string sample=config.library+"/Sample Game";
    if(::mkdir(sample.c_str(),0755)!=0) return 2;
    {
        std::ofstream meta((sample+"/celestie.ini").c_str());
        meta<<"name=Sample Game\ntitle_id=TEST00001\ncategory=game\n";
    }
    celestie::DesktopModel desktop(config);
    std::string error;
    int failures=0;
    if(!desktop.initialize(&error)){std::cerr<<error<<"\n";return 2;}
    if(desktop.active_app()!=celestie::DesktopApp::Desktop) ++failures;
    if(desktop.games().size()!=1 || desktop.games()[0].name!="Sample Game") ++failures;
    desktop.handle(celestie::DesktopAction::OpenGames);
    if(desktop.active_app()!=celestie::DesktopApp::GameCenter) ++failures;
    desktop.handle(celestie::DesktopAction::ToggleFavorite);
    if(desktop.favorites().empty() || !desktop.favorites()[0]) ++failures;
    desktop.handle(celestie::DesktopAction::ToggleGameDetails);
    if(!desktop.game_details_visible()) ++failures;
    desktop.handle(celestie::DesktopAction::CycleGameSort);
    if(desktop.game_sort()!=celestie::GameSort::Category) ++failures;
    desktop.handle(celestie::DesktopAction::CycleGameFilter);
    if(desktop.game_filter()!=celestie::GameFilter::Favorites || desktop.visible_games().size()!=1) ++failures;
    desktop.handle(celestie::DesktopAction::Confirm);
    if(desktop.status().find("adaptador PS3")==std::string::npos) ++failures;
    {
        celestie::DesktopModel reopened(config);
        if(!reopened.initialize(&error)) ++failures;
        reopened.handle(celestie::DesktopAction::OpenGames);
        if(reopened.favorites().size()!=1 || !reopened.favorites()[0]) ++failures;
        reopened.handle(celestie::DesktopAction::ToggleFavorite);
        if(!reopened.favorites().empty() && reopened.favorites()[0]) ++failures;
        reopened.stop();
    }
    {
        celestie::DesktopModel reopened_again(config);
        if(!reopened_again.initialize(&error)) ++failures;
        reopened_again.handle(celestie::DesktopAction::OpenGames);
        if(!reopened_again.favorites().empty() && reopened_again.favorites()[0]) ++failures;
        reopened_again.stop();
    }
    desktop.handle(celestie::DesktopAction::OpenFiles);
    bool found_home=false;
    for(std::size_t i=0;i<desktop.files().size();++i)
        if(desktop.files()[i].name=="home" && desktop.files()[i].directory) found_home=true;
    if(!found_home) ++failures;
    desktop.handle(celestie::DesktopAction::OpenTerminal);
    celestie::RuntimeResult result;
    if(!desktop.run_terminal_command("write desktop-test.txt hello",result) || !result.ok) ++failures;
    desktop.handle(celestie::DesktopAction::OpenSystem);
    if(desktop.active_app()!=celestie::DesktopApp::System) ++failures;
    desktop.handle(celestie::DesktopAction::Close);
    if(desktop.active_app()!=celestie::DesktopApp::Desktop) ++failures;
    desktop.stop();
    std::cout<<(failures?"Desktop tests failed\n":"Desktop tests passed\n");
    return failures?1:0;
}
