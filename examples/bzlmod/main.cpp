#include <autotouch/client.hpp>
#include <cassert>
#include <string>

int main() {
    autotouch::Client client("at_test_key", [](const autotouch::HttpRequest& req) {
        assert(req.method == "GET");
        assert(req.url == "https://app.autotouch.ai/api/auth/check");
        return autotouch::HttpResponse{
            200,
            R"({"ok":true,"auth_type":"api_key","email":"rep@example.com"})",
            {},
        };
    });
    const auto auth = client.auth_check();
    assert(auth.ok);
    assert(auth.email == std::string("rep@example.com"));
    return 0;
}
