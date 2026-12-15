# autotouch-cpp

Official header-only C++17 SDK for the [Autotouch AI](https://www.autotouch.ai) REST API.

Autotouch is the AI-first sales engagement platform for growing sales teams. AI agents research accounts, find verified emails and mobiles, build sequences, and queue parallel-dialer calls. Reps approve every email and message before it goes out, and have the conversations.

## Features

- **Zero external dependencies**: Single header (`<autotouch/client.hpp>`) written in standard C++17 with a built-in JSON encoder/parser and pluggable HTTP `Transport` callback (bring `libcurl`, `cpp-httplib`, `Boost.Beast`, `WinHTTP`, or a mock in unit tests).
- **Verified REST API endpoints**:
  - `GET /auth/check` — `client.auth_check()`
  - `POST /leads/`, `GET /leads/{id}`, `PUT /leads/{id}`, `POST /leads/query`, `POST /leads/delete`
  - `POST /companies/`, `GET /companies/{id}`, `PATCH /companies/{id}`, `POST /companies/query`, `POST /companies/delete`
  - `client.raw_request(method, path, json_body)` for any additional Autotouch REST API endpoint.
- **CMake packaging**: Installs `autotouchConfig.cmake` and exports the `autotouch::autotouch` interface target (`find_package(autotouch CONFIG REQUIRED)`).

## Installation

### Bazel (Bzlmod)

Add `autotouch-cpp` to your `MODULE.bazel`:

```starlark
bazel_dep(name = "autotouch-cpp", version = "0.1.1")
```

Then depend on `@autotouch-cpp` in your `BUILD.bazel`:

```starlark
cc_binary(
    name = "my_app",
    srcs = ["main.cpp"],
    deps = ["@autotouch-cpp"],
)
```

### CMake (FetchContent or install)

```cmake
find_package(autotouch CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE autotouch::autotouch)
```

### Build and run tests from source

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Quickstart

```cpp
#include <autotouch/client.hpp>
#include <iostream>

int main() {
    // Provide any HTTP transport (libcurl, cpp-httplib, Boost.Beast, WinHTTP, etc.)
    autotouch::Transport transport = [](const autotouch::HttpRequest& req) {
        // Send req.method to req.url with req.headers and req.body
        return autotouch::HttpResponse{200, R"({"ok":true,"email":"rep@example.com"})", {}};
    };

    autotouch::Client client("YOUR_AUTOTOUCH_API_KEY", transport);

    const auto auth = client.auth_check();
    std::cout << "Authenticated as: " << auth.email << "\n";

    autotouch::QueryLeadsRequest query;
    query.search = "acme";
    query.limit = 10;
    const auto leads = client.query_leads(query);
    for (const auto& lead : leads.leads) {
        std::cout << lead.id << " " << lead.primary_email() << "\n";
    }
}
```

## Documentation

- Website: [https://www.autotouch.ai](https://www.autotouch.ai)
- API Quickstart: [https://www.autotouch.ai/docs/api/quickstart](https://www.autotouch.ai/docs/api/quickstart)
- Base URL: `https://app.autotouch.ai/api` (`Authorization: Bearer <apiKey>`)

## License

MIT — see [LICENSE](LICENSE).
