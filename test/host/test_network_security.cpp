#include <cassert>
#include "NetworkSecurity.h"

AuthResult authDecision(bool protectedPath, bool isPost, bool allowPost,
                        bool passwordConfigured, bool basicScheme, bool credentialsValid) {
    return evaluateAuthPolicy(AuthPolicyInput{
        protectedPath, isPost, allowPost, passwordConfigured, basicScheme, credentialsValid});
}

int main() {
    assert(requiresAuth("/api/v1/relay"));
    assert(requiresAuth("/ui/upload"));
    assert(!requiresAuth("/ui/bundle.js"));
    assert(!allowedUploadName("../bundle.js"));
    assert(!allowedUploadName("dir/bundle.js"));
    assert(allowedUploadName("bundle.js"));
    assert(uploadSizeAllowed(1024 * 1024));
    assert(!uploadSizeAllowed(1024 * 1024 + 1));
    assert(otaPercent(1, 50) == 2);
    assert(otaPercent(0, 0) == 0);

    assert(authDecision(false, false, true, false, false, false) == AuthResult::Allow);
    assert(authDecision(false, true, true, false, false, false) == AuthResult::Allow);
    assert(authDecision(true, true, false, true, true, true) == AuthResult::Forbidden);
    assert(authDecision(false, true, false, false, false, false) == AuthResult::Forbidden);
    assert(authDecision(true, false, true, false, true, true) == AuthResult::Unauthorized);
    assert(authDecision(true, false, true, true, false, true) == AuthResult::Unauthorized);
    assert(authDecision(true, false, true, true, true, false) == AuthResult::Unauthorized);
    assert(authDecision(true, true, true, true, true, true) == AuthResult::Allow);
    assert(authDecision(true, false, false, true, true, true) == AuthResult::Allow);
}
