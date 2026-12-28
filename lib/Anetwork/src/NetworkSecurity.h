#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

// server.on("/ui/upload") also matches everything below "/ui/upload/", so the
// policy has to cover the same paths.
inline bool requiresAuth(const char *path) {
    if (!path) return false;
    if (std::strncmp(path, "/api/v1/", 8) == 0) return true;
    return std::strncmp(path, "/ui/upload", 10) == 0 &&
           (path[10] == '\0' || path[10] == '/');
}

enum class AuthResult {
    Allow,
    Forbidden,
    Unauthorized
};

struct AuthPolicyInput {
    bool requiresAuth;
    bool isPost;
    bool allowPost;
    bool passwordConfigured;
    bool basicScheme;
    bool credentialsValid;
};

inline AuthResult evaluateAuthPolicy(const AuthPolicyInput &input) {
    if (input.isPost && !input.allowPost) return AuthResult::Forbidden;
    if (!input.requiresAuth) return AuthResult::Allow;
    if (input.passwordConfigured && input.basicScheme && input.credentialsValid) {
        return AuthResult::Allow;
    }
    return AuthResult::Unauthorized;
}

template <typename Request, typename AuthType, typename MethodType>
inline bool handleAuthorizedRequest(Request *request, const char *password, bool allowPost,
                                    AuthType basicScheme, MethodType postMethod) {
    const bool isPost = request->method() == postMethod;
    // Every POST route changes state, so a path missing from the list above
    // must still fail closed.
    const bool authRequired = isPost || requiresAuth(request->url().c_str());
    const bool passwordConfigured = password && password[0];
    const bool basic = request->authType() == basicScheme;
    const bool credentialsValid = authRequired && (!isPost || allowPost) &&
        passwordConfigured && basic &&
        request->authenticate("domopool", password);
    const AuthResult result = evaluateAuthPolicy(AuthPolicyInput{
        authRequired, isPost, allowPost, passwordConfigured, basic, credentialsValid});
    if (result == AuthResult::Allow) return true;
    if (result == AuthResult::Forbidden) {
        request->send(403);
        return false;
    }
    request->requestAuthentication(basicScheme);
    return false;
}

// Names used internally by the upload transaction: "/.upload-<id>.tmp" for the
// incoming data and "<destination>~" for the file being replaced.
constexpr const char *UPLOAD_TEMPORARY_PREFIX = "/.upload-";
constexpr char UPLOAD_BACKUP_SUFFIX = '~';

inline bool isUploadTemporary(const char *path) {
    return path && std::strncmp(path, UPLOAD_TEMPORARY_PREFIX,
                                std::strlen(UPLOAD_TEMPORARY_PREFIX)) == 0;
}

inline bool isUploadBackup(const char *path) {
    const size_t length = path ? std::strlen(path) : 0;
    return length > 2 && path[length - 1] == UPLOAD_BACKUP_SUFFIX;
}

inline bool allowedUploadName(const char *name) {
    if (!name || !name[0] || std::strlen(name) > 255) return false;
    if (name[std::strlen(name) - 1] == UPLOAD_BACKUP_SUFFIX ||
        std::strncmp(name, UPLOAD_TEMPORARY_PREFIX + 1,
                     std::strlen(UPLOAD_TEMPORARY_PREFIX) - 1) == 0) {
        return false;
    }
    return !std::strstr(name, "..") && !std::strchr(name, '/') &&
           !std::strchr(name, '\\');
}

inline bool uploadSizeAllowed(size_t total) {
    return total > 0 && total <= 1024 * 1024;
}

inline unsigned int otaPercent(unsigned int progress, unsigned int total) {
    if (total == 0) return 0;
    if (progress >= total) return 100;
    return static_cast<unsigned int>((static_cast<uint64_t>(progress) * 100) / total);
}
