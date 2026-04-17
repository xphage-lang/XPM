// ============================================================
// XPM Auth v1.0.0
// ============================================================
#include "../../include/xpm/auth.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;
namespace xpm {

Auth::Auth() {
    creds_path_ = credentials_path();
    load();
}

Auth& Auth::global() {
    static Auth inst;
    return inst;
}

std::string Auth::credentials_path() const {
    const char* h = std::getenv("HOME");
    if (!h) h = ".";
    return std::string(h) + "/.xpm/credentials.toml";
}

std::string Auth::env_var_name(const std::string& registry) const {
    std::string env = registry + "_TOKEN";
    for (auto& c : env) {
        c = (c == '-') ? '_' : toupper(c);
    }
    return env;
}

std::string Auth::token(const std::string& registry) const {
    // 1. Check env var: MYORG_TOKEN
    std::string env = env_var_name(registry);
    const char* t = std::getenv(env.c_str());
    if (t && *t) return t;

    // 2. Check credentials file
    auto it = tokens_.find(registry);
    if (it != tokens_.end() && !it->second.empty())
        return it->second;

    // 3. Fallback: GITHUB_TOKEN for github-based registries
    const char* gh = std::getenv("GITHUB_TOKEN");
    if (gh && *gh) return gh;

    return "";
}

bool Auth::has_token(const std::string& registry) const {
    return !token(registry).empty();
}

bool Auth::set_token(const std::string& registry, const std::string& tok) {
    tokens_[registry] = tok;
    return save();
}

bool Auth::clear_token(const std::string& registry) {
    tokens_.erase(registry);
    return save();
}

bool Auth::load(const std::string& path) {
    std::string p = path.empty() ? creds_path_ : path;
    std::ifstream f(p);
    if (!f.is_open()) return false;

    std::string line;
    bool in_tokens = false;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (line == "[tokens]") { in_tokens = true; continue; }
        if (!line.empty() && line[0] == '[') { in_tokens = false; continue; }
        if (!in_tokens) continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);
        while (!k.empty() && k.back() == ' ') k.pop_back();
        while (!v.empty() && v.front() == ' ') v.erase(v.begin());
        if (!v.empty() && v.front() == '"') v.erase(v.begin());
        if (!v.empty() && v.back()  == '"') v.pop_back();
        if (!k.empty() && !v.empty()) tokens_[k] = v;
    }
    return true;
}

bool Auth::save(const std::string& path) const {
    std::string p = path.empty() ? creds_path_ : path;
    std::error_code ec;
    fs::create_directories(fs::path(p).parent_path(), ec);
    std::ofstream f(p);
    if (!f.is_open()) return false;
    f << "# XPM credentials — keep private, do not commit\n\n";
    f << "[tokens]\n";
    for (auto& [reg, tok] : tokens_)
        f << reg << " = \"" << tok << "\"\n";
// chmod 600 on unix
#ifndef _WIN32
    std::system(("chmod 600 \"" + p + "\" 2>/dev/null").c_str());
#endif
    return true;
}

void Auth::print() const {
    std::cout << "\033[1;34m[XPM] Auth tokens:\033[0m\n";
    if (tokens_.empty()) {
        std::cout << "  (none stored — using env vars)\n";
        return;
    }
    for (auto& [reg, tok] : tokens_) {
        std::string masked = tok.size() > 8
            ? tok.substr(0, 4) + "****" + tok.substr(tok.size() - 4)
            : "****";
        std::cout << "  " << reg << " = " << masked << "\n";
    }
}

} // namespace xpm
