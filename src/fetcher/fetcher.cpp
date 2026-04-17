// ============================================================
// XPM — Fetcher v1.0.0
// Downloads packages from registry, verifies SHA256,
// stores in local cache.
// ============================================================
#include "../../include/xpm/fetcher.hpp"
// stores in local cache.
// ============================================================
#include "../../include/xpm/registry.hpp"
#include "../../include/xpm/cache.hpp"
#include "../../include/xpm/lockfile.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <filesystem>
#include <functional>

namespace fs = std::filesystem;
namespace xpm {

struct FetchResult {
    bool        ok = false;
    std::string cached_path;
    std::string error;
};

class Fetcher {
public:
    using ProgressFn = std::function<void(const std::string& pkg,
                                           uint64_t bytes, uint64_t total)>;

    explicit Fetcher(Cache& cache, RegistryManager& rm,
                     int max_retries = 3)
        : cache_(cache), rm_(rm), max_retries_(max_retries) {}

    void set_progress(ProgressFn fn) { progress_ = std::move(fn); }
    void set_verbose(bool v) { verbose_ = v; }

    // Fetch a specific package version from registry → cache → modules/
    FetchResult fetch(const std::string& registry_name,
                       const std::string& name,
                       const std::string& version,
                       const std::string& expected_sha256 = "") {
        FetchResult result;

        // 1. Already in cache?
        if (cache_.has(registry_name, name, version)) {
            if (verbose_)
                std::cout << "\033[2m[FETCH] Cache hit: "
                          << name << "@" << version << "\033[0m\n";
            result.ok = true;
            result.cached_path = *cache_.get_xh_path(
                registry_name, name, version);
            return result;
        }

        // 2. Get download URL from registry
        auto& client = rm_.get(registry_name);
        auto release = client.fetch_release(name, version);
        if (!release) {
            result.error = "No release found for " + name + "@" + version;
            return result;
        }

        // 3. Download with retries
        std::string tmp_dir  = cache_.root() + "/.tmp";
        std::error_code ec;
        fs::create_directories(tmp_dir, ec);
        std::string tmp_path = tmp_dir + "/" + name + "_" + version + ".xh";

        bool downloaded = false;
        for (int attempt = 1; attempt <= max_retries_; attempt++) {
            std::cout << "\033[1;33m[XPM] ⬇ Downloading "
                      << name << "@" << version;
            if (attempt > 1) std::cout << " (retry " << attempt << ")";
            std::cout << "...\033[0m\n";

            std::string cmd = "curl -L --progress-bar \""
                            + release->xh_url + "\" -o \""
                            + tmp_path + "\"";
            int r = std::system(cmd.c_str());
            if (r == 0) { downloaded = true; break; }

            if (attempt < max_retries_) {
                std::cerr << "\033[1;31m[FETCH] Download failed (attempt "
                          << attempt << "), retrying...\033[0m\n";
            }
        }

        if (!downloaded) {
            result.error = "Download failed after " +
                           std::to_string(max_retries_) + " attempts: " +
                           release->xh_url;
            std::remove(tmp_path.c_str());
            return result;
        }

        // 4. Verify file is not an HTML error page
        std::ifstream test(tmp_path);
        std::string first_line;
        std::getline(test, first_line);
        test.close();
        if (first_line.find("<!") == 0 || first_line.find("<html") == 0) {
            result.error = "Download returned HTML (404?): " + release->xh_url;
            std::remove(tmp_path.c_str());
            return result;
        }

        // 5. SHA256 verification
        std::string sha = expected_sha256.empty()
                        ? release->expected_sha256 : expected_sha256;
        if (!sha.empty()) {
            std::string tmp_sha = tmp_dir + "/.verify.tmp";
            std::string sha_cmd;
#ifdef _WIN32
            sha_cmd = "certutil -hashfile \"" + tmp_path
                    + "\" SHA256 | findstr /v \":\" > \"" + tmp_sha + "\"";
#else
            sha_cmd = "sha256sum \"" + tmp_path
                    + "\" | awk '{print $1}' > \"" + tmp_sha + "\"";
#endif
            std::system(sha_cmd.c_str());
            std::ifstream sf(tmp_sha);
            std::string actual; std::getline(sf, actual);
            sf.close(); std::remove(tmp_sha.c_str());
            while (!actual.empty() &&
                   (actual.back()=='\r'||actual.back()=='\n'||actual.back()==' '))
                actual.pop_back();

            // Strip sha256: prefix if present
            std::string expected = sha;
            if (expected.rfind("sha256:", 0) == 0) expected = expected.substr(7);

            if (actual != expected) {
                result.error = "SHA256 mismatch for " + name + "@" + version
                             + "\n  Expected: " + expected
                             + "\n  Got:      " + actual;
                std::cerr << "\033[1;31m[FETCH] ✖ " << result.error << "\033[0m\n";
                std::remove(tmp_path.c_str());
                return result;
            }
            std::cout << "\033[1;32m[XPM] 🔒 SHA256 verified.\033[0m\n";
        }

        // 6. Store in cache
        bool stored = cache_.store(registry_name, name, version,
                                   tmp_path, sha);
        std::remove(tmp_path.c_str());

        if (!stored) {
            result.error = "Failed to store in cache";
            return result;
        }

        result.ok          = true;
        result.cached_path = *cache_.get_xh_path(registry_name, name, version);
        return result;
    }

    // Fetch all packages in a lockfile
    bool fetch_all(const Lockfile& lf, const std::string& project_dir = ".") {
        bool all_ok = true;
        for (auto& pkg : lf.packages) {
            auto res = fetch(pkg.registry, pkg.name, pkg.version, pkg.checksum);
            if (!res.ok) {
                std::cerr << "\033[1;31m[XPM] ✖ " << res.error << "\033[0m\n";
                all_ok = false;
                continue;
            }
            cache_.install_to(pkg.registry, pkg.name, pkg.version, project_dir);
        }
        return all_ok;
    }

private:
    Cache&           cache_;
    RegistryManager& rm_;
    int              max_retries_ = 3;
    ProgressFn       progress_;
    bool             verbose_     = false;
};

} // namespace xpm
