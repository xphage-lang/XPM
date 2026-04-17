// ============================================================
// XPM — CLI Entry Point v1.0.0
// X-Phage Package Manager — AeonCoreX-Lab/xpm
//
// Usage:
//   xpm init [name]             Create new project
//   xpm install [pkg[@ver]...]  Install dependencies
//   xpm update [pkg...]         Update to newer compatible versions
//   xpm remove <pkg>            Remove a dependency
//   xpm publish                 Publish to registry
//   xpm lock                    Regenerate lockfile
//   xpm check                   Verify lockfile integrity
//   xpm search [query]          Search registry
//   xpm info <pkg>              Show package metadata
//   xpm list                    List installed packages
//   xpm cache list              Show cache contents
//   xpm cache clean             Clean cache
//   xpm cache gc                Remove unused cache entries
//   xpm registry list           Show registries
//   xpm registry add <n> <url>  Add private registry
//   xpm registry remove <n>     Remove registry
//   xpm registry default <n>    Set default registry
//   xpm run <script>            Run a build script
//   xpm version                 Show XPM version
// ============================================================
#include "../../include/xpm/manifest.hpp"
#include "../../include/xpm/lockfile.hpp"
#include "../../include/xpm/registry.hpp"
#include "../../include/xpm/resolver.hpp"
#include "../../include/xpm/cache.hpp"
#include "../../include/xpm/workspace.hpp"
#include "../fetcher/fetcher.cpp"   // single-TU build

#include <iostream>
#include <fstream>
#include <filesystem>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <chrono>

namespace fs = std::filesystem;

// ── Colors ───────────────────────────────────────────────────
static const char* G  = "\033[1;32m";
static const char* R  = "\033[1;31m";
static const char* Y  = "\033[1;33m";
static const char* C  = "\033[1;36m";
static const char* P  = "\033[1;35m";
static const char* DM = "\033[2m";
static const char* NC = "\033[0m";

static void banner() {
    std::cout << P
        << "  ___  __ ____  __  \n"
        << " ( _ )/ _|  _ \\|  \\ \n"
        << "  / _ \\ |_| |_) | (  \n"
        << " \\___/\\__|____/|__/ \n"
        << NC << G << " v1.0.0" << NC
        << "  X-Phage Package Manager\n"
        << DM << "  AeonCoreX-Lab/xpm  ·  "
        << "Registry: AeonCoreX-Lab/xpm-registry" << NC << "\n\n";
}

static void usage() {
    banner();
    std::cout << Y << "Commands:\n" << NC
        << "  init [name]              Create a new X-Phage project\n"
        << "  install [pkg[@ver]...]   Install packages\n"
        << "  update [pkg...]          Update packages\n"
        << "  remove <pkg>             Remove a package\n"
        << "  publish                  Publish to registry\n"
        << "  lock                     Regenerate xphage.lock\n"
        << "  check                    Verify lockfile integrity\n"
        << "  search [query]           Search the registry\n"
        << "  info <pkg>               Show package details\n"
        << "  list                     List installed packages\n"
        << "  run <script>             Run a project script\n"
        << "\n" << Y << "Cache:\n" << NC
        << "  cache list               Show cached packages\n"
        << "  cache clean              Remove all cached packages\n"
        << "  cache gc                 Remove unused cache entries\n"
        << "\n" << Y << "Registry:\n" << NC
        << "  registry list            Show configured registries\n"
        << "  registry add <n> <url>   Add a private registry\n"
        << "  registry remove <n>      Remove a registry\n"
        << "  registry default <n>     Set default registry\n"
        << "\n" << Y << "Options:\n" << NC
        << "  -v, --verbose            Verbose output\n"
        << "  --no-cache               Skip local cache\n"
        << "  --frozen                 Fail if lockfile would change\n"
        << "  --registry <name>        Use specific registry\n"
        << "  --version                Show XPM version\n";
}

// ── Command implementations ───────────────────────────────────

static int cmd_init(const std::string& name_arg, bool verbose) {
    std::string name = name_arg.empty() ?
        fs::current_path().filename().string() : name_arg;

    if (fs::exists("xphage.pkg")) {
        std::cerr << R << "[XPM] xphage.pkg already exists.\n" << NC;
        return 1;
    }

    // Create project structure
    std::error_code ec;
    fs::create_directories("src", ec);
    fs::create_directories("modules", ec);
    fs::create_directories("tests", ec);

    // Create src/main.xp0
    std::ofstream main_file("src/main.xp0");
    main_file << "~link io/console\n\n"
              << "pulse main {\n"
              << "    log_info(\"Hello from " << name << "!\")\n"
              << "}\n";
    main_file.close();

    // Write xphage.pkg
    xpm::Manifest m = xpm::default_manifest(name);
    xpm::save_manifest(m, "xphage.pkg");

    std::cout << G << "✔ Created project: " << name << NC << "\n";
    std::cout << DM << "  src/main.xp0\n  xphage.pkg\n" << NC;
    std::cout << "\nNext steps:\n"
              << "  " << C << "xpm install" << NC << "  — install dependencies\n"
              << "  " << C << "xphage run src/main.xp0" << NC << "  — run project\n";
    return 0;
}

static int cmd_install(const std::vector<std::string>& pkg_specs,
                        bool verbose, bool frozen,
                        const std::string& registry_name) {
    xpm::Cache          cache;
    xpm::RegistryManager& rm = xpm::RegistryManager::global();
    rm.load();

    // Load manifest
    auto mres = xpm::load_manifest();
    if (!mres.ok) {
        for (auto& e : mres.errors)
            std::cerr << R << "[XPM] " << e.message << NC << "\n";
        return 1;
    }
    xpm::Manifest& m = mres.manifest;

    // If packages specified on CLI: add them to manifest first
    for (auto& spec : pkg_specs) {
        size_t at = spec.find('@');
        std::string name    = at != std::string::npos ? spec.substr(0, at) : spec;
        std::string version = at != std::string::npos ? spec.substr(at+1) : "latest";
        std::string reg     = registry_name;

        // Resolve "latest" to a real version
        auto& client = rm.get(reg);
        std::string resolved = version;
        if (version == "latest" || version == "*") {
            std::cout << Y << "[XPM] Resolving " << name << "...\n" << NC;
            auto r = client.resolve_latest(name);
            if (!r) {
                std::cerr << R << "[XPM] ✖ Cannot find package: "
                          << name << NC << "\n";
                return 1;
            }
            resolved = *r;
            std::cout << G << "[XPM] Resolved: " << name << "@"
                      << resolved << NC << "\n";
        }

        auto ds = xpm::DepSpec::from_version(resolved);
        if (!reg.empty()) ds.registry = reg;
        m.dependencies[name] = ds;
    }

    // Resolve full dependency graph
    std::cout << C << "[XPM] Resolving dependencies...\n" << NC;
    xpm::Resolver resolver(rm);
    if (verbose)
        resolver.set_progress([](const std::string& p, const std::string& s){
            std::cout << DM << "  " << p << ": " << s << "\n" << NC;
        });
    resolver.set_verbose(verbose);

    auto t0 = std::chrono::steady_clock::now();
    auto res = resolver.resolve(m);
    auto t1 = std::chrono::steady_clock::now();

    if (!res.ok) {
        for (auto& e : res.errors)
            std::cerr << R << "[XPM] ✖ " << e.message << NC << "\n";
        return 1;
    }

    // Check if lockfile would change (--frozen mode)
    xpm::Lockfile new_lock = res.to_lockfile(rm);
    if (frozen) {
        auto existing = xpm::load_lockfile();
        if (existing.ok) {
            for (auto& pkg : new_lock.packages) {
                auto found = existing.lockfile.find(pkg.name, pkg.version);
                if (!found) {
                    std::cerr << R << "[XPM] ✖ --frozen: lockfile would change "
                              << "(" << pkg.name << "@" << pkg.version << " added)\n"
                              << NC;
                    return 1;
                }
            }
        }
    }

    // Fetch & install all resolved packages
    xpm::Fetcher fetcher(cache, rm);
    fetcher.set_verbose(verbose);
    bool all_ok = fetcher.fetch_all(new_lock, ".");

    if (!all_ok) {
        std::cerr << R << "[XPM] ✖ Some packages failed to download.\n" << NC;
        return 1;
    }

    // Write updated manifest + lockfile
    xpm::save_manifest(m, "xphage.pkg");
    xpm::save_lockfile(new_lock, "xphage.lock");

    double ms = std::chrono::duration<double, std::milli>(t1-t0).count();
    std::cout << G << "\n✔ " << new_lock.packages.size()
              << " package(s) installed" << NC
              << DM << " (" << (int)ms << " ms)" << NC << "\n";
    return 0;
}

static int cmd_update(const std::vector<std::string>& pkgs, bool verbose) {
    auto mres = xpm::load_manifest();
    if (!mres.ok) return 1;
    auto lres = xpm::load_lockfile();

    xpm::Cache cache;
    xpm::RegistryManager& rm = xpm::RegistryManager::global();
    rm.load();

    xpm::Resolver resolver(rm);
    resolver.set_verbose(verbose);
    auto res = resolver.update(mres.manifest,
                                lres.ok ? lres.lockfile : xpm::Lockfile{},
                                pkgs);
    if (!res.ok) {
        for (auto& e : res.errors)
            std::cerr << R << "[XPM] ✖ " << e.message << NC << "\n";
        return 1;
    }

    xpm::Lockfile new_lock = res.to_lockfile(rm);
    xpm::Fetcher fetcher(cache, rm);
    fetcher.fetch_all(new_lock, ".");
    xpm::save_lockfile(new_lock, "xphage.lock");

    std::cout << G << "✔ Updated " << new_lock.packages.size()
              << " package(s).\n" << NC;
    return 0;
}

static int cmd_remove(const std::string& name) {
    auto mres = xpm::load_manifest();
    if (!mres.ok) { std::cerr << R << "[XPM] xphage.pkg not found.\n" << NC; return 1; }
    auto& m = mres.manifest;

    if (!m.dependencies.count(name) && !m.dev_dependencies.count(name)) {
        std::cerr << R << "[XPM] Package not found in manifest: " << name << NC << "\n";
        return 1;
    }
    m.dependencies.erase(name);
    m.dev_dependencies.erase(name);

    // Remove from modules/
    std::error_code ec;
    fs::remove_all("modules/" + name, ec);

    // Remove from lockfile
    auto lres = xpm::load_lockfile();
    if (lres.ok) {
        lres.lockfile.remove(name);
        xpm::save_lockfile(lres.lockfile);
    }

    xpm::save_manifest(m);
    std::cout << G << "✔ Removed: " << name << NC << "\n";
    return 0;
}

static int cmd_publish(bool verbose) {
    auto mres = xpm::load_manifest();
    if (!mres.ok || !mres.manifest.package.valid()) {
        std::cerr << R << "[XPM] Valid xphage.pkg required for publish.\n" << NC;
        return 1;
    }
    auto& pkg = mres.manifest.package;
    std::string xh_path = "modules/" + pkg.name + "/" + pkg.name + ".xh";

    if (!fs::exists(xh_path)) {
        std::cerr << R << "[XPM] ✖ Source not found: " << xh_path << NC << "\n";
        std::cerr << DM << "  Create your .xh file at " << xh_path << "\n" << NC;
        return 1;
    }

    xpm::RegistryManager& rm = xpm::RegistryManager::global();
    rm.load();
    bool ok = rm.get().publish(xh_path, pkg.name, pkg.version, pkg.description);
    return ok ? 0 : 1;
}

static int cmd_lock(bool verbose) {
    auto mres = xpm::load_manifest();
    if (!mres.ok) return 1;

    xpm::Cache cache;
    xpm::RegistryManager& rm = xpm::RegistryManager::global();
    rm.load();

    xpm::Resolver resolver(rm);
    if (verbose) resolver.set_verbose(true);
    auto res = resolver.resolve(mres.manifest);

    if (!res.ok) {
        for (auto& e : res.errors) std::cerr << R << "[XPM] " << e.message << NC << "\n";
        return 1;
    }

    xpm::Lockfile lf = res.to_lockfile(rm);
    xpm::save_lockfile(lf);
    std::cout << G << "✔ xphage.lock written ("
              << lf.packages.size() << " package(s)).\n" << NC;
    return 0;
}

static int cmd_check() {
    auto lres = xpm::load_lockfile();
    if (!lres.ok) {
        std::cerr << R << "[XPM] xphage.lock not found. Run 'xpm lock'.\n" << NC;
        return 1;
    }
    xpm::Cache cache;
    auto failures = lres.lockfile.verify_all(cache.root());
    if (failures.empty()) {
        std::cout << G << "✔ All " << lres.lockfile.packages.size()
                  << " package(s) verified.\n" << NC;
        return 0;
    }
    std::cerr << R << "[XPM] ✖ Integrity failures:\n" << NC;
    for (auto& f : failures) std::cerr << "  " << f << "\n";
    return 1;
}

static int cmd_search(const std::string& query) {
    xpm::RegistryManager& rm = xpm::RegistryManager::global();
    rm.load();
    std::cout << C << "[XPM] Searching registry...\n" << NC;
    auto results = rm.get().search(query);
    if (results.empty()) {
        std::cout << "[XPM] No packages found";
        if (!query.empty()) std::cout << " for '" << query << "'";
        std::cout << ".\n";
        return 0;
    }
    std::cout << G << results.size() << " package(s) found:\n" << NC;
    for (auto& p : results)
        std::cout << "  " << C << p.name << NC << " @ "
                  << p.latest_version << "\n";
    return 0;
}

static int cmd_info(const std::string& name) {
    xpm::RegistryManager& rm = xpm::RegistryManager::global();
    rm.load();
    auto meta = rm.get().fetch_meta(name);
    if (!meta) {
        std::cerr << R << "[XPM] Package not found: " << name << NC << "\n";
        return 1;
    }
    std::cout << C << meta->name << NC << "\n";
    std::cout << "  Latest:    " << meta->latest_version << "\n";
    if (!meta->description.empty())
        std::cout << "  Desc:      " << meta->description << "\n";
    std::cout << "  Versions:  ";
    for (size_t i = 0; i < std::min(meta->all_versions.size(), (size_t)10); i++) {
        if (i) std::cout << ", ";
        std::cout << meta->all_versions[i];
    }
    if (meta->all_versions.size() > 10)
        std::cout << " +" << meta->all_versions.size() - 10 << " more";
    std::cout << "\n";
    return 0;
}

static int cmd_list() {
    auto lres = xpm::load_lockfile();
    if (!lres.ok || lres.lockfile.packages.empty()) {
        std::cout << DM << "(no packages installed)\n" << NC;
        return 0;
    }
    std::cout << C << lres.lockfile.packages.size() << " installed package(s):\n" << NC;
    for (auto& p : lres.lockfile.packages)
        std::cout << "  " << p.name << " " << G << p.version << NC
                  << DM << " [" << p.registry << "]\n" << NC;
    return 0;
}

// ── Main ─────────────────────────────────────────────────────
int main(int argc, char* argv[]) {
    if (argc < 2) { usage(); return 0; }

    bool verbose       = false;
    bool frozen        = false;
    bool no_cache      = false;
    std::string registry_flag;
    std::vector<std::string> positional;

    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "-v" || a == "--verbose")  verbose = true;
        else if (a == "--frozen")           frozen  = true;
        else if (a == "--no-cache")         no_cache = true;
        else if ((a == "--registry") && i+1 < argc)
                                            registry_flag = argv[++i];
        else if (a == "--version" || a == "version") {
            std::cout << "XPM v1.0.0 (X-Phage Package Manager)\n"
                      << "Registry: AeonCoreX-Lab/xpm-registry\n";
            return 0;
        }
        else positional.push_back(a);
    }

    if (positional.empty()) { usage(); return 0; }

    std::string cmd = positional[0];
    std::vector<std::string> args(positional.begin()+1, positional.end());

    if (cmd == "init") {
        return cmd_init(args.empty() ? "" : args[0], verbose);
    }
    else if (cmd == "install" || cmd == "add") {
        return cmd_install(args, verbose, frozen, registry_flag);
    }
    else if (cmd == "update" || cmd == "upgrade") {
        return cmd_update(args, verbose);
    }
    else if (cmd == "remove" || cmd == "rm" || cmd == "uninstall") {
        if (args.empty()) { std::cerr << R << "[XPM] Usage: xpm remove <pkg>\n" << NC; return 1; }
        return cmd_remove(args[0]);
    }
    else if (cmd == "publish") {
        return cmd_publish(verbose);
    }
    else if (cmd == "lock") {
        return cmd_lock(verbose);
    }
    else if (cmd == "check" || cmd == "verify") {
        return cmd_check();
    }
    else if (cmd == "search") {
        return cmd_search(args.empty() ? "" : args[0]);
    }
    else if (cmd == "info" || cmd == "show") {
        if (args.empty()) { std::cerr << R << "[XPM] Usage: xpm info <pkg>\n" << NC; return 1; }
        return cmd_info(args[0]);
    }
    else if (cmd == "list" || cmd == "ls") {
        return cmd_list();
    }
    else if (cmd == "cache") {
        xpm::Cache cache;
        std::string sub = args.empty() ? "list" : args[0];
        if (sub == "list")  { cache.print_summary(); return 0; }
        if (sub == "clean") { cache.clean(); std::cout << G << "✔ Cache cleared.\n" << NC; return 0; }
        if (sub == "gc")    { size_t n = cache.gc(); std::cout << G << "✔ Removed " << n << " entries.\n" << NC; return 0; }
        std::cerr << R << "[XPM] Unknown cache subcommand: " << sub << NC << "\n"; return 1;
    }
    else if (cmd == "registry") {
        xpm::RegistryManager& rm = xpm::RegistryManager::global();
        rm.load();
        std::string sub = args.empty() ? "list" : args[0];
        if (sub == "list")   { rm.print_all(); return 0; }
        if (sub == "add" && args.size() >= 3) {
            xpm::RegistryConfig c; c.name = args[1]; c.url = args[2]; c.is_github = false;
            rm.add(c); rm.save();
            std::cout << G << "✔ Registry added: " << c.name << "\n" << NC; return 0;
        }
        if (sub == "remove" && args.size() >= 2) {
            rm.remove(args[1]); rm.save();
            std::cout << G << "✔ Registry removed: " << args[1] << "\n" << NC; return 0;
        }
        if (sub == "default" && args.size() >= 2) {
            if (args[1] == "github") rm.reset_default();
            else rm.set_default(args[1]);
            rm.save();
            std::cout << G << "✔ Default registry: " << args[1] << "\n" << NC; return 0;
        }
        std::cerr << R << "[XPM] Usage: xpm registry list|add|remove|default\n" << NC; return 1;
    }
    else if (cmd == "run") {
        if (args.empty()) { std::cerr << R << "[XPM] Usage: xpm run <script>\n" << NC; return 1; }
        return std::system(args[0].c_str());
    }
    else if (cmd == "help" || cmd == "--help" || cmd == "-h") {
        usage(); return 0;
    }
    else {
        std::cerr << R << "[XPM] Unknown command: " << cmd << NC << "\n";
        std::cerr << DM << "Run 'xpm help' for usage.\n" << NC;
        return 1;
    }
}
