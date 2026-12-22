#include "celestie/desktop.hpp"

#include <dirent.h>
#include <sstream>
#include <sys/stat.h>
#include <algorithm>
#include <iostream>

namespace celestie {
namespace {
const unsigned int COLOR_BACKGROUND = 0x18212b;
const unsigned int COLOR_PANEL = 0x263443;
const unsigned int COLOR_WINDOW = 0xe8e6df;
const unsigned int COLOR_TEXT = 0x202a33;
const unsigned int COLOR_MUTED = 0x87939d;
const unsigned int COLOR_ACCENT = 0x3d7194;
const unsigned int COLOR_SELECTED = 0xc9d9e4;
const unsigned int COLOR_DESKTOP = 0x526b7b;
const unsigned int COLOR_CARD = 0xf4f1e9;

std::string join_path(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    return a[a.size()-1] == '/' ? a+b : a+"/"+b;
}
std::string parent_path(const std::string& path) {
    if (path == "/") return "/";
    const std::string::size_type p = path.find_last_of('/');
    if (p == std::string::npos || p == 0) return "/";
    return path.substr(0,p);
}
std::string base_name(const std::string& path) {
    if (path == "/") return "/";
    const std::string::size_type p = path.find_last_of('/');
    return p == std::string::npos ? path : path.substr(p+1);
}
std::string app_name(DesktopApp app) {
    switch(app) {
        case DesktopApp::Desktop: return "Escritorio";
        case DesktopApp::GameCenter: return "Game Center";
        case DesktopApp::Applications: return "Aplicaciones";
        case DesktopApp::Launcher: return "Inicio";
        case DesktopApp::Terminal: return "Terminal";
        case DesktopApp::Files: return "Archivos";
        case DesktopApp::System: return "Sistema";
        case DesktopApp::Settings: return "Configuracion";
    }
    return "CelestieMan";
}
bool stat_entry(const std::string& path, bool& directory, unsigned long long& size) {
    struct stat st;
    if (::lstat(path.c_str(), &st) != 0) return false;
    directory = S_ISDIR(st.st_mode);
    size = S_ISREG(st.st_mode) ? static_cast<unsigned long long>(st.st_size) : 0;
    return directory || S_ISREG(st.st_mode);
}
} // namespace

DesktopModel::DesktopModel(const AppConfig& config)
    : config_(config), runtime_(config.home), game_selected_(0), file_directory_("/"),
      selected_(0), active_(DesktopApp::Desktop), initialized_(false), running_(true) {}

bool DesktopModel::initialize(std::string* error) {
    if (!runtime_.initialize(error)) return false;
    initialized_ = true;
    windows_.push_back({DesktopApp::Desktop,"Escritorio",true,true});
    refresh_files();
    refresh_games();
    status_ = "Escritorio listo";
    return true;
}

void DesktopModel::focus(DesktopApp app) {
    bool found = false;
    for (std::size_t i=0;i<windows_.size();++i) {
        windows_[i].focused = windows_[i].app == app;
        if (windows_[i].app == app) {
            windows_[i].visible = true;
            found = true;
        }
    }
    if (!found) windows_.push_back({app,app_name(app),true,true});
    active_ = app;
    selected_ = 0;
    status_ = app_name(app) + " abierto";
}

void DesktopModel::open(DesktopApp app) {
    if (!initialized_) return;
    focus(app);
    if (app == DesktopApp::Files) refresh_files();
    if (app == DesktopApp::GameCenter) refresh_games();
}

void DesktopModel::close_active() {
    if (active_ == DesktopApp::Desktop) return;
    for (std::size_t i=0;i<windows_.size();++i) {
        if (windows_[i].app == active_) {
            windows_[i].visible = false;
            windows_[i].focused = false;
        }
    }
    active_ = DesktopApp::Desktop;
    focus(DesktopApp::Desktop);
    status_ = "Ventana cerrada";
}

std::string DesktopModel::virtual_to_host(const std::string& path) const {
    return path == "/" ? runtime_.rootfs_path() : runtime_.rootfs_path()+path;
}

void DesktopModel::refresh_games() {
    std::string error;
    if (!game_library_.scan(config_.library, &error)) {
        status_ = "Game Center: " + error;
        return;
    }
    if (favorites_.size() < game_library_.entries().size())
        favorites_.resize(game_library_.entries().size(), false);
    if (game_selected_ >= game_library_.entries().size())
        game_selected_ = game_library_.entries().empty() ? 0 : game_library_.entries().size()-1;
    status_ = std::to_string(game_library_.entries().size()) + " elementos detectados";
}

void DesktopModel::refresh_files() {
    files_.clear();
    const std::string host = virtual_to_host(file_directory_);
    DIR* dir = ::opendir(host.c_str());
    if (!dir) {
        status_ = "No se pudo abrir " + file_directory_;
        return;
    }
    struct dirent* item;
    while ((item = ::readdir(dir)) != 0) {
        const std::string name(item->d_name);
        if (name == "." || name == "..") continue;
        const std::string path = join_path(host,name);
        bool directory = false;
        unsigned long long size = 0;
        if (!stat_entry(path,directory,size)) continue;
        files_.push_back({name,join_path(file_directory_,name),directory,size});
    }
    ::closedir(dir);
    std::sort(files_.begin(),files_.end(),[](const DesktopEntry& a,const DesktopEntry& b) {
        if (a.directory != b.directory) return a.directory > b.directory;
        return a.name < b.name;
    });
    if (selected_ >= files_.size()) selected_ = files_.empty() ? 0 : files_.size()-1;
    status_ = std::to_string(files_.size()) + " elementos en " + file_directory_;
}

void DesktopModel::navigate_directory(const std::string& path) {
    if (path.empty() || path[0] != '/') return;
    // All paths originate from entries enumerated below the runtime root.
    const std::string host = virtual_to_host(path);
    struct stat st;
    if (::lstat(host.c_str(),&st) != 0 || !S_ISDIR(st.st_mode)) {
        status_ = "No es un directorio";
        return;
    }
    file_directory_ = path;
    selected_ = 0;
    refresh_files();
}

void DesktopModel::activate_selection() {
    if (active_ == DesktopApp::Desktop) {
        switch(selected_) {
            case 0: open(DesktopApp::GameCenter); return;
            case 1: open(DesktopApp::Applications); return;
            case 2: open(DesktopApp::Files); return;
            case 3: open(DesktopApp::System); return;
            case 4: open(DesktopApp::Settings); return;
            default: return;
        }
    }
    if (active_ == DesktopApp::Applications) {
        switch(selected_) {
            case 0: open(DesktopApp::Files); return;
            case 1: open(DesktopApp::System); return;
            case 2: open(DesktopApp::Settings); return;
            case 3: open(DesktopApp::Terminal); return;
            default: return;
        }
    }
    if (active_ == DesktopApp::GameCenter) { activate_game(); return; }
    if (active_ == DesktopApp::Files && selected_ < files_.size()) {
        if (files_[selected_].directory) navigate_directory(files_[selected_].path);
        else status_ = "Archivo seleccionado: " + files_[selected_].name;
    }
}

void DesktopModel::activate_game() {
    const std::vector<LibraryEntry>& entries = game_library_.entries();
    if (game_selected_ >= entries.size()) {
        status_ = "No hay elementos en la biblioteca";
        return;
    }
    status_ = entries[game_selected_].name +
        " seleccionado; lanzamiento pendiente de adaptador PS3";
}

void DesktopModel::handle(DesktopAction action) {
    if (!initialized_ || !running_) return;
    if (action == DesktopAction::Home) { focus(DesktopApp::Desktop); return; }
    if (action == DesktopAction::OpenGames) { open(DesktopApp::GameCenter); return; }
    if (action == DesktopAction::OpenApplications) { open(DesktopApp::Applications); return; }
    if (action == DesktopAction::ToggleFavorite && active_ == DesktopApp::GameCenter && game_selected_ < favorites_.size()) {
        favorites_[game_selected_] = !favorites_[game_selected_];
        status_ = favorites_[game_selected_] ? "Agregado a favoritos" : "Quitado de favoritos";
        return;
    }
    if (action == DesktopAction::Close || action == DesktopAction::Back) {
        if (active_ == DesktopApp::Files && file_directory_ != "/") {
            navigate_directory(parent_path(file_directory_));
            return;
        }
        close_active();
        return;
    }
    if (action == DesktopAction::OpenTerminal) { open(DesktopApp::Terminal); return; }
    if (action == DesktopAction::OpenFiles) { open(DesktopApp::Files); return; }
    if (action == DesktopAction::OpenSystem) { open(DesktopApp::System); return; }
    if (action == DesktopAction::OpenSettings) { open(DesktopApp::Settings); return; }
    if (action == DesktopAction::Refresh) {
        if (active_ == DesktopApp::Files) refresh_files();
        else status_ = "Estado actualizado";
        return;
    }
    const std::size_t count = active_ == DesktopApp::Desktop ? 5 :
        (active_ == DesktopApp::Applications ? 4 :
        (active_ == DesktopApp::Files ? files_.size() :
        (active_ == DesktopApp::GameCenter ? game_library_.entries().size() : 0)));
    if (active_ == DesktopApp::GameCenter) {
        if (action == DesktopAction::Up && game_selected_ > 0) --game_selected_;
        if (action == DesktopAction::Down && game_selected_+1 < count) ++game_selected_;
    } else {
        if (action == DesktopAction::Up && selected_ > 0) --selected_;
        if (action == DesktopAction::Down && selected_+1 < count) ++selected_;
    }
    if (action == DesktopAction::Confirm) activate_selection();
}

bool DesktopModel::run_terminal_command(const std::string& command, RuntimeResult& result) {
    if (!initialized_ || !running_) return false;
    if (active_ != DesktopApp::Terminal) open(DesktopApp::Terminal);
    result = runtime_.execute(command);
    terminal_output_ += "$ " + command + "\n" + result.output;
    if (terminal_output_.size() > 12000) terminal_output_.erase(0,terminal_output_.size()-12000);
    status_ = result.ok ? "Comando ejecutado" : "El comando devolvio un error";
    if (result.exit_requested) close_active();
    return true;
}

const std::vector<DesktopWindow>& DesktopModel::windows() const { return windows_; }
const std::vector<DesktopEntry>& DesktopModel::files() const { return files_; }
const std::vector<LibraryEntry>& DesktopModel::games() const { return game_library_.entries(); }
const std::vector<bool>& DesktopModel::favorites() const { return favorites_; }
std::size_t DesktopModel::game_selection() const { return game_selected_; }
const std::string& DesktopModel::current_directory() const { return file_directory_; }
const std::string& DesktopModel::terminal_output() const { return terminal_output_; }
const std::string& DesktopModel::status() const { return status_; }
std::size_t DesktopModel::selection() const { return selected_; }
DesktopApp DesktopModel::active_app() const { return active_; }
bool DesktopModel::running() const { return running_; }
void DesktopModel::stop() { running_ = false; }

DesktopView::DesktopView(DesktopCanvas& canvas) : canvas_(canvas) {}
void DesktopView::draw(const DesktopModel& model) {
    canvas_.clear(COLOR_BACKGROUND);
    canvas_.rectangle(0,0,1280,42,COLOR_PANEL);
    canvas_.text(24,15,0xffffff,"CelestieMan");
    canvas_.text(1090,15,0xcbd5dc,"Linux Runtime");
    canvas_.rectangle(18,62,210,650,COLOR_PANEL);
    canvas_.text(36,82,0xffffff,"Aplicaciones");
    const char* launcher[] = {"Terminal","Archivos","Sistema","Configuracion"};
    for(int i=0;i<4;++i) {
        const unsigned int bg = model.active_app()==DesktopApp::Launcher && model.selection()==static_cast<std::size_t>(i) ? COLOR_ACCENT : COLOR_PANEL;
        canvas_.rectangle(28,116+i*54,190,44,bg);
        canvas_.text(44,132+i*54,0xffffff,launcher[i]);
    }
    canvas_.rectangle(246,62,1016,650,COLOR_WINDOW);
    canvas_.rectangle(246,62,1016,38,COLOR_ACCENT);
    canvas_.text(266,76,0xffffff,app_name(model.active_app()));
    if (model.active_app()==DesktopApp::Files) {
        canvas_.text(266,116,COLOR_TEXT,model.current_directory());
        const std::vector<DesktopEntry>& entries=model.files();
        for(std::size_t i=0;i<entries.size() && i<25;++i) {
            const int y=152+static_cast<int>(i)*21;
            if(i==model.selection()) canvas_.rectangle(260,y-3,980,20,COLOR_SELECTED);
            canvas_.text(274,y,COLOR_TEXT,(entries[i].directory?"[DIR] ":"      ")+entries[i].name);
        }
    } else if (model.active_app()==DesktopApp::Terminal) {
        canvas_.text(266,118,COLOR_TEXT,"Terminal integrado - comandos integrados del runtime");
        std::istringstream stream(model.terminal_output());
        std::string line; int y=148;
        while(std::getline(stream,line) && y<690) { canvas_.text(270,y,COLOR_TEXT,line); y+=17; }
        canvas_.text(270,680,COLOR_ACCENT,"Usa el teclado en la version de desarrollo; DualShock en el port PS3.");
    } else if (model.active_app()==DesktopApp::System) {
        canvas_.text(270,132,COLOR_TEXT,"CelestieMan Linux Runtime 0.1.0");
        canvas_.text(270,166,COLOR_TEXT,"Tipo: userspace nativo dentro de homebrew");
        canvas_.text(270,194,COLOR_TEXT,"Kernel Linux: no incluido");
        canvas_.text(270,222,COLOR_TEXT,"Binarios Linux ELF: aun no compatibles");
        canvas_.text(270,250,COLOR_TEXT,"RootFS: almacenamiento local de CelestieMan");
    } else if (model.active_app()==DesktopApp::Settings) {
        canvas_.text(270,132,COLOR_TEXT,"Ajustes del escritorio");
        canvas_.text(270,166,COLOR_TEXT,"Resolucion: adaptada a la salida de video PS3");
        canvas_.text(270,194,COLOR_TEXT,"Entrada: DualShock 3 (port nativo pendiente)");
        canvas_.text(270,222,COLOR_TEXT,"Tema: clasico, paneles planos y ventanas sencillas");
    } else {
        canvas_.text(270,132,COLOR_TEXT,"Bienvenido al entorno local.");
        canvas_.text(270,166,COLOR_TEXT,"Abre Terminal para ejecutar comandos integrados.");
        canvas_.text(270,194,COLOR_TEXT,"Abre Archivos para explorar el RootFS.");
    }
    canvas_.rectangle(0,724,1280,36,COLOR_PANEL);
    canvas_.text(20,736,0xffffff,model.status());
    canvas_.text(900,736,0xcbd5dc,"X Abrir  O Volver  START Inicio  SELECT Cerrar");
    canvas_.present();
}

void ConsoleDesktopCanvas::clear(unsigned int) {}
void ConsoleDesktopCanvas::rectangle(int,int,int,int,unsigned int) {}
void ConsoleDesktopCanvas::text(int,int,unsigned int,const std::string&) {}
void ConsoleDesktopCanvas::present() {}
DesktopApplication::DesktopApplication(const AppConfig& config)
    : model_(config), canvas_(), view_(canvas_) {}
void DesktopApplication::draw() {
    view_.draw(model_);
    std::cout << "\n=== CELESTIEMAN DESKTOP PREVIEW ===\n"
              << "Active: " << app_name(model_.active_app()) << "\n"
              << "Status: " << model_.status() << "\n";
}
int DesktopApplication::run() {
    std::string error;
    if (!model_.initialize(&error)) { std::cerr << error << "\n"; return 1; }
    draw();
    std::string input;
    while (model_.running() && std::getline(std::cin,input)) {
        if(input=="w") model_.handle(DesktopAction::Up);
        else if(input=="s") model_.handle(DesktopAction::Down);
        else if(input=="") model_.handle(DesktopAction::Confirm);
        else if(input=="b") model_.handle(DesktopAction::Back);
        else if(input=="h") model_.handle(DesktopAction::Home);
        else if(input=="t") model_.handle(DesktopAction::OpenTerminal);
        else if(input=="f") model_.handle(DesktopAction::OpenFiles);
        else if(input=="y") model_.handle(DesktopAction::OpenSystem);
        else if(input=="r") model_.handle(DesktopAction::Refresh);
        else if(input=="q") model_.stop();
        else if(input.compare(0,2,": ")==0) {
            RuntimeResult result;
            model_.run_terminal_command(input.substr(2),result);
            std::cout << result.output;
        }
        draw();
    }
    return 0;
}
} // namespace celestie
