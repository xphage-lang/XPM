// ============================================================
// XPM — Manifest Parser v1.0.0
// Parses xphage.pkg (TOML-like format)
// ============================================================
#include "../../include/xpm/manifest.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cstring>

namespace xpm {

// ── Micro TOML-like parser ────────────────────────────────────
struct Parser {
    const std::string& src;
    size_t   pos  = 0;
    uint32_t line = 1;

    char peek(int off = 0) const {
        size_t i = pos + off;
        return i < src.size() ? src[i] : '\0';
    }
    char next() {
        char c = src[pos++];
        if (c == '\n') line++;
        return c;
    }
    void skip_ws() {
        while (pos < src.size() && (peek()==' '||peek()=='\t')) pos++;
    }
    void skip_line() {
        while (pos < src.size() && peek() != '\n') pos++;
        if (pos < src.size()) next(); // consume \n
    }
    std::string read_key() {
        skip_ws();
        std::string k;
        while (pos < src.size() && peek() != '=' && peek() != '\n'
               && peek() != '#' && peek() != '[' && peek() != ']') {
            k += next();
        }
        // trim right
        while (!k.empty() && (k.back() == ' ' || k.back() == '\t'))
            k.pop_back();
        return k;
    }
    std::string read_value() {
        skip_ws();
        if (peek() == '=') next(); // consume =
        skip_ws();
        std::string v;
        if (peek() == '"') {
            next(); // opening "
            while (pos < src.size() && peek() != '"') {
                if (peek() == '\\') { next(); v += next(); }
                else v += next();
            }
            if (peek() == '"') next(); // closing "
        } else if (peek() == '[') {
            // Array: ["a", "b", ...]
            next(); // [
            v = "[";
            while (pos < src.size() && peek() != ']') {
                skip_ws();
                if (peek() == '"') {
                    next();
                    std::string item;
                    while (pos < src.size() && peek() != '"') item += next();
                    if (peek() == '"') next();
                    if (v.size() > 1) v += ",";
                    v += item;
                } else if (peek() == ',') {
                    next();
                } else {
                    next();
                }
            }
            if (peek() == ']') next();
            v += "]";
        } else if (peek() == '{') {
            // Inline table: { version = "1.0", registry = "myorg" }
            v = "{";
            next(); // {
            while (pos < src.size() && peek() != '}') v += next();
            if (peek() == '}') { v += '}'; next(); }
        } else {
            while (pos < src.size() && peek() != '\n' && peek() != '#') {
                v += next();
            }
            while (!v.empty() && (v.back()==' '||v.back()=='\t')) v.pop_back();
        }
        return v;
    }
};

// Split array literal "[a,b,c]" → {"a","b","c"}
static std::vector<std::string> split_array(const std::string& s) {
    std::vector<std::string> out;
    if (s.size() < 2 || s.front() != '[') return out;
    std::string inner = s.substr(1, s.size() - (s.back() == ']' ? 2 : 1));
    std::istringstream ss(inner);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        while (!tok.empty() && (tok.front()==' '||tok.front()=='"')) tok.erase(tok.begin());
        while (!tok.empty() && (tok.back()==' '||tok.back()=='"')) tok.pop_back();
        if (!tok.empty()) out.push_back(tok);
    }
    return out;
}

// Parse inline dep spec: "1.2.0" or { version="1.0", registry="myorg" }
static DepSpec parse_dep_spec(const std::string& raw) {
    if (raw.empty() || raw[0] != '{') {
        // plain version string: "1.2.0" | "*" | "latest"
        std::string v = raw;
        while (!v.empty() && (v.front()=='"'||v.front()==' ')) v.erase(v.begin());
        while (!v.empty() && (v.back()=='"'||v.back()==' ')) v.pop_back();
        return DepSpec::from_version(v);
    }
    // inline table
    DepSpec spec;
    std::string content = raw.substr(1, raw.size()-2);

    auto get_field = [&](const std::string& key) -> std::string {
        size_t p = content.find(key + " = \"");
        if (p == std::string::npos) p = content.find(key + "=\"");
        if (p == std::string::npos) return "";
        p = content.find('"', p) + 1;
        size_t end = content.find('"', p);
        return content.substr(p, end - p);
    };

    std::string v = get_field("version");
    std::string path = get_field("path");
    std::string git  = get_field("git");

    if (!path.empty()) {
        spec = DepSpec::from_path(path);
    } else if (!git.empty()) {
        spec = DepSpec::from_git(git, get_field("tag"));
        spec.git_branch = get_field("branch");
        spec.git_rev    = get_field("rev");
    } else {
        spec.version  = v.empty() ? "*" : v;
        spec.registry = get_field("registry");
    }

    std::string opt = get_field("optional");
    spec.optional = (opt == "true");
    return spec;
}

// ── Main parse function ───────────────────────────────────────
ManifestResult parse_manifest(const std::string& content,
                               const std::string& source) {
    ManifestResult result;
    Manifest& m = result.manifest;
    Parser p{content};

    std::string current_section;

    while (p.pos < content.size()) {
        p.skip_ws();
        char c = p.peek();

        // Skip blank lines + comments
        if (c == '\n')  { p.next(); continue; }
        if (c == '#')   { p.skip_line(); continue; }
        if (c == '\0')  break;

        // Section header: [section] or [[section]]
        if (c == '[') {
            p.next();
            bool is_array = (p.peek() == '[');
            if (is_array) p.next();
            std::string sec;
            while (p.pos < content.size() && p.peek() != ']') sec += p.next();
            if (p.peek() == ']') p.next();
            if (is_array && p.peek() == ']') p.next();
            // trim
            while (!sec.empty() && sec.back() == ' ') sec.pop_back();
            current_section = sec;
            p.skip_line();
            continue;
        }

        // Key = value
        std::string key = p.read_key();
        if (key.empty()) { p.skip_line(); continue; }
        std::string val = p.read_value();
        p.skip_line();

        // Dispatch by section
        if (current_section == "package") {
            if      (key == "name")        m.package.name        = val;
            else if (key == "version")     m.package.version     = val;
            else if (key == "description") m.package.description = val;
            else if (key == "license")     m.package.license     = val;
            else if (key == "repository")  m.package.repository  = val;
            else if (key == "homepage")    m.package.homepage    = val;
            else if (key == "readme")      m.package.readme      = val;
            else if (key == "edition")     m.package.edition     = val;
            else if (key == "authors")     m.package.authors     = split_array(val);
            else if (key == "keywords")    m.package.keywords    = split_array(val);
            else if (key == "categories")  m.package.categories  = split_array(val);
        }
        else if (current_section == "build") {
            if      (key == "script")      m.build.script   = val;
            else if (key == "out_dir")     m.build.out_dir  = val;
            else if (key == "native_llvm") m.build.native_llvm = (val == "true");
        }
        else if (current_section == "dependencies") {
            m.dependencies[key] = parse_dep_spec(val);
        }
        else if (current_section == "dev-dependencies") {
            m.dev_dependencies[key] = parse_dep_spec(val);
        }
        else if (current_section == "build-dependencies") {
            m.build_dependencies[key] = parse_dep_spec(val);
        }
        else if (current_section == "features") {
            m.features[key] = split_array(val);
        }
        else if (current_section == "workspace") {
            if (!m.workspace) m.workspace = WorkspaceConfig{};
            if      (key == "members") m.workspace->members = split_array(val);
            else if (key == "exclude") m.workspace->exclude = split_array(val);
        }
        else if (current_section == "workspace.dependencies") {
            if (!m.workspace) m.workspace = WorkspaceConfig{};
            m.workspace->deps[key] = parse_dep_spec(val);
        }
    }

    // Validate
    if (m.package.name.empty() && !m.is_workspace_root()) {
        result.errors.push_back({"Missing [package] name", 0,
                                  ManifestError::Kind::MissingField});
    }
    if (m.package.version.empty() && !m.is_workspace_root()) {
        result.errors.push_back({"Missing [package] version", 0,
                                  ManifestError::Kind::MissingField});
    }
    result.ok = result.errors.empty();
    return result;
}

ManifestResult load_manifest(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        ManifestResult r;
        r.errors.push_back({"Cannot open: " + path, 0,
                             ManifestError::Kind::ParseError});
        return r;
    }
    std::ostringstream ss; ss << f.rdbuf();
    return parse_manifest(ss.str(), path);
}

Manifest default_manifest(const std::string& name,
                           const std::string& version) {
    Manifest m;
    m.package.name    = name;
    m.package.version = version;
    m.package.edition = "2025";
    return m;
}

std::string manifest_to_string(const Manifest& m) {
    std::ostringstream o;
    o << "[package]\n";
    o << "name        = \"" << m.package.name    << "\"\n";
    o << "version     = \"" << m.package.version << "\"\n";
    o << "edition     = \"" << m.package.edition << "\"\n";
    if (!m.package.description.empty())
        o << "description = \"" << m.package.description << "\"\n";
    if (!m.package.license.empty())
        o << "license     = \"" << m.package.license << "\"\n";
    if (!m.package.repository.empty())
        o << "repository  = \"" << m.package.repository << "\"\n";

    if (!m.package.authors.empty()) {
        o << "authors     = [";
        for (size_t i = 0; i < m.package.authors.size(); i++) {
            if (i) o << ", ";
            o << "\"" << m.package.authors[i] << "\"";
        }
        o << "]\n";
    }

    if (!m.dependencies.empty()) {
        o << "\n[dependencies]\n";
        for (auto& [n, s] : m.dependencies) {
            if (s.kind == DepSpec::Kind::Path)
                o << n << " = { path = \"" << s.path << "\" }\n";
            else if (s.kind == DepSpec::Kind::Git)
                o << n << " = { git = \"" << s.git_url
                  << "\", tag = \"" << s.git_tag << "\" }\n";
            else {
                std::string v = s.version.empty() ? "*" : s.version;
                if (s.registry.empty())
                    o << n << " = \"" << v << "\"\n";
                else
                    o << n << " = { version = \"" << v
                      << "\", registry = \"" << s.registry << "\" }\n";
            }
        }
    }

    if (!m.dev_dependencies.empty()) {
        o << "\n[dev-dependencies]\n";
        for (auto& [n, s] : m.dev_dependencies)
            o << n << " = \"" << s.version << "\"\n";
    }

    if (!m.features.empty()) {
        o << "\n[features]\n";
        for (auto& [name, deps] : m.features) {
            o << name << " = [";
            for (size_t i = 0; i < deps.size(); i++) {
                if (i) o << ", ";
                o << "\"" << deps[i] << "\"";
            }
            o << "]\n";
        }
    }

    if (m.workspace) {
        o << "\n[workspace]\n";
        if (!m.workspace->members.empty()) {
            o << "members = [";
            for (size_t i = 0; i < m.workspace->members.size(); i++) {
                if (i) o << ", ";
                o << "\"" << m.workspace->members[i] << "\"";
            }
            o << "]\n";
        }
    }

    return o.str();
}

bool save_manifest(const Manifest& m, const std::string& path) {
    std::ofstream f(path);
    if (!f.is_open()) return false;
    f << manifest_to_string(m);
    return true;
}

std::string DepSpec::to_string() const {
    if (kind == Kind::Path) return "path: " + path;
    if (kind == Kind::Git)  return "git: " + git_url + "#" + git_tag;
    return version.empty() ? "*" : version;
}

} // namespace xpm
