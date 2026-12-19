#pragma once
#include <string>

//bx261219 The in-app editor supplies public fields and a separate secret.
// 'secret' only holds host-generated ciphertext, never a password.
namespace BOSS::FileSystem {
struct RemoteSite {
    std::string host, port, user, secret, parent, fingerprint;
};
//bx261219 Canonical remote paths for both saved WinSCP aliases and direct logins.
bool ValidRemoteParent(const std::string& path, bool sftp);
bool ValidRemoteSite(const RemoteSite& site, bool sftp);
std::string PrepareRemoteSite(RemoteSite& site, const RemoteSite& saved,
    const std::string& password, bool sftp);

struct GitHubSite {
    std::string owner, repo, branchName, parent, url, secret;
};
bool ValidGitHubSite(const GitHubSite& site);
std::string PrepareGitHubSite(GitHubSite& site, const GitHubSite& saved,
    const std::string& token);
}
