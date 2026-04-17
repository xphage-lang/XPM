#pragma once
// ============================================================
// XPM — Auth v1.0.0
// Token management for registry authentication.
// Tokens are read from env vars or ~/.xpm/credentials.toml
//
// credentials.toml format:
//   [tokens]
//   xpm-registry = "ghp_xxxxxxxxxxxx"
//   myorg        = "pat_xxxxxxxxxxxx"
// ============================================================
#include <string>
#include <map>

namespace xpm {

class Auth {
public:
    static Auth& global();

    // Get token for a registry (env → credentials file → "")
    // Env var convention: <REGISTRY_NAME>_TOKEN (uppercase, dashes→underscores)
    // Always checks GITHUB_TOKEN as fallback for GitHub-based registries.
    std::string token(const std::string& registry = "xpm-registry") const;

    // Store token in credentials file
    bool set_token(const std::string& registry, const std::string& token);

    // Remove token from credentials file
    bool clear_token(const std::string& registry);

    // Check whether a valid token exists for a registry
    bool has_token(const std::string& registry) const;

    // Load credentials from ~/.xpm/credentials.toml
    bool load(const std::string& path = "");

    // Save credentials to ~/.xpm/credentials.toml (600 permissions)
    bool save(const std::string& path = "") const;

    // Print which registries have tokens (masked)
    void print() const;

private:
    Auth();
    std::map<std::string, std::string> tokens_;
    std::string creds_path_;

    std::string env_var_name(const std::string& registry) const;
    std::string credentials_path() const;
};

} // namespace xpm
