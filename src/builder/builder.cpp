// ============================================================
// XPM Builder v1.0.0
// ============================================================
#include "../../include/xpm/builder.hpp"
#include <iostream>
#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;
namespace xpm {

Builder::Builder(const Manifest& m) : manifest_(m) {}

std::string Builder::find_xphage() const {
    // Check common locations
    for (auto& p : {"xphage", "./build/xphage", "/usr/local/bin/xphage"}) {
        if (std::system((std::string("which ") + p + " >/dev/null 2>&1").c_str()) == 0
            || fs::exists(p))
            return p;
    }
    return "xphage";
}

std::string Builder::artifact_path(const BuildConfig& cfg) const {
    std::string name = manifest_.package.name;
    std::string dir  = "build/" + cfg.profile;
    std::error_code ec;
    fs::create_directories(dir, ec);
#ifdef _WIN32
    return dir + "/" + name + ".exe";
#else
    return dir + "/" + name;
#endif
}

BuildResult Builder::build(const BuildConfig& cfg) {
    BuildResult result;
    std::string xphage = find_xphage();

    // Determine source: build.script from manifest or default
    std::string src = manifest_.build.script.empty()
                    ? "src/main.xp0"
                    : manifest_.build.script;

    std::string out = artifact_path(cfg);
    std::string cmd = xphage + " build " + src + " -o " + out;

    if (!cfg.target.empty())  cmd += " --target " + cfg.target;
    if (cfg.profile == "debug" || !cfg.llvm) cmd += " --no-llvm";
    if (cfg.verbose) cmd += " --verbose";

    for (auto& a : cfg.extra_args) cmd += " " + a;

    std::cout << "\033[1;33m[XPM] Building " << manifest_.package.name
              << " v" << manifest_.package.version << "...\033[0m\n";
    if (cfg.verbose) std::cout << "\033[2m  " << cmd << "\033[0m\n";

    result.exit_code = std::system(cmd.c_str());
    result.ok        = (result.exit_code == 0);
    result.binary_path = out;

    if (result.ok)
        std::cout << "\033[1;32m[XPM] ✔ Built: " << out << "\033[0m\n";
    else
        result.error = "Build failed (exit " +
                       std::to_string(result.exit_code) + ")";
    return result;
}

int Builder::run_script(const std::string& script) {
    std::cout << "\033[1;33m[XPM] Running: " << script << "\033[0m\n";
    return std::system(script.c_str());
}

int Builder::run(const std::string& source_file,
                  const std::vector<std::string>& args) {
    std::string xphage = find_xphage();
    std::string cmd    = xphage + " run " + source_file;
    for (auto& a : args) cmd += " " + a;
    return std::system(cmd.c_str());
}

} // namespace xpm
