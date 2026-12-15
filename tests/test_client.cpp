#include <autotouch/client.hpp>

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void expect_true(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": expected true: " << expr << "\n";
        ++g_failures;
    }
}

template <typename T, typename U>
void expect_eq(const T& actual, const U& expected, const char* expr, int line) {
    if (!(actual == expected)) {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        ++g_failures;
    }
}

#define EXPECT_TRUE(x) expect_true((x), #x, __LINE__)
#define EXPECT_EQ(a, b) expect_eq((a), (b), #a " == " #b, __LINE__)

void test_constructor_validation() {
    auto noop = [](const autotouch::HttpRequest&) { return autotouch::HttpResponse{200, "{}", {}}; };

    bool threw_key = false;
    try {
        autotouch::Client client("   ", noop);
    } catch (const std::invalid_argument&) {
        threw_key = true;
    }
    EXPECT_TRUE(threw_key);

    bool threw_transport = false;
    try {
        autotouch::Client client("at_test_key", nullptr);
    } catch (const std::invalid_argument&) {
        threw_transport = true;
    }
    EXPECT_TRUE(threw_transport);

    bool threw_url = false;
    try {
        autotouch::ClientOptions opts;
        opts.base_url = "ftp://invalid.example.com";
        autotouch::Client client("at_test_key", noop, opts);
    } catch (const std::invalid_argument&) {
        threw_url = true;
    }
    EXPECT_TRUE(threw_url);

    autotouch::ClientOptions opts;
    opts.base_url = "https://app.autotouch.ai/api///";
    autotouch::Client client("at_test_key", noop, opts);
    EXPECT_EQ(client.base_url(), std::string("https://app.autotouch.ai/api"));
}

void test_auth_check() {
    autotouch::HttpRequest captured;
    autotouch::Client client("at_live_secret", [&](const autotouch::HttpRequest& req) {
        captured = req;
        return autotouch::HttpResponse{
            200,
            R"({
                "ok": true,
                "auth_type": "api_key",
                "user_id": "usr_123",
                "email": "rep@example.com",
                "organization_id": "org_456",
                "api_key_id": "key_789",
                "api_key_name": "CI Key",
                "granted_scopes": ["leads:read", "leads:write"],
                "missing_sales_scopes": []
            })",
            {}
        };
    });

    const auto res = client.auth_check();
    EXPECT_EQ(captured.method, std::string("GET"));
    EXPECT_EQ(captured.url, std::string("https://app.autotouch.ai/api/auth/check"));
    EXPECT_EQ(captured.headers["Authorization"], std::string("Bearer at_live_secret"));
    EXPECT_EQ(captured.headers["Accept"], std::string("application/json"));
    EXPECT_EQ(captured.headers["User-Agent"], std::string("autotouch-cpp/") + autotouch::kVersion);
    EXPECT_TRUE(captured.headers.find("Content-Type") == captured.headers.end());

    EXPECT_TRUE(res.ok);
    EXPECT_EQ(res.auth_type, std::string("api_key"));
    EXPECT_EQ(res.user_id, std::string("usr_123"));
    EXPECT_EQ(res.email, std::string("rep@example.com"));
    EXPECT_EQ(res.organization_id, std::string("org_456"));
    EXPECT_EQ(res.api_key_id, std::string("key_789"));
    EXPECT_EQ(res.api_key_name, std::string("CI Key"));
    EXPECT_EQ(res.granted_scopes.size(), static_cast<std::size_t>(2));
    EXPECT_EQ(res.granted_scopes[0], std::string("leads:read"));
    EXPECT_EQ(res.granted_scopes[1], std::string("leads:write"));
}

void test_leads_crud_query_delete() {
    std::vector<autotouch::HttpRequest> requests;
    autotouch::Client client("at_key", [&](const autotouch::HttpRequest& req) {
        requests.push_back(req);
        if (req.method == "POST" && req.url == "https://app.autotouch.ai/api/leads/") {
            return autotouch::HttpResponse{
                201,
                R"({
                    "_id": "lead_01",
                    "first_name": "Ada",
                    "last_name": "Lovelace",
                    "email": "ada@example.com",
                    "title": "VP \"Engineering\""
                })",
                {}
            };
        }
        if (req.method == "GET" && req.url == "https://app.autotouch.ai/api/leads/lead%2001%2Fx") {
            return autotouch::HttpResponse{
                200,
                R"({
                    "id": "lead 01/x",
                    "first_name": "Ada",
                    "email_addresses": [
                        {"address": "alt@example.com", "is_primary": false},
                        {"email": "ada@example.com", "primary": true, "verified": true}
                    ],
                    "phone_numbers": [
                        {"number": "+15550100", "is_primary": true}
                    ]
                })",
                {}
            };
        }
        if (req.method == "PUT" && req.url == "https://app.autotouch.ai/api/leads/lead_01") {
            return autotouch::HttpResponse{
                200,
                R"({"id": "lead_01", "title": "CTO", "notes": "Updated\nLine 2"})",
                {}
            };
        }
        if (req.method == "POST" && req.url == "https://app.autotouch.ai/api/leads/query") {
            return autotouch::HttpResponse{
                200,
                R"({
                    "leads": [
                        {"id": "lead_01", "email_addresses": ["ada@example.com"]},
                        {"id": "lead_02", "email": "grace@example.com"}
                    ],
                    "next_cursor": "cur_next",
                    "has_more": true,
                    "total_count": 42
                })",
                {}
            };
        }
        if (req.method == "POST" && req.url == "https://app.autotouch.ai/api/leads/delete") {
            return autotouch::HttpResponse{
                200,
                R"({"ok": true, "deleted_count": 2})",
                {}
            };
        }
        return autotouch::HttpResponse{404, R"({"detail": "unexpected route"})", {}};
    });

    autotouch::CreateLeadRequest create_req;
    create_req.email = "ada@example.com";
    create_req.first_name = "Ada";
    create_req.last_name = "Lovelace";
    create_req.title = "VP \"Engineering\"";
    const auto created = client.create_lead(create_req);
    EXPECT_EQ(created.id, std::string("lead_01"));
    EXPECT_EQ(created.title, std::string("VP \"Engineering\""));
    EXPECT_EQ(requests.back().headers["Content-Type"], std::string("application/json"));
    EXPECT_TRUE(requests.back().body.find("\"title\":\"VP \\\"Engineering\\\"\"") != std::string::npos);

    const auto fetched = client.get_lead("lead 01/x");
    EXPECT_EQ(fetched.id, std::string("lead 01/x"));
    EXPECT_EQ(fetched.primary_email(), std::string("ada@example.com"));
    EXPECT_EQ(fetched.phone_numbers.size(), static_cast<std::size_t>(1));
    EXPECT_EQ(fetched.phone_numbers[0].number, std::string("+15550100"));

    autotouch::UpdateLeadRequest update_req;
    update_req.title = "CTO";
    update_req.notes = "Updated\nLine 2";
    const auto updated = client.update_lead("lead_01", update_req);
    EXPECT_EQ(updated.title, std::string("CTO"));
    EXPECT_EQ(updated.notes, std::string("Updated\nLine 2"));

    autotouch::QueryLeadsRequest query_req;
    query_req.search = "ada";
    query_req.limit = 10;
    query_req.cursor = "cur_prev";
    query_req.include_count = true;
    const auto page = client.query_leads(query_req);
    EXPECT_EQ(page.leads.size(), static_cast<std::size_t>(2));
    EXPECT_EQ(page.leads[0].primary_email(), std::string("ada@example.com"));
    EXPECT_EQ(page.next_cursor, std::string("cur_next"));
    EXPECT_TRUE(page.has_more);
    EXPECT_TRUE(page.total_count.has_value());
    EXPECT_EQ(*page.total_count, 42);
    EXPECT_TRUE(requests.back().body.find("\"pagination\":{\"limit\":10,\"cursor\":\"cur_prev\"}") != std::string::npos);

    const auto deleted = client.delete_leads({"lead_01", "lead_02"});
    EXPECT_TRUE(deleted.ok);
    EXPECT_EQ(deleted.deleted_count, 2);
    EXPECT_EQ(
        requests.back().body,
        std::string(R"({"selection":{"mode":"ids","ids":["lead_01","lead_02"]}})")
    );
}

void test_companies_crud_query_delete() {
    std::vector<autotouch::HttpRequest> requests;
    autotouch::Client client("at_key", [&](const autotouch::HttpRequest& req) {
        requests.push_back(req);
        if (req.method == "POST" && req.url == "https://app.autotouch.ai/api/companies/") {
            return autotouch::HttpResponse{
                201,
                R"({"id": "cmp_01", "name": "Acme Corp", "domain": "acme.com"})",
                {}
            };
        }
        if (req.method == "GET" && req.url == "https://app.autotouch.ai/api/companies/cmp_01") {
            return autotouch::HttpResponse{
                200,
                R"({"id": "cmp_01", "name": "Acme Corp", "domain": "acme.com", "industry": "Software"})",
                {}
            };
        }
        if (req.method == "PATCH" && req.url == "https://app.autotouch.ai/api/companies/cmp_01") {
            return autotouch::HttpResponse{
                200,
                R"({"id": "cmp_01", "name": "Acme Inc", "domain": "acme.com"})",
                {}
            };
        }
        if (req.method == "POST" && req.url == "https://app.autotouch.ai/api/companies/query") {
            return autotouch::HttpResponse{
                200,
                R"({
                    "companies": [{"id": "cmp_01", "name": "Acme Inc", "domain": "acme.com"}],
                    "has_more": false,
                    "total": 1
                })",
                {}
            };
        }
        if (req.method == "POST" && req.url == "https://app.autotouch.ai/api/companies/delete") {
            return autotouch::HttpResponse{
                200,
                R"({"ok": true, "deleted_count": 1})",
                {}
            };
        }
        return autotouch::HttpResponse{404, R"({"detail": "unexpected route"})", {}};
    });

    autotouch::CreateCompanyRequest create_req;
    create_req.name = "Acme Corp";
    create_req.domain = "acme.com";
    const auto created = client.create_company(create_req);
    EXPECT_EQ(created.id, std::string("cmp_01"));
    EXPECT_EQ(created.name, std::string("Acme Corp"));

    const auto fetched = client.get_company("cmp_01");
    EXPECT_EQ(fetched.industry, std::string("Software"));

    autotouch::UpdateCompanyRequest update_req;
    update_req.name = "Acme Inc";
    const auto updated = client.update_company("cmp_01", update_req);
    EXPECT_EQ(updated.name, std::string("Acme Inc"));
    EXPECT_EQ(requests.back().method, std::string("PATCH"));

    autotouch::QueryCompaniesRequest query_req;
    query_req.search = "acme";
    query_req.qualified_only = true;
    query_req.limit = 15;
    query_req.columns = {"name", "domain"};
    const auto page = client.query_companies(query_req);
    EXPECT_EQ(page.companies.size(), static_cast<std::size_t>(1));
    EXPECT_EQ(page.companies[0].domain, std::string("acme.com"));
    EXPECT_TRUE(page.total.has_value());
    EXPECT_EQ(*page.total, 1);
    EXPECT_TRUE(requests.back().body.find("\"qualified_only\":true") != std::string::npos);
    EXPECT_TRUE(requests.back().body.find("\"columns\":[\"name\",\"domain\"]") != std::string::npos);

    const auto deleted = client.delete_companies({"cmp_01"});
    EXPECT_TRUE(deleted.ok);
    EXPECT_EQ(deleted.deleted_count, 1);
}

void test_api_errors() {
    auto make_client = [](int status, std::string body) {
        return autotouch::Client("at_key", [status, body = std::move(body)](const autotouch::HttpRequest&) {
            return autotouch::HttpResponse{status, body, {}};
        });
    };

    try {
        make_client(401, R"({"detail": "Invalid API key"})").auth_check();
        EXPECT_TRUE(false);
    } catch (const autotouch::ApiError& err) {
        EXPECT_TRUE(err.is_auth_error());
        EXPECT_EQ(err.status_code(), 401);
        EXPECT_EQ(err.message(), std::string("Invalid API key"));
    }

    try {
        make_client(422, R"({"detail": [{"msg": "field required"}, {"msg": "invalid email"}]})").create_lead({});
        EXPECT_TRUE(false);
    } catch (const autotouch::ApiError& err) {
        EXPECT_TRUE(err.is_validation_error());
        EXPECT_EQ(err.message(), std::string("field required; invalid email"));
    }

    try {
        make_client(429, R"({"error": "rate limit exceeded"})").query_leads({});
        EXPECT_TRUE(false);
    } catch (const autotouch::ApiError& err) {
        EXPECT_TRUE(err.is_rate_limited());
        EXPECT_EQ(err.message(), std::string("rate limit exceeded"));
    }

    try {
        make_client(503, R"({"message": "service unavailable"})").get_company("cmp_01");
        EXPECT_TRUE(false);
    } catch (const autotouch::ApiError& err) {
        EXPECT_TRUE(err.is_server_error());
        EXPECT_EQ(err.message(), std::string("service unavailable"));
    }
}

} // namespace

int main() {
    test_constructor_validation();
    test_auth_check();
    test_leads_crud_query_delete();
    test_companies_crud_query_delete();
    test_api_errors();

    if (g_failures > 0) {
        std::cerr << g_failures << " test assertion(s) failed.\n";
        return 1;
    }
    std::cout << "All autotouch-cpp tests passed.\n";
    return 0;
}
