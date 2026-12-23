#ifndef CELESTIE_DESKTOP_HPP
#define CELESTIE_DESKTOP_HPP

#include "celestie/config.hpp"
#include "celestie/linux_runtime.hpp"
#include "celestie/game_library.hpp"
#include <string>
#include <vector>
#include <set>

namespace celestie {

enum class DesktopApp { Desktop, GameCenter, Applications, Launcher, Terminal, Files, System, Settings };
enum class GameFilter { All, Favorites, Homebrew, Tools, Emulators };
enum class GameSort { Name, Category, TitleId };
enum class DesktopAction {
    Up, Down, Left, Right, Confirm, Back, Home, Close, ToggleFavorite,
    OpenGames, OpenApplications, OpenTerminal, OpenFiles, OpenSystem, OpenSettings,
    Refresh, CycleGameFilter, CycleGameSort, ToggleGameDetails, None
};

struct DesktopEntry {
    std::string name;
    std::string path;
    bool directory;
    unsigned long long size;
};

struct DesktopWindow {
    DesktopApp app;
    std::string title;
    bool visible;
    bool focused;
};

class DesktopModel {
public:
    explicit DesktopModel(const AppConfig& config);
    bool initialize(std::string* error = 0);
    void handle(DesktopAction action);
    void refresh_files();
    void refresh_games();
    void load_favorites();
    bool save_favorites() const;
    void rebuild_favorite_flags();
    void rebuild_visible_games();
    bool run_terminal_command(const std::string& command, RuntimeResult& result);
    const std::vector<DesktopWindow>& windows() const;
    const std::vector<DesktopEntry>& files() const;
    const std::vector<LibraryEntry>& games() const;
    const std::vector<bool>& favorites() const;
    const std::vector<std::size_t>& visible_games() const;
    GameFilter game_filter() const;
    GameSort game_sort() const;
    bool game_details_visible() const;
    std::size_t game_selection() const;
    const std::string& current_directory() const;
    const std::string& terminal_output() const;
    const std::string& status() const;
    std::size_t selection() const;
    DesktopApp active_app() const;
    bool running() const;
    void stop();

private:
    const AppConfig& config_;
    LinuxRuntime runtime_;
    GameLibrary game_library_;
    std::vector<bool> favorites_;
    std::vector<std::size_t> visible_games_;
    GameFilter game_filter_;
    GameSort game_sort_;
    bool game_details_visible_;
    std::set<std::string> favorite_keys_;
    std::string favorites_file_;
    bool favorites_loaded_;
    std::size_t game_selected_;
    std::vector<DesktopWindow> windows_;
    std::vector<DesktopEntry> files_;
    std::string file_directory_;
    std::string terminal_output_;
    std::string status_;
    std::size_t selected_;
    DesktopApp active_;
    bool initialized_;
    bool running_;

    void open(DesktopApp app);
    void focus(DesktopApp app);
    void close_active();
    void navigate_directory(const std::string& path);
    void activate_selection();
    void activate_game();
    std::string virtual_to_host(const std::string& path) const;
};

class DesktopCanvas {
public:
    virtual ~DesktopCanvas() {}
    virtual void clear(unsigned int color) = 0;
    virtual void rectangle(int x, int y, int width, int height,
                           unsigned int color) = 0;
    virtual void text(int x, int y, unsigned int color,
                      const std::string& value) = 0;
    virtual void present() = 0;
};

class DesktopView {
public:
    explicit DesktopView(DesktopCanvas& canvas);
    void draw(const DesktopModel& model);
private:
    DesktopCanvas& canvas_;
};

class ConsoleDesktopCanvas : public DesktopCanvas {
public:
    void clear(unsigned int color);
    void rectangle(int x, int y, int width, int height, unsigned int color);
    void text(int x, int y, unsigned int color, const std::string& value);
    void present();
};

class DesktopApplication {
public:
    explicit DesktopApplication(const AppConfig& config);
    int run();
private:
    DesktopModel model_;
    ConsoleDesktopCanvas canvas_;
    DesktopView view_;
    void draw();
};

} // namespace celestie
#endif
