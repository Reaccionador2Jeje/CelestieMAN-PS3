#include "celestie/ui.hpp"
#include "celestie/game_library.hpp"
#include "celestie/catalog.hpp"
#include <iostream>
namespace celestie {
UiModel::UiModel(const AppConfig& c):config_(c),page_(UiPage::Home),selected_(0),running_(true){rebuild();}
UiPage UiModel::page() const{return page_;}
std::size_t UiModel::selection() const{return selected_;}
const std::vector<UiItem>& UiModel::items() const{return items_;}
std::string UiModel::status() const{return status_;}
std::string UiModel::page_title() const {
    switch(page_){
        case UiPage::Home:return "Inicio";
        case UiPage::Library:return "Biblioteca";
        case UiPage::Packages:return "Administrador de paquetes";
        case UiPage::RemoteUbuntu:return "Ubuntu remoto";
        case UiPage::Storage:return "Almacenamiento";
        case UiPage::Settings:return "Configuracion";
        case UiPage::About:return "Acerca de";
    }
    return "CelestieMan";
}
void UiModel::go_home(){page_=UiPage::Home;selected_=0;rebuild();}
void UiModel::rebuild(){
    items_.clear();
    if(page_==UiPage::Home){
        items_.push_back({"Biblioteca","Explorar contenido local",UiPage::Library});
        items_.push_back({"Paquetes homebrew","Verificar y preparar archivos PKG",UiPage::Packages});
        items_.push_back({"Ubuntu remoto","Administrar un servidor Ubuntu externo",UiPage::RemoteUbuntu});
        items_.push_back({"Almacenamiento","Rutas y espacio de trabajo",UiPage::Storage});
        items_.push_back({"Configuracion","Preferencias de la aplicacion",UiPage::Settings});
        items_.push_back({"Acerca de","Version y creditos",UiPage::About});
        status_="Listo";
    } else if(page_==UiPage::Library){
        GameLibrary lib;std::string error;
        if(lib.scan(config_.library,&error)){
            for(std::size_t i=0;i<lib.entries().size();++i){
                const LibraryEntry& e=lib.entries()[i];
                std::string detail=e.title_id;
                if(!e.version.empty()){if(!detail.empty())detail+=" | ";detail+="v"+e.version;}
                items_.push_back({e.name,detail,UiPage::Library});
            }
            status_=std::to_string(items_.size())+" elementos";
        }else status_=error;
        if(items_.empty())items_.push_back({"Biblioteca vacia","Agrega carpetas a "+config_.library,UiPage::Library});
    } else if(page_==UiPage::Packages){
        PackageCatalog cat;std::string error;
        if(cat.scan(config_.packages,&error)){
            for(std::size_t i=0;i<cat.items().size();++i){
                const CatalogItem& p=cat.items()[i];
                items_.push_back({p.manifest.name,p.manifest.version+" | "+(p.package_file_present?"PKG disponible":"PKG ausente"),UiPage::Packages});
            }
            status_=std::to_string(items_.size())+" manifiestos locales";
        }else status_=error;
        if(items_.empty())items_.push_back({"Sin paquetes","Coloca manifiestos .cpm y sus PKG en "+config_.packages,UiPage::Packages});
    } else if(page_==UiPage::RemoteUbuntu){
        items_.push_back({"Estado de conexion","Cliente de protocolo listo; transporte PS3 pendiente",page_});
        items_.push_back({"API remota","HTTPS | /v1/health y /v1/status",page_});
        items_.push_back({"Diagnosticos","Sistema, almacenamiento, memoria y uptime",page_});
        items_.push_back({"Seguridad","Token de acceso | acciones permitidas",page_});
        items_.push_back({"Volver al inicio","",UiPage::Home});
        status_="Core cliente implementado; aun no existe conexion real desde PS3";
    } else if(page_==UiPage::Storage){
        items_.push_back({"Biblioteca",config_.library,page_});
        items_.push_back({"Paquetes",config_.packages,page_});
        items_.push_back({"Bandeja de instalacion",config_.inbox,page_});
        items_.push_back({"Repositorios",config_.repositories,page_});
        items_.push_back({"Temas",config_.themes,page_});
        status_="Rutas locales";
    } else if(page_==UiPage::Settings){
        items_.push_back({"Actualizar biblioteca","Vuelve a explorar las carpetas",page_});
        items_.push_back({"Volver al inicio","Regresar al menu principal",UiPage::Home});
        status_="Los ajustes persistentes se agregaran en otra etapa";
    } else {
        items_.push_back({"CelestieMan MOD","Entorno homebrew comunitario para PlayStation 3",page_});
        items_.push_back({"Nucleo","C++ portable | desarrollo activo",page_});
        items_.push_back({"Volver al inicio","",UiPage::Home});
        status_="No es una version final";
    }
    if(selected_>=items_.size())selected_=items_.empty()?0:items_.size()-1;
}
void UiModel::enter_selected(){
    if(items_.empty())return;
    const UiItem& chosen=items_[selected_];
    if(page_==UiPage::Settings&&selected_==0){page_=UiPage::Library;selected_=0;rebuild();return;}
    if(chosen.page!=page_){page_=chosen.page;selected_=0;rebuild();}
}
void UiModel::refresh(){rebuild();status_="Contenido actualizado";}
void UiModel::handle(UiAction a){
    if(a==UiAction::Quit){status_="Salir solicitado";return;}
    if(a==UiAction::Back){if(page_!=UiPage::Home)go_home();return;}
    if(a==UiAction::Refresh){refresh();return;}
    if(a==UiAction::Up){if(selected_>0)--selected_;return;}
    if(a==UiAction::Down){if(selected_+1<items_.size())++selected_;return;}
    if(a==UiAction::Confirm)enter_selected();
}
void ConsoleRenderer::begin(const std::string& title,const std::string& status){
    std::cout<<"\n============================================================\n"
             <<" CELESTIEMAN MOD  /  "<<title<<"\n"
             <<"------------------------------------------------------------\n"
             <<status<<"\n\n";
}
void ConsoleRenderer::item(std::size_t i,const UiItem& v,bool selected){
    std::cout<<(selected?" > ":"   ")<<(i+1)<<". "<<v.label;
    if(!v.detail.empty())std::cout<<"\n      "<<v.detail;
    std::cout<<"\n";
}
void ConsoleRenderer::end(const std::string& footer){
    std::cout<<"\n------------------------------------------------------------\n"<<footer<<"\n";
}
UiApplication::UiApplication(const AppConfig& c,UiRenderer& r):model_(c),renderer_(r){}
void UiApplication::draw(){
    renderer_.begin(model_.page_title(),model_.status());
    for(std::size_t i=0;i<model_.items().size();++i)renderer_.item(i,model_.items()[i],i==model_.selection());
    renderer_.end("W/S: mover  ENTER: abrir  B: volver  R: actualizar  Q: salir");
}
int UiApplication::run(){
    std::string key;draw();
    while(std::getline(std::cin,key)){
        if(key=="w"||key=="W")model_.handle(UiAction::Up);
        else if(key=="s"||key=="S")model_.handle(UiAction::Down);
        else if(key=="a"||key=="A")model_.handle(UiAction::Back);
        else if(key=="r"||key=="R")model_.handle(UiAction::Refresh);
        else if(key=="q"||key=="Q")return 0;
        else if(key.empty())model_.handle(UiAction::Confirm);
        draw();
    }
    return 0;
}
}
