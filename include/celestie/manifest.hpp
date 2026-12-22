#ifndef CELESTIE_MANIFEST_HPP
#define CELESTIE_MANIFEST_HPP
#include <string>
namespace celestie {
struct PackageManifest {
    std::string id,name,version,publisher,type,file,sha256,source_file;
    bool valid(std::string* reason = 0) const;
};
bool load_manifest(const std::string& path,PackageManifest& manifest,std::string* error = 0);
}
#endif
