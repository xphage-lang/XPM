#pragma once
// ============================================================
// XPM — Builder v1.0.0
// Invokes the X-Phage compiler for the current project.
// Reads [build] section from xphage.pkg.
// ============================================================
#include "manifest.hpp"
#include <string>
#include <vector>

namespace xpm {

struct BuildConfig {
    std::string  target;        // "" = host, or "linux-arm64" etc.
    std::string  profile;       // "release" | "debug"
    bool         llvm    = true;
    bool         verbose = false;
    std::vector<std::string> extra_args;
};

struct BuildResult {
    bool        ok = false;
    int         exit_code = 0;
    std::string binary_path;
    std::string error;
};

class Builder {
public:
    explicit Builder(const Manifest& manifest);

    // Build the project using xphage compiler
    BuildResult build(const BuildConfig& cfg = {});

    // Run a named script from [scripts] or a raw command
    int run_script(const std::string& script_or_cmd);

    // Run the built binary
    int run(const std::string& source_file = "src/main.xp0",
            const std::vector<std::string>& args = {});

private:
    const Manifest& manifest_;

    std::string find_xphage() const;
    std::string artifact_path(const BuildConfig& cfg) const;
};

} // namespace xpm
