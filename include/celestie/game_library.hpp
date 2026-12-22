#ifndef CELESTIE_GAME_LIBRARY_HPP
#define CELESTIE_GAME_LIBRARY_HPP
#include <string>
#include <vector>
namespace celestie {
struct LibraryEntry {
    std::string name, title_id, category, version, directory;
};
class GameLibrary {
public:
    bool scan(const std::string& root, std::string* error = 0);
    const std::vector<LibraryEntry>& entries() const;
private:
    std::vector<LibraryEntry> entries_;
};
}
#endif
