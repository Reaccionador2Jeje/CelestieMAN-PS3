#ifndef CELESTIE_UI_HPP
#define CELESTIE_UI_HPP
#include "celestie/config.hpp"
#include <string>
#include <vector>
namespace celestie {
enum class UiPage { Home, Library, Packages, RemoteUbuntu, Storage, Settings, About };
enum class UiAction { Up, Down, Left, Right, Confirm, Back, Refresh, Quit, None };
struct UiItem { std::string label, detail; UiPage page; };
class UiModel {
public:
    explicit UiModel(const AppConfig& config);
    UiPage page() const;
    std::size_t selection() const;
    const std::vector<UiItem>& items() const;
    std::string page_title() const;
    std::string status() const;
    void handle(UiAction action);
    void refresh();
private:
    const AppConfig& config_;
    UiPage page_;
    std::size_t selected_;
    bool running_;
    std::vector<UiItem> items_;
    std::string status_;
    void rebuild();
    void enter_selected();
    void go_home();
};
class UiRenderer {
public:
    virtual ~UiRenderer() {}
    virtual void begin(const std::string& title, const std::string& status) = 0;
    virtual void item(std::size_t index, const UiItem& value, bool selected) = 0;
    virtual void end(const std::string& footer) = 0;
};
class ConsoleRenderer : public UiRenderer {
public:
    void begin(const std::string& title, const std::string& status);
    void item(std::size_t index, const UiItem& value, bool selected);
    void end(const std::string& footer);
};
class UiApplication {
public:
    UiApplication(const AppConfig& config, UiRenderer& renderer);
    int run();
private:
    UiModel model_;
    UiRenderer& renderer_;
    void draw();
};
}
#endif
