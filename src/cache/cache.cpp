// ============================================================
// XPM — Local Cache v1.0.0
// ============================================================
#include "../../include/xpm/cache.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <cstdlib>
#include <cstring>
#include <algorithm>

namespace fs = std::filesystem;
namespace xpm {

static std::string home_dir() {
    const char* h = std::getenv("HOME");
    if (h) return h;
#ifdef _WIN32
    const char* ud = std::getenv("USERPROFILE");
    if (ud) return ud;
#endif
    return ".";
}

Cache::Cache(std::string root) {
    if (root.empty()) root_ = home_dir() + "/.xpm/cache";
    else root_ = std::move(root);
    std::error_code ec;
    fs::create_directories(root_, ec);
}

std::string Cache::entry_dir(const std::string& registry,
                              const std::string& name,
                              const std::string& version) const {
    return root_ + "/" + registry + "/" + name + "/" + version;
}

bool Cache::verify_sha256(const std::string& file_path,
                           const std::string& expected) const {
    if (expected.empty()) return true;
    std::string actual_exp = expected;
    if (actual_exp.rfind("sha256:", 0) == 0) actual_exp = actual_exp.substr(7);

    std::string tmp = root_ + "/.verify.tmp";
    std::string cmd;
#ifdef _WIN32
    cmd = "certutil -hashfile \"" + file_path
        + "\" SHA256 | findstr /v \":\" > \"" + tmp + "\"";
#else
    cmd = "sha256sum \"" + file_path + "\" | awk '{print $1}' > \"" + tmp + "\"";
#endif
    std::system(cmd.c_str());

    std::ifstream f(tmp);
    std::string actual; std::getline(f, actual);
    f.close(); std::remove(tmp.c_str());

    while (!actual.empty() &&
           (actual.back()=='\r'||actual.back()=='\n'||actual.back()==' '))
        actual.pop_back();

    return actual == actual_exp;
}

bool Cache::has(const std::string& registry,
                const std::string& name,
                const std::string& version) const {
    std::string dir = entry_dir(registry, name, version);
    std::string xh  = dir + "/" + name + ".xh";
    std::error_code ec;
    return fs::exists(xh, ec);
}

std::optional<std::string> Cache::get_xh_path(const std::string& registry,
                                                const std::string& name,
                                                const std::string& version) const {
    std::string dir = entry_dir(registry, name, version);
    std::string xh  = dir + "/" + name + ".xh";
    std::error_code ec;
    if (!fs::exists(xh, ec)) return std::nullopt;
    return xh;
}

bool Cache::store(const std::string& registry,
                  const std::string& name,
                  const std::string& version,
                  const std::string& src_xh_path,
                  const std::string& expected_sha256) {
    // Verify before storing
    if (!expected_sha256.empty() && !verify_sha256(src_xh_path, expected_sha256)) {
        std::cerr << "\033[1;31m[CACHE] ✖ SHA256 mismatch for "
                  << name << "@" << version << "\033[0m\n";
        return false;
    }

    std::string dir = entry_dir(registry, name, version);
    std::error_code ec;
    fs::create_directories(dir, ec);

    std::string dest = dir + "/" + name + ".xh";
    fs::copy_file(src_xh_path, dest,
                  fs::copy_options::overwrite_existing, ec);
    if (ec) {
        std::cerr << "[CACHE] ✖ Copy failed: " << ec.message() << "\n";
        return false;
    }

    // Store checksum
    if (!expected_sha256.empty()) {
        std::ofstream sf(dir + "/" + name + ".sha256");
        sf << expected_sha256 << "\n";
    }

    // Write meta
    std::ofstream mf(dir + "/meta.toml");
    mf << "name     = \"" << name    << "\"\n";
    mf << "version  = \"" << version << "\"\n";
    mf << "registry = \"" << registry << "\"\n";
    if (!expected_sha256.empty())
        mf << "checksum = \"" << expected_sha256 << "\"\n";

    return true;
}

bool Cache::install_to(const std::string& registry,
                        const std::string& name,
                        const std::string& version,
                        const std::string& project_dir) {
    auto src = get_xh_path(registry, name, version);
    if (!src) {
        std::cerr << "[CACHE] ✖ Not cached: " << name << "@" << version << "\n";
        return false;
    }

    std::string dest_dir = project_dir + "/modules/" + name;
    std::error_code ec;
    fs::create_directories(dest_dir, ec);

    std::string dest = dest_dir + "/" + name + ".xh";
    fs::copy_file(*src, dest, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        std::cerr << "[CACHE] ✖ Install failed: " << ec.message() << "\n";
        return false;
    }

    std::cout << "\033[1;32m[XPM] ✔ Installed: " << name << "@" << version
              << " → " << dest << "\033[0m\n";
    return true;
}

bool Cache::evict(const std::string& registry,
                  const std::string& name,
                  const std::string& version) {
    std::string dir = entry_dir(registry, name, version);
    std::error_code ec;
    fs::remove_all(dir, ec);
    return !ec;
}

bool Cache::evict_all(const std::string& name) {
    bool ok = true;
    std::error_code ec;
    for (auto& reg_entry : fs::directory_iterator(root_, ec)) {
        std::string pkg_dir = reg_entry.path().string() + "/" + name;
        if (fs::is_directory(pkg_dir, ec))
            fs::remove_all(pkg_dir, ec);
    }
    return ok;
}

bool Cache::clean() {
    std::error_code ec;
    fs::remove_all(root_, ec);
    fs::create_directories(root_, ec);
    return !ec;
}

size_t Cache::gc(const std::vector<std::string>&) {
    // Simplified GC: removes entries with no meta.toml
    size_t removed = 0;
    std::error_code ec;
    for (auto& reg : fs::directory_iterator(root_, ec)) {
        if (!reg.is_directory()) continue;
        for (auto& pkg : fs::directory_iterator(reg.path(), ec)) {
            if (!pkg.is_directory()) continue;
            for (auto& ver : fs::directory_iterator(pkg.path(), ec)) {
                if (!ver.is_directory()) continue;
                if (!fs::exists(ver.path() / "meta.toml", ec)) {
                    fs::remove_all(ver.path(), ec);
                    removed++;
                }
            }
        }
    }
    return removed;
}

std::vector<CacheEntry> Cache::list_all() const {
    std::vector<CacheEntry> entries;
    std::error_code ec;
    if (!fs::exists(root_, ec)) return entries;
    for (auto& reg : fs::directory_iterator(root_, ec)) {
        if (!reg.is_directory()) continue;
        std::string registry = reg.path().filename().string();
        for (auto& pkg : fs::directory_iterator(reg.path(), ec)) {
            if (!pkg.is_directory()) continue;
            std::string name = pkg.path().filename().string();
            for (auto& ver : fs::directory_iterator(pkg.path(), ec)) {
                if (!ver.is_directory()) continue;
                std::string version = ver.path().filename().string();
                std::string xh = ver.path().string() + "/" + name + ".xh";
                if (!fs::exists(xh, ec)) continue;

                CacheEntry e;
                e.registry = registry;
                e.name     = name;
                e.version  = version;
                e.xh_path  = xh;
                e.size     = fs::file_size(xh, ec);
                entries.push_back(e);
            }
        }
    }
    return entries;
}

uint64_t Cache::total_size() const {
    uint64_t total = 0;
    std::error_code ec;
    for (auto& e : fs::recursive_directory_iterator(root_, ec)) {
        if (e.is_regular_file(ec))
            total += fs::file_size(e.path(), ec);
    }
    return total;
}

void Cache::print_summary() const {
    auto entries = list_all();
    std::cout << "\033[1;34m[XPM Cache]\033[0m " << root_ << "\n";
    std::cout << "  " << entries.size() << " package(s) cached\n";
    uint64_t sz = total_size();
    if (sz < 1024)        std::cout << "  Size: " << sz << " B\n";
    else if (sz < 1<<20)  std::cout << "  Size: " << sz/1024 << " KB\n";
    else                  std::cout << "  Size: " << sz/(1<<20) << " MB\n";

    for (auto& e : entries)
        std::cout << "  " << e.registry << "/" << e.name
                  << "@" << e.version << "\n";
}

} // namespace xpm
