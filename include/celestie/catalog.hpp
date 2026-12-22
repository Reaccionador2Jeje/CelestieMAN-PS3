#ifndef CELESTIE_CATALOG_HPP
#define CELESTIE_CATALOG_HPP
#include "celestie/manifest.hpp"
#include <string>
#include <vector>
namespace celestie {
struct CatalogItem { PackageManifest manifest; bool package_file_present; std::string package_path; };
class PackageCatalog {
public:
    bool scan(const std::string& root,std::string* error = 0);
    const std::vector<CatalogItem>& items() const;
private:
    std::vector<CatalogItem> items_;
};
}
#endif
