// ============================================================
// XPM Registry v2.0.0 — Serverless, TOML Index
//
// Index format: index/<2ch>/<name>.toml
// Served via raw.githubusercontent.com (CDN, no rate limits)
// Publishing via GitHub REST API — no gh CLI needed.
// ============================================================
#include "../../include/xpm/registry.hpp"
#include "../../include/xpm/resolver.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;
namespace xpm {

// ============================================================
// Tiny TOML helpers (no external dependency)
// Only handles the subset used in index TOML files.
// ============================================================

// Extract a string value: key = "value"
static std::string toml_str(const std::string& src, const std::string& key) {
    std::string k = key + " = \"";
    size_t p = src.find(k);
    if (p == std::string::npos) {
        k = key + "=\"";
        p = src.find(k);
        if (p == std::string::npos) return "";
    }
    p += k.size();
    size_t e = src.find('"', p);
    return e == std::string::npos ? "" : src.substr(p, e - p);
}

// Extract a boolean value: key = true/false
static bool toml_bool(const std::string& src, const std::string& key) {
    std::string k = key + " = ";
    size_t p = src.find(k);
    if (p == std::string::npos) return false;
    p += k.size();
    return src.substr(p, 4) == "true";
}

// Split a TOML file into [[versions]] blocks
static std::vector<std::string> split_version_blocks(const std::string& src) {
    std::vector<std::string> blocks;
    std::string marker = "[[versions]]";
    size_t pos = 0;
    while (true) {
        size_t start = src.find(marker, pos);
        if (start == std::string::npos) break;
        start += marker.size();
        size_t end = src.find(marker, start);
        blocks.push_back(src.substr(start, end == std::string::npos
                                         ? std::string::npos : end - start));
        pos = end == std::string::npos ? std::string::npos : end;
        if (pos == std::string::npos) break;
    }
    return blocks;
}

// Split [[versions.deps]] blocks within a version block
static std::vector<IndexEntry::Dep> parse_deps(const std::string& block) {
    std::vector<IndexEntry::Dep> deps;
    std::string marker = "[[versions.deps]]";
    size_t pos = 0;
    while (true) {
        size_t start = block.find(marker, pos);
        if (start == std::string::npos) break;
        start += marker.size();
        size_t end = block.find(marker, start);
        std::string db = block.substr(start,
            end == std::string::npos ? std::string::npos : end - start);
        IndexEntry::Dep d;
        d.name     = toml_str(db, "name");
        d.req      = toml_str(db, "req");
        d.optional = toml_bool(db, "optional");
        if (!d.name.empty()) deps.push_back(d);
        pos = end == std::string::npos ? std::string::npos : end;
        if (pos == std::string::npos) break;
    }
    return deps;
}

// Serialize one version to TOML block
static std::string version_to_toml(const IndexEntry& e) {
    std::ostringstream o;
    o << "\n[[versions]]\n";
    o << "version    = \"" << e.vers       << "\"\n";
    o << "checksum   = \"" << e.cksum      << "\"\n";
    o << "xh_url     = \"" << e.xh_url     << "\"\n";
    o << "sha256_url = \"" << e.sha256_url << "\"\n";
    o << "yanked     = " << (e.yanked ? "true" : "false") << "\n";
    for (auto& d : e.deps) {
        o << "\n  [[versions.deps]]\n";
        o << "  name     = \"" << d.name << "\"\n";
        o << "  req      = \"" << d.req  << "\"\n";
        o << "  optional = " << (d.optional ? "true" : "false") << "\n";
    }
    return o.str();
}

// IndexEntry JSON (kept for backward compat with older XPM clients)
std::string IndexEntry::to_json() const {
    std::ostringstream o;
    o << "{\"name\":\"" << name << "\","
      << "\"vers\":\"" << vers << "\","
      << "\"cksum\":\"" << cksum << "\","
      << "\"xh_url\":\"" << xh_url << "\","
      << "\"sha256_url\":\"" << sha256_url << "\","
      << "\"yanked\":" << (yanked ? "true" : "false");
    if (!deps.empty()) {
        o << ",\"deps\":[";
        for (size_t i = 0; i < deps.size(); i++) {
            if (i) o << ",";
            o << "{\"name\":\"" << deps[i].name << "\","
              << "\"req\":\"" << deps[i].req << "\","
              << "\"optional\":" << (deps[i].optional?"true":"false") << "}";
        }
        o << "]";
    }
    o << "}";
    return o.str();
}

std::optional<IndexEntry> IndexEntry::from_json(const std::string& line) {
    if (line.empty() || line[0] != '{') return std::nullopt;
    IndexEntry e;
    auto get = [&](const std::string& k) {
        std::string s = "\"" + k + "\":\"";
        size_t p = line.find(s);
        if (p == std::string::npos) return std::string();
        p += s.size();
        size_t end = line.find('"', p);
        return end == std::string::npos ? std::string() : line.substr(p, end-p);
    };
    e.name   = get("name");
    e.vers   = get("vers");
    e.cksum  = get("cksum");
    e.xh_url = get("xh_url");
    e.sha256_url = get("sha256_url");
    e.yanked = line.find("\"yanked\":true") != std::string::npos;
    if (e.name.empty() || e.vers.empty()) return std::nullopt;
    return e;
}

// ============================================================
// HTTP helpers — pure curl, no libcurl dependency
// ============================================================
Registry::Registry(RegistryConfig cfg) : cfg_(std::move(cfg)) {
    const char* t = std::getenv("GITHUB_TOKEN");
    if (t) token_ = t;
}

static std::string tmp_path(const std::string& suffix) {
    return fs::temp_directory_path().string() + "/.xpm_" + suffix + ".tmp";
}

std::string Registry::http_get(const std::string& url, bool auth) const {
    std::string out = tmp_path("get");
    std::string cmd = "curl -sL --max-time 30";
    if (auth && !token_.empty())
        cmd += " -H \"Authorization: Bearer " + token_ + "\"";
    cmd += " -H \"Accept: application/vnd.github+json\"";
    cmd += " \"" + url + "\" -o \"" + out + "\" 2>/dev/null";
    std::system(cmd.c_str());
    std::ifstream f(out); std::ostringstream ss; ss << f.rdbuf();
    std::remove(out.c_str());
    return ss.str();
}

std::string Registry::http_post_json(const std::string& url,
                                      const std::string& body) const {
    std::string out = tmp_path("post");
    std::string cmd = "curl -sL -X POST --max-time 30";
    cmd += " -H \"Authorization: Bearer " + token_ + "\"";
    cmd += " -H \"Accept: application/vnd.github+json\"";
    cmd += " -H \"Content-Type: application/json\"";
    cmd += " -d '" + body + "'";
    cmd += " \"" + url + "\" -o \"" + out + "\" 2>/dev/null";
    std::system(cmd.c_str());
    std::ifstream f(out); std::ostringstream ss; ss << f.rdbuf();
    std::remove(out.c_str());
    return ss.str();
}

std::string Registry::http_put_json(const std::string& url,
                                     const std::string& body) const {
    std::string out = tmp_path("put");
    std::string cmd = "curl -sL -X PUT --max-time 30";
    cmd += " -H \"Authorization: Bearer " + token_ + "\"";
    cmd += " -H \"Accept: application/vnd.github+json\"";
    cmd += " -H \"Content-Type: application/json\"";
    cmd += " -d '" + body + "'";
    cmd += " \"" + url + "\" -o \"" + out + "\" 2>/dev/null";
    std::system(cmd.c_str());
    std::ifstream f(out); std::ostringstream ss; ss << f.rdbuf();
    std::remove(out.c_str());
    return ss.str();
}

bool Registry::http_upload_file(const std::string& upload_url,
                                 const std::string& file_path,
                                 const std::string& asset_name,
                                 const std::string& mime_type) const {
    // Strip {?name,label} template from upload URL
    std::string url = upload_url;
    size_t brace = url.find('{');
    if (brace != std::string::npos) url = url.substr(0, brace);
    url += "?name=" + asset_name;

    std::string cmd = "curl -sL -X POST --max-time 120";
    cmd += " -H \"Authorization: Bearer " + token_ + "\"";
    cmd += " -H \"Content-Type: " + mime_type + "\"";
    cmd += " --data-binary @\"" + file_path + "\"";
    cmd += " \"" + url + "\" >/dev/null 2>&1";
    return std::system(cmd.c_str()) == 0;
}

// ============================================================
// Index path: "net-http" → "ne/net-http.toml"
// ============================================================
std::string Registry::index_rel_path(const std::string& name) const {
    std::string prefix = name.size() >= 2 ? name.substr(0, 2) : name;
    return prefix + "/" + name + ".toml";
}

// ============================================================
// Fetch current index file via GitHub Contents API
// Returns {decoded_content, file_sha}
// ============================================================
std::pair<std::string, std::string>
Registry::fetch_index_raw(const std::string& name) const {
    std::string rel  = index_rel_path(name);
    std::string url  = cfg_.api("/contents/index/" + rel);
    std::string body = http_get(url, true);

    std::string sha     = json_get(body, "sha");
    std::string content = json_get(body, "content");

    // Remove whitespace from base64
    std::string clean;
    for (char c : content)
        if (c != '\n' && c != '\r' && c != ' ') clean += c;

    return {base64_decode(clean), sha};
}

// ============================================================
// Write index via Contents API (create or update)
// ============================================================
bool Registry::write_index(const std::string& name,
                             const std::string& content,
                             const std::string& file_sha,
                             const std::string& commit_msg) const {
    std::string rel = index_rel_path(name);
    std::string url = cfg_.api("/contents/index/" + rel);
    std::string b64 = base64_encode(content);

    std::string body = "{";
    body += "\"message\":\"" + json_escape(commit_msg) + "\",";
    body += "\"content\":\"" + b64 + "\"";
    if (!file_sha.empty()) body += ",\"sha\":\"" + file_sha + "\"";
    body += "}";

    std::string resp = http_put_json(url, body);
    return resp.find("\"commit\"") != std::string::npos;
}

// ============================================================
// fetch_index — read all version entries from TOML index
// CDN path (raw.githubusercontent.com) is tried first.
// Falls back to GitHub Contents API if CDN returns error.
// ============================================================
std::vector<IndexEntry> Registry::fetch_index(const std::string& name) {
    std::vector<IndexEntry> entries;

    // Try CDN first (fast, no auth, no rate limit)
    std::string cdn_url = cfg_.index_url(index_rel_path(name));
    std::string body    = http_get(cdn_url, false);

    // If CDN returns HTML/error, fall back to Contents API
    if (body.empty() || body.rfind("404", 0) == 0 || body[0] == '{') {
        auto [content, sha] = fetch_index_raw(name);
        body = content;
    }
    if (body.empty()) return entries;

    // Parse TOML [[versions]] blocks
    auto blocks = split_version_blocks(body);
    for (auto& block : blocks) {
        IndexEntry e;
        e.name       = name;
        e.vers       = toml_str(block, "version");
        e.cksum      = toml_str(block, "checksum");
        e.xh_url     = toml_str(block, "xh_url");
        e.sha256_url = toml_str(block, "sha256_url");
        e.yanked     = toml_bool(block, "yanked");
        e.deps       = parse_deps(block);
        if (!e.vers.empty()) entries.push_back(e);
    }
    return entries;
}

// ============================================================
// resolve — find best matching version
// ============================================================
std::optional<IndexEntry> Registry::resolve(const std::string& name,
                                              const std::string& constraint) {
    auto entries = fetch_index(name);
    if (entries.empty()) return std::nullopt;

    std::vector<IndexEntry*> candidates;
    for (auto& e : entries)
        if (!e.yanked) candidates.push_back(&e);
    if (candidates.empty()) return std::nullopt;

    if (constraint.empty() || constraint == "*" || constraint == "latest") {
        // Return highest version
        std::sort(candidates.begin(), candidates.end(),
            [](IndexEntry* a, IndexEntry* b) {
                auto va = Version::parse(a->vers);
                auto vb = Version::parse(b->vers);
                if (!va || !vb) return false;
                return *vb < *va; // descending
            });
        return *candidates[0];
    }

    VersionConstraint vc = VersionConstraint::parse(constraint);
    IndexEntry* best     = nullptr;
    Version     best_ver {0,0,0};

    for (auto* e : candidates) {
        auto ver = Version::parse(e->vers);
        if (!ver || !vc.matches(*ver)) continue;
        if (*ver >= best_ver) { best_ver = *ver; best = e; }
    }
    return best ? std::optional<IndexEntry>(*best) : std::nullopt;
}

std::optional<IndexEntry> Registry::resolve_latest(const std::string& name) {
    return resolve(name, "*");
}

// ============================================================
// search
// ============================================================
std::vector<SearchResult> Registry::search(const std::string& query, int limit) {
    std::string url  = cfg_.api("/releases?per_page=100");
    std::string body = http_get(url, false);

    std::vector<SearchResult> results;
    std::vector<std::string>  seen;
    size_t pos = 0;

    while ((int)results.size() < limit) {
        pos = body.find("\"tag_name\":\"", pos);
        if (pos == std::string::npos) break;
        pos += 12;
        size_t end = body.find('"', pos);
        if (end == std::string::npos) break;
        std::string tag = body.substr(pos, end - pos);
        pos = end + 1;

        size_t at = tag.rfind('@');
        if (at == std::string::npos) continue;
        std::string pkg_name = tag.substr(0, at);
        std::string pkg_ver  = tag.substr(at + 1);

        if (!query.empty() && pkg_name.find(query) == std::string::npos) continue;
        if (std::find(seen.begin(), seen.end(), pkg_name) != seen.end()) continue;
        seen.push_back(pkg_name);

        SearchResult r;
        r.name   = pkg_name;
        r.latest = pkg_ver;
        results.push_back(r);
    }
    return results;
}

// ============================================================
// publish — fully automatic pipeline
//
// Step 1. Validate GITHUB_TOKEN + file exists
// Step 2. sha256_file(xh_path)
// Step 3. POST /repos/.../releases → get release_id + upload_url
// Step 4. Upload .xh via asset upload URL
// Step 5. Upload .sha256 via asset upload URL
// Step 6. GET index TOML (Contents API) → content + sha
// Step 7. Append new [[versions]] block
// Step 8. PUT updated TOML back (Contents API, base64)
// ============================================================
PublishResult Registry::publish(const PublishRequest& req) {
    PublishResult result;

    if (token_.empty()) {
        result.error = "GITHUB_TOKEN not set.\n  export GITHUB_TOKEN=<token>";
        std::cerr << "\033[1;31m[XPM] ✖ " << result.error << "\033[0m\n";
        return result;
    }
    if (!fs::exists(req.xh_path)) {
        result.error = "Source file not found: " + req.xh_path;
        std::cerr << "\033[1;31m[XPM] ✖ " << result.error << "\033[0m\n";
        return result;
    }

    std::cout << "\033[1;35m[XPM] 🚀 Publishing "
              << req.name << "@" << req.version << "...\033[0m\n";

    // ── Step 2: SHA256 ────────────────────────────────────────
    std::cout << "\033[2m[XPM]   Computing SHA256...\033[0m\n";
    std::string hex   = sha256_file(req.xh_path);
    std::string cksum = "sha256:" + hex;
    if (hex.empty()) {
        result.error = "Failed to compute SHA256"; return result;
    }

    // Write .sha256 sidecar to temp
    std::string sha_path = tmp_path("sha256pub");
    { std::ofstream sf(sha_path); sf << hex; }

    // ── Step 3: Create GitHub Release ────────────────────────
    std::string tag = req.name + "@" + req.version;
    result.tag = tag;
    std::cout << "\033[2m[XPM]   Creating release " << tag << "...\033[0m\n";

    std::string desc = req.description.empty()
        ? (req.name + " v" + req.version) : req.description;

    std::string rel_body = "{"
        "\"tag_name\":\"" + tag + "\","
        "\"name\":\"" + tag + "\","
        "\"body\":\"" + json_escape(desc) + "\","
        "\"draft\":false,\"prerelease\":false}";

    std::string rel_resp  = http_post_json(cfg_.api("/releases"), rel_body);
    std::string upload_url = json_get(rel_resp, "upload_url");
    std::string html_url   = json_get(rel_resp, "html_url");

    if (upload_url.empty()) {
        result.error = rel_resp.find("already_exists") != std::string::npos
            ? "Version " + tag + " already published."
            : "Release creation failed — check token has 'repo' scope.";
        std::cerr << "\033[1;31m[XPM] ✖ " << result.error << "\033[0m\n";
        std::remove(sha_path.c_str());
        return result;
    }
    result.release_url = html_url;

    // ── Step 4: Upload .xh ────────────────────────────────────
    std::cout << "\033[2m[XPM]   Uploading " << req.name << ".xh...\033[0m\n";
    if (!http_upload_file(upload_url, req.xh_path,
                          req.name + ".xh", "application/octet-stream")) {
        result.error = "Asset upload failed for .xh";
        std::cerr << "\033[1;31m[XPM] ✖ " << result.error << "\033[0m\n";
        std::remove(sha_path.c_str()); return result;
    }

    // ── Step 5: Upload .sha256 ────────────────────────────────
    std::cout << "\033[2m[XPM]   Uploading SHA256...\033[0m\n";
    http_upload_file(upload_url, sha_path,
                     req.name + ".sha256", "text/plain");
    std::remove(sha_path.c_str());

    // ── Step 6: Fetch current index TOML ─────────────────────
    std::cout << "\033[2m[XPM]   Updating index...\033[0m\n";
    auto [existing_toml, file_sha] = fetch_index_raw(req.name);

    // Build new IndexEntry
    IndexEntry entry;
    entry.name       = req.name;
    entry.vers       = req.version;
    entry.cksum      = cksum;
    entry.xh_url     = cfg_.release_download(tag, req.name + ".xh");
    entry.sha256_url = cfg_.release_download(tag, req.name + ".sha256");
    entry.yanked     = false;
    entry.deps       = req.deps;

    // ── Step 7: Append new [[versions]] block ─────────────────
    std::string header;
    if (existing_toml.empty()) {
        // New package — create header comment
        header = "# " + req.name + " package index\n"
                 "# Generated by XPM — do not edit manually.\n";
    }
    std::string new_toml = (existing_toml.empty() ? header : existing_toml)
                         + version_to_toml(entry) + "\n";

    // ── Step 8: Write index TOML via Contents API ─────────────
    std::string commit_msg = "add " + tag;
    if (!write_index(req.name, new_toml, file_sha, commit_msg)) {
        result.error = "Index update failed. Another publish in progress?";
        std::cerr << "\033[1;31m[XPM] ✖ " << result.error << "\033[0m\n";
        return result;
    }

    result.ok = true;
    std::cout << "\033[1;32m[XPM] ✔ Published: " << tag << "\033[0m\n";
    std::cout << "\033[2m       " << result.release_url << "\033[0m\n";
    return result;
}

// ============================================================
// yank / unyank
// ============================================================
bool Registry::yank(const std::string& name, const std::string& version,
                     const std::string& reason) {
    auto [content, sha] = fetch_index_raw(name);
    if (content.empty()) return false;

    auto blocks = split_version_blocks(content);
    std::string updated;
    // Rebuild header (everything before first [[versions]])
    size_t first_v = content.find("[[versions]]");
    if (first_v != std::string::npos)
        updated = content.substr(0, first_v);
    bool found = false;

    for (auto& block : blocks) {
        std::string v = toml_str(block, "version");
        if (v == version) {
            // Replace yanked = false with yanked = true
            std::string b = block;
            size_t p = b.find("yanked     = false");
            if (p != std::string::npos) b.replace(p, 18, "yanked     = true");
            else { p = b.find("yanked = false");
                   if (p != std::string::npos) b.replace(p, 14, "yanked = true"); }
            updated += "[[versions]]" + b;
            found = true;
        } else {
            updated += "[[versions]]" + block;
        }
    }
    if (!found) return false;

    std::string msg = "yank " + name + "@" + version;
    if (!reason.empty()) msg += ": " + reason;
    return write_index(name, updated, sha, msg);
}

bool Registry::unyank(const std::string& name, const std::string& version) {
    auto [content, sha] = fetch_index_raw(name);
    if (content.empty()) return false;

    auto blocks = split_version_blocks(content);
    std::string updated;
    size_t first_v = content.find("[[versions]]");
    if (first_v != std::string::npos)
        updated = content.substr(0, first_v);

    for (auto& block : blocks) {
        std::string v = toml_str(block, "version");
        if (v == version) {
            std::string b = block;
            size_t p = b.find("yanked     = true");
            if (p != std::string::npos) b.replace(p, 17, "yanked     = false");
            updated += "[[versions]]" + b;
        } else {
            updated += "[[versions]]" + block;
        }
    }
    return write_index(name, updated, sha, "unyank " + name + "@" + version);
}

bool Registry::ping() {
    std::string r = http_get(cfg_.api("/releases?per_page=1"), false);
    return !r.empty() && r.find('[') != std::string::npos;
}

bool Registry::verify_local(const std::string& name,
                              const std::string& version,
                              const std::string& xh_path) {
    auto entry = resolve(name, "=" + version);
    if (!entry) return false;
    return "sha256:" + sha256_file(xh_path) == entry->cksum;
}

// ============================================================
// SHA256 + Base64
// ============================================================
std::string Registry::sha256_file(const std::string& path) const {
    std::string out = tmp_path("sha256");
    std::string cmd;
#ifdef _WIN32
    cmd = "certutil -hashfile \"" + path
        + "\" SHA256 | findstr /v \":\" > \"" + out + "\"";
#else
    cmd = "sha256sum \"" + path + "\" | awk '{print $1}' > \"" + out + "\"";
#endif
    std::system(cmd.c_str());
    std::ifstream f(out); std::string h; std::getline(f, h);
    f.close(); std::remove(out.c_str());
    while (!h.empty() && (h.back()=='\r'||h.back()=='\n'||h.back()==' '))
        h.pop_back();
    return h;
}

static const char B64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string Registry::base64_encode(const std::string& s) const {
    std::string o; o.reserve(((s.size()+2)/3)*4);
    unsigned char buf[3]; int i=0;
    for (unsigned char c : s) {
        buf[i++]=c;
        if (i==3) {
            o+=B64[(buf[0]>>2)&0x3F];
            o+=B64[((buf[0]&3)<<4)|((buf[1]>>4)&0xF)];
            o+=B64[((buf[1]&0xF)<<2)|((buf[2]>>6)&3)];
            o+=B64[buf[2]&0x3F]; i=0;
        }
    }
    if (i==1){ o+=B64[(buf[0]>>2)&0x3F]; o+=B64[(buf[0]&3)<<4]; o+="=="; }
    else if (i==2){ o+=B64[(buf[0]>>2)&0x3F];
        o+=B64[((buf[0]&3)<<4)|((buf[1]>>4)&0xF)];
        o+=B64[(buf[1]&0xF)<<2]; o+="="; }
    return o;
}

std::string Registry::base64_decode(const std::string& s) const {
    auto val=[](char c)->int{
        if(c>='A'&&c<='Z') return c-'A';
        if(c>='a'&&c<='z') return c-'a'+26;
        if(c>='0'&&c<='9') return c-'0'+52;
        if(c=='+') return 62; if(c=='/') return 63; return -1;
    };
    std::string o; int bits=0,acc=0;
    for(char c:s){ if(c=='=') break; int v=val(c); if(v<0) continue;
        acc=(acc<<6)|v; bits+=6;
        if(bits>=8){ bits-=8; o+=(char)((acc>>bits)&0xFF); } }
    return o;
}

std::string Registry::json_get(const std::string& j,
                                const std::string& k) const {
    std::string s="\""+k+"\":";
    size_t p=j.find(s); if(p==std::string::npos) return "";
    p+=s.size();
    while(p<j.size()&&(j[p]==' '||j[p]=='\t')) p++;
    if(p>=j.size()) return "";
    if(j[p]=='"'){
        size_t e=j.find('"',p+1);
        return e==std::string::npos?"":j.substr(p+1,e-p-1);
    }
    size_t e=j.find_first_of(",}",p);
    return j.substr(p,e-p);
}

std::string Registry::json_escape(const std::string& s) const {
    std::string r;
    for(char c:s){
        if(c=='"') r+="\\\"";
        else if(c=='\\') r+="\\\\";
        else if(c=='\n') r+="\\n";
        else r+=c;
    }
    return r;
}

// ============================================================
// RegistryManager
// ============================================================
RegistryManager& RegistryManager::global() {
    static RegistryManager inst;
    if (inst.configs_.empty()) {
        RegistryConfig def;
        inst.configs_["xpm-registry"] = def;
    }
    return inst;
}

void RegistryManager::add(const std::string& name, const RegistryConfig& cfg) {
    configs_[name] = cfg; clients_.erase(name);
}
void RegistryManager::remove(const std::string& name) {
    if (name=="xpm-registry") {
        std::cerr<<"[XPM] Cannot remove default registry.\n"; return; }
    configs_.erase(name); clients_.erase(name);
    if (default_==name) default_="xpm-registry";
}
void RegistryManager::set_default(const std::string& name) {
    if (!configs_.count(name)) {
        std::cerr<<"[XPM] Registry not found: "<<name<<"\n"; return; }
    default_=name;
}
void RegistryManager::reset_default() { default_="xpm-registry"; }

Registry& RegistryManager::get(const std::string& name) {
    std::string key=name.empty()?default_:name;
    if (!clients_.count(key)) {
        auto it=configs_.find(key);
        if (it==configs_.end()) key="xpm-registry";
        clients_.emplace(key,configs_.at(key));
    }
    return clients_.at(key);
}

std::vector<std::string> RegistryManager::names() const {
    std::vector<std::string> v;
    for (auto& [n,_]:configs_) v.push_back(n);
    return v;
}

bool RegistryManager::load(const std::string& path) {
    std::string p = path.empty()
        ? (std::string(std::getenv("HOME")?std::getenv("HOME"):".")
           + "/.xpm/registries.toml") : path;
    std::ifstream f(p); if(!f.is_open()) return false;
    std::string line, cur;
    while (std::getline(f, line)) {
        if (line.empty()||line[0]=='#') continue;
        if (line[0]=='['&&line.back()==']') {
            cur=line.substr(1,line.size()-2);
            if (cur.rfind("registries.",0)==0) cur=cur.substr(11);
            if (!cur.empty()&&cur!="registries"&&!configs_.count(cur)) {
                RegistryConfig c; c.name=cur; configs_[cur]=c; }
        } else if (!cur.empty()) {
            size_t eq=line.find('='); if(eq==std::string::npos) continue;
            std::string k=line.substr(0,eq); std::string v=line.substr(eq+1);
            while(!k.empty()&&k.back()==' ') k.pop_back();
            while(!v.empty()&&v.front()==' ') v.erase(v.begin());
            if(!v.empty()&&v.front()=='"') v.erase(v.begin());
            if(!v.empty()&&v.back()=='"') v.pop_back();
            auto& c=configs_[cur];
            if      (k=="gh_owner") c.gh_owner=v;
            else if (k=="gh_repo")  c.gh_repo=v;
            else if (k=="branch")   c.branch=v;
            else if (k=="default"&&v=="true") default_=cur;
        }
    }
    return true;
}

bool RegistryManager::save(const std::string& path) const {
    std::string p = path.empty()
        ? (std::string(std::getenv("HOME")?std::getenv("HOME"):".")
           + "/.xpm/registries.toml") : path;
    std::ofstream f(p); if(!f.is_open()) return false;
    f << "# XPM registry configuration\n\n";
    f << "default = \"" << default_ << "\"\n\n";
    for (auto& [name,cfg]:configs_) {
        if (name=="xpm-registry") continue;
        f << "[registries." << name << "]\n";
        f << "gh_owner = \"" << cfg.gh_owner << "\"\n";
        f << "gh_repo  = \"" << cfg.gh_repo  << "\"\n";
        f << "branch   = \"" << cfg.branch   << "\"\n\n";
    }
    return true;
}

void RegistryManager::print() const {
    std::cout << "\033[1;34m[XPM] Configured registries:\033[0m\n";
    for (auto& [name,cfg]:configs_) {
        bool def=(name==default_);
        std::cout<<(def?"  \033[1;32m[default] ":"  ")
                 <<name<<"\033[0m"
                 <<" → github.com/"<<cfg.gh_owner<<"/"<<cfg.gh_repo
                 <<" (branch: "<<cfg.branch<<")\n";
    }
}

} // namespace xpm
