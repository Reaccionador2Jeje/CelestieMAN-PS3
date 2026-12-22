#include "celestie/config.hpp"
#include "celestie/ui.hpp"
#include <iostream>
int main(){
    celestie::AppConfig config=celestie::AppConfig::defaults();
    std::string error;
    if(!config.ensure_directories(&error)){std::cerr<<error<<"\n";return 1;}
    celestie::ConsoleRenderer renderer;
    celestie::UiApplication app(config,renderer);
    return app.run();
}
