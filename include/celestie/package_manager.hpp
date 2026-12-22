#ifndef CELESTIE_PACKAGE_MANAGER_HPP
#define CELESTIE_PACKAGE_MANAGER_HPP
#include "celestie/catalog.hpp"
#include <string>
namespace celestie {
class PackageManager {
public:
    explicit PackageManager(const std::string& inbox);
    bool verify(const CatalogItem& item, std::string* error = 0) const;
    bool stage(const CatalogItem& item, std::string* destination = 0,
               std::string* error = 0) const;
private:
    std::string inbox_;
};
}
#endif
