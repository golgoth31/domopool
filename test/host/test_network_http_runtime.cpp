#include <ESPAsyncWebServer.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "NetworkAuthorization.h"

namespace {

const char *BASIC_VALID = "Basic ZG9tb3Bvb2w6c2VjcmV0";   // domopool:secret
const char *BASIC_INVALID = "Basic ZG9tb3Bvb2w6d3Jvbmc="; // domopool:wrong
const char *BEARER_CREDENTIALS = "Bearer ZG9tb3Bvb2w6c2VjcmV0";
const char *DIGEST_VALID =
    "Digest username=\"domopool\", realm=\"domopool-test\", nonce=\"nonce123\", "
    "uri=\"/api/v1/relay\", response=\"cd7fe6cbadc347f251a84bac1622b862\", "
    "qop=auth, nc=00000001, cnonce=\"abc123\"";

void require(bool condition, const char *message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::abort();
  }
}

bool startsWith(const std::string &value, const std::string &prefix) {
  return value.size() >= prefix.size() &&
         value.compare(0, prefix.size(), prefix) == 0;
}

bool contains(const std::string &value, const std::string &needle) {
  return value.find(needle) != std::string::npos;
}

bool endsWith(const std::string &value, const std::string &suffix) {
  return value.size() >= suffix.size() &&
         value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

struct ParsedRequest {
  AsyncAuthType authType = AsyncAuthType::AUTH_NONE;
  std::string url;
  WebRequestMethod method = AsyncWebRequestMethod::HTTP_UNKNOWN;
};

std::string buildRequest(const std::string &method, const std::string &path,
                         const std::string &extraHeaders = std::string(),
                         const std::string &body = std::string()) {
  std::string request = method + " " + path + " HTTP/1.1\r\n";
  request += "Host: domopool.local\r\n";
  request += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  request += extraHeaders;
  request += "Connection: close\r\n\r\n";
  request += body;
  return request;
}

std::string exchange(AsyncWebServer &server, const std::string &raw,
                     ParsedRequest &parsed) {
  AsyncClient *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, client);
  require(static_cast<bool>(request), "request factory returned null");

  client->feed(raw.data(), raw.size());

  parsed.authType = request->authType();
  parsed.url = request->url().c_str();
  parsed.method = request->method();

  std::string response = client->output();
  client->close();
  request.reset();
  return response;
}

bool directAuthenticate(AsyncWebServer &server, const std::string &raw,
                        ParsedRequest &parsed) {
  AsyncClient *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, client);
  require(static_cast<bool>(request), "request factory returned null");

  client->feed(raw.data(), raw.size());
  parsed.authType = request->authType();
  parsed.url = request->url().c_str();
  parsed.method = request->method();

  bool authenticated = request->authenticate("domopool", "secret");
  client->close();
  request.reset();
  return authenticated;
}

void expectBasicChallenge(const std::string &response) {
  require(startsWith(response, "HTTP/1.1 401 Unauthorized\r\n"),
          "expected 401 Unauthorized response");
  require(contains(response, "WWW-Authenticate: Basic realm=\"Login Required\"\r\n"),
          "expected Basic authentication challenge");
  require(!contains(response, "WWW-Authenticate: Digest"),
          "Digest challenge must not be emitted");
  require(contains(response, "Content-Length: 0\r\n"),
          "expected empty challenge response body");
}

void expectForbidden(const std::string &response) {
  require(startsWith(response, "HTTP/1.1 403 Forbidden\r\n"),
          "expected 403 Forbidden response");
  require(!contains(response, "WWW-Authenticate"),
          "forbidden response must not challenge for credentials");
  require(contains(response, "Content-Length: 0\r\n"),
          "expected empty forbidden response body");
}

void expectOk(const std::string &response, const std::string &body) {
  require(startsWith(response, "HTTP/1.1 200 OK\r\n"), "expected 200 OK response");
  require(contains(response, "Content-Type: text/plain\r\n"),
          "expected text/plain response");
  require(endsWith(response, "\r\n\r\n" + body),
          "response body did not match expected content");
}

} // namespace

int main() {
  // Sanity-check the real library's request parser and authenticate() semantics:
  // both a valid Digest header and a Bearer token equal to the Basic credential
  // are accepted by AsyncWebServerRequest::authenticate() itself. The production
  // adapter must still reject them because their parsed scheme is not Basic.
  AsyncWebServer parseServer(80);
  ParsedRequest parsedSanity;

  require(directAuthenticate(parseServer,
                             buildRequest("POST", "/api/v1/relay",
                                          std::string("Authorization: ") + DIGEST_VALID + "\r\n"),
                             parsedSanity),
          "real library authenticate() should accept the valid Digest fixture");
  require(parsedSanity.authType == AsyncAuthType::AUTH_DIGEST,
          "Authorization Digest header must parse to AUTH_DIGEST");
  require(parsedSanity.url == "/api/v1/relay", "request URL parse mismatch");
  require(parsedSanity.method == AsyncWebRequestMethod::HTTP_POST,
          "request method parse mismatch");

  require(directAuthenticate(parseServer,
                             buildRequest("POST", "/api/v1/relay",
                                          std::string("Authorization: ") + BEARER_CREDENTIALS + "\r\n"),
                             parsedSanity),
          "real library authenticate() should accept the Bearer fixture");
  require(parsedSanity.authType == AsyncAuthType::AUTH_BEARER,
          "Authorization Bearer header must parse to AUTH_BEARER");

  AsyncWebServer server(80);
  const char *password = "secret";
  bool allowPost = true;
  int protectedPosts = 0;
  int protectedGets = 0;
  std::string lastRouteUrl;
  WebRequestMethod lastRouteMethod = AsyncWebRequestMethod::HTTP_UNKNOWN;

  server.on(
      "/api/v1/relay", HTTP_POST,
      [&](AsyncWebServerRequest *request) {
        lastRouteUrl = request->url().c_str();
        lastRouteMethod = request->method();
        if (!authorizeNetworkRequest(request, password, allowPost)) {
          return;
        }
        ++protectedPosts;
        request->send(200, "text/plain", "OK");
      });

  server.on(
      "/api/v1/config", HTTP_GET,
      [&](AsyncWebServerRequest *request) {
        lastRouteUrl = request->url().c_str();
        lastRouteMethod = request->method();
        if (!authorizeNetworkRequest(request, password, allowPost)) {
          return;
        }
        ++protectedGets;
        request->send(200, "text/plain", "CONFIG");
      });

  ParsedRequest parsed;
  std::string response;

  // Basic authorization through the real parser, route dispatch, production
  // adapter, and real response emission.
  response = exchange(server,
                      buildRequest("POST", "/api/v1/relay",
                                   std::string("Authorization: ") + BASIC_VALID + "\r\n"),
                      parsed);
  expectOk(response, "OK");
  require(parsed.authType == AsyncAuthType::AUTH_BASIC,
          "Basic header must parse to AUTH_BASIC");
  require(parsed.url == "/api/v1/relay", "POST URL parse mismatch");
  require(parsed.method == AsyncWebRequestMethod::HTTP_POST,
          "POST method parse mismatch");
  require(lastRouteUrl == "/api/v1/relay", "route dispatch URL mismatch");
  require(lastRouteMethod == AsyncWebRequestMethod::HTTP_POST,
          "route dispatch method mismatch");
  require(protectedPosts == 1, "valid Basic should execute protected handler once");

  // Missing Authorization header fails closed with an explicit Basic challenge.
  response = exchange(server, buildRequest("POST", "/api/v1/relay"), parsed);
  expectBasicChallenge(response);
  require(parsed.authType == AsyncAuthType::AUTH_NONE,
          "absent Authorization header must parse to AUTH_NONE");
  require(protectedPosts == 1, "unauthenticated request must not run handler");

  // Invalid Basic credentials still challenge.
  response = exchange(server,
                      buildRequest("POST", "/api/v1/relay",
                                   std::string("Authorization: ") + BASIC_INVALID + "\r\n"),
                      parsed);
  expectBasicChallenge(response);
  require(parsed.authType == AsyncAuthType::AUTH_BASIC,
          "invalid Basic header must still parse to AUTH_BASIC");
  require(protectedPosts == 1, "invalid Basic must not run handler");

  // Digest credentials accepted by the library's authenticate() must be
  // short-circuited by the production Basic-scheme gate.
  response = exchange(server,
                      buildRequest("POST", "/api/v1/relay",
                                   std::string("Authorization: ") + DIGEST_VALID + "\r\n"),
                      parsed);
  expectBasicChallenge(response);
  require(parsed.authType == AsyncAuthType::AUTH_DIGEST,
          "Digest header must parse to AUTH_DIGEST");
  require(protectedPosts == 1, "Digest credentials must not run handler");

  // Bearer credentials that would pass authenticate() must also be rejected by
  // the Basic-scheme gate.
  response = exchange(server,
                      buildRequest("POST", "/api/v1/relay",
                                   std::string("Authorization: ") + BEARER_CREDENTIALS + "\r\n"),
                      parsed);
  expectBasicChallenge(response);
  require(parsed.authType == AsyncAuthType::AUTH_BEARER,
          "Bearer header must parse to AUTH_BEARER");
  require(protectedPosts == 1, "Bearer credentials must not run handler");

  // Missing and empty configured passwords fail closed even with valid Basic
  // credentials, and never reach the protected handler.
  password = nullptr;
  response = exchange(server,
                      buildRequest("POST", "/api/v1/relay",
                                   std::string("Authorization: ") + BASIC_VALID + "\r\n"),
                      parsed);
  expectBasicChallenge(response);
  require(protectedPosts == 1, "null password must not run handler");

  password = "";
  response = exchange(server,
                      buildRequest("POST", "/api/v1/relay",
                                   std::string("Authorization: ") + BASIC_VALID + "\r\n"),
                      parsed);
  expectBasicChallenge(response);
  require(protectedPosts == 1, "empty password must not run handler");

  password = "secret";

  // POST policy denial happens through real requests before authentication and
  // returns 403 without a WWW-Authenticate challenge or handler side effect.
  allowPost = false;
  response = exchange(server,
                      buildRequest("POST", "/api/v1/relay",
                                   std::string("Authorization: ") + BASIC_VALID + "\r\n"),
                      parsed);
  expectForbidden(response);
  require(parsed.authType == AsyncAuthType::AUTH_BASIC,
          "denied POST request still parses authorization header");
  require(protectedPosts == 1, "denied POST must not run handler");

  response = exchange(server,
                      buildRequest("POST", "/api/v1/relay",
                                   std::string("Authorization: ") + DIGEST_VALID + "\r\n"),
                      parsed);
  expectForbidden(response);
  require(protectedPosts == 1, "denied Digest POST must not run handler");

  // The policy disables POST only; an authenticated GET remains allowed.
  response = exchange(server,
                      buildRequest("GET", "/api/v1/config",
                                   std::string("Authorization: ") + BASIC_VALID + "\r\n"),
                      parsed);
  expectOk(response, "CONFIG");
  require(parsed.method == AsyncWebRequestMethod::HTTP_GET,
          "GET method parse mismatch");
  require(protectedGets == 1, "authenticated GET should run handler");

  // Unauthenticated GET still challenges on the real GET route.
  response = exchange(server, buildRequest("GET", "/api/v1/config"), parsed);
  expectBasicChallenge(response);
  require(protectedGets == 1, "unauthenticated GET must not run handler");

  std::printf("OK: real ESPAsyncWebServer runtime authorization tests passed\n");
  return 0;
}
