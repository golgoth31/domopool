#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

inline bool requiresAuth(const char *path) {
    return path && (std::strncmp(path, "/api/v1/", 8) == 0 ||
                    std::strcmp(path, "/ui/upload") == 0);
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
    const bool authRequired = requiresAuth(request->url().c_str());
    const bool isPost = request->method() == postMethod;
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

inline bool allowedUploadName(const char *name) {
    if (!name || !name[0] || std::strlen(name) > 255) return false;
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
