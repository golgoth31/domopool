#include <cassert>
#include <string>
#include "NetworkSecurity.h"

enum class FakeAuthType { Basic, Digest };
enum class FakeMethod { Get, Post };

struct FakeRequest {
    std::string path;
    FakeMethod requestMethod;
    FakeAuthType scheme;
    bool credentialsValid;
    int authenticateCalls = 0;
    int sendCalls = 0;
    int sentStatus = 0;
    int challengeCalls = 0;
    FakeAuthType challengeScheme = FakeAuthType::Digest;
    std::string authenticatedUser;
    std::string authenticatedPassword;

    FakeRequest(const std::string &requestPath, FakeMethod methodValue,
                FakeAuthType schemeValue, bool valid)
        : path(requestPath), requestMethod(methodValue), scheme(schemeValue),
          credentialsValid(valid) {}

    const std::string &url() const { return path; }
    FakeMethod method() const { return requestMethod; }
    FakeAuthType authType() const { return scheme; }

    bool authenticate(const char *user, const char *password) {
        ++authenticateCalls;
        authenticatedUser = user;
        authenticatedPassword = password;
        return credentialsValid;
    }

    void send(int status) {
        ++sendCalls;
        sentStatus = status;
    }

    void requestAuthentication(FakeAuthType value) {
        ++challengeCalls;
        challengeScheme = value;
    }
};

bool runProtectedHandler(FakeRequest &request, const char *password, bool allowPost,
                         int &sideEffectCalls) {
    if (!handleAuthorizedRequest(&request, password, allowPost,
                                 FakeAuthType::Basic, FakeMethod::Post)) {
        return false;
    }
    ++sideEffectCalls;
    return true;
}

void assertBasicChallenge(const FakeRequest &request) {
    assert(request.challengeCalls == 1);
    assert(request.challengeScheme == FakeAuthType::Basic);
    assert(request.sendCalls == 0);
}

void testAuthorizedHandler() {
    int sideEffectCalls = 0;
    FakeRequest valid{"/api/v1/relay", FakeMethod::Get, FakeAuthType::Basic, true};
    assert(runProtectedHandler(valid, "secret", true, sideEffectCalls));
    assert(sideEffectCalls == 1);
    assert(valid.authenticateCalls == 1);
    assert(valid.authenticatedUser == "domopool");
    assert(valid.authenticatedPassword == "secret");
    assert(valid.sendCalls == 0);
    assert(valid.challengeCalls == 0);

    sideEffectCalls = 0;
    FakeRequest digest{"/api/v1/relay", FakeMethod::Get, FakeAuthType::Digest, true};
    assert(!runProtectedHandler(digest, "secret", true, sideEffectCalls));
    assert(sideEffectCalls == 0);
    assert(digest.authenticateCalls == 0);
    assertBasicChallenge(digest);

    sideEffectCalls = 0;
    FakeRequest missing{"/api/v1/relay", FakeMethod::Get, FakeAuthType::Basic, true};
    assert(!runProtectedHandler(missing, nullptr, true, sideEffectCalls));
    assert(sideEffectCalls == 0);
    assert(missing.authenticateCalls == 0);
    assertBasicChallenge(missing);

    sideEffectCalls = 0;
    FakeRequest empty{"/api/v1/relay", FakeMethod::Get, FakeAuthType::Basic, true};
    assert(!runProtectedHandler(empty, "", true, sideEffectCalls));
    assert(sideEffectCalls == 0);
    assert(empty.authenticateCalls == 0);
    assertBasicChallenge(empty);

    sideEffectCalls = 0;
    FakeRequest invalid{"/api/v1/relay", FakeMethod::Get, FakeAuthType::Basic, false};
    assert(!runProtectedHandler(invalid, "secret", true, sideEffectCalls));
    assert(sideEffectCalls == 0);
    assert(invalid.authenticateCalls == 1);
    assertBasicChallenge(invalid);

    sideEffectCalls = 0;
    FakeRequest denied{"/api/v1/relay", FakeMethod::Post, FakeAuthType::Basic, true};
    assert(!runProtectedHandler(denied, "secret", false, sideEffectCalls));
    assert(sideEffectCalls == 0);
    assert(denied.authenticateCalls == 0);
    assert(denied.sendCalls == 1);
    assert(denied.sentStatus == 403);
    assert(denied.challengeCalls == 0);

    sideEffectCalls = 0;
    FakeRequest publicRequest{"/ui/bundle.js", FakeMethod::Get, FakeAuthType::Digest, false};
    assert(runProtectedHandler(publicRequest, nullptr, true, sideEffectCalls));
    assert(sideEffectCalls == 1);
    assert(publicRequest.authenticateCalls == 0);
    assert(publicRequest.challengeCalls == 0);

    // A POST route that is missing from requiresAuth() still fails closed.
    sideEffectCalls = 0;
    FakeRequest unlistedPost{"/unlisted", FakeMethod::Post, FakeAuthType::Basic, false};
    assert(!runProtectedHandler(unlistedPost, "secret", true, sideEffectCalls));
    assert(sideEffectCalls == 0);
    assertBasicChallenge(unlistedPost);
}

AuthResult authDecision(bool protectedPath, bool isPost, bool allowPost,
                        bool passwordConfigured, bool basicScheme, bool credentialsValid) {
    return evaluateAuthPolicy(AuthPolicyInput{
        protectedPath, isPost, allowPost, passwordConfigured, basicScheme, credentialsValid});
}

int main() {
    assert(requiresAuth("/api/v1/relay"));
    assert(requiresAuth("/ui/upload"));
    assert(requiresAuth("/ui/upload/"));
    assert(requiresAuth("/ui/upload/x"));
    assert(!requiresAuth("/ui/uploads.js"));
    assert(!requiresAuth(nullptr));
    assert(!requiresAuth("/ui/bundle.js"));
    assert(!allowedUploadName("bundle.js~"));
    assert(!allowedUploadName(".upload-1.tmp"));
    assert(isUploadBackup("/bundle.js~") && !isUploadBackup("/bundle.js"));
    assert(isUploadTemporary("/.upload-1.tmp") && !isUploadTemporary("/bundle.js"));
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

    testAuthorizedHandler();
}
