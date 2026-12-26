#include <cassert>
#include "NetworkSecurity.h"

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
}
