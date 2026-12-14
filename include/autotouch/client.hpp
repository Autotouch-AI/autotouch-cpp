// Official C++17 header-only SDK for the Autotouch AI REST API.
// Homepage: https://www.autotouch.ai
// License: MIT

#ifndef AUTOTOUCH_CLIENT_HPP
#define AUTOTOUCH_CLIENT_HPP

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace autotouch {

inline constexpr const char* kVersion = "0.1.0";
inline constexpr const char* kDefaultBaseUrl = "https://app.autotouch.ai/api";

/// Outbound HTTP request passed to the configured Transport callback.
struct HttpRequest {
    std::string method;
    std::string url;
    std::map<std::string, std::string> headers;
    std::string body;
};

/// HTTP response returned by the configured Transport callback.
struct HttpResponse {
    int status_code = 0;
    std::string body;
    std::map<std::string, std::string> headers;
};

/// Pluggable HTTP transport callback invoked by Client for every API call.
/// Integrate with libcurl, cpp-httplib, Boost.Beast, WinHTTP, or a mock in tests.
using Transport = std::function<HttpResponse(const HttpRequest&)>;

/// Configuration options for Client.
struct ClientOptions {
    std::string base_url = kDefaultBaseUrl;
    std::string user_agent = std::string("autotouch-cpp/") + kVersion;
};

/// Lightweight JSON value representation with zero external dependencies.
class JsonValue {
public:
    using Array = std::vector<JsonValue>;
    using Object = std::map<std::string, JsonValue>;
    using Storage = std::variant<std::nullptr_t, bool, double, std::string, Array, Object>;

    JsonValue() : data_(nullptr) {}
    JsonValue(std::nullptr_t) : data_(nullptr) {}
    JsonValue(bool value) : data_(value) {}
    JsonValue(int value) : data_(static_cast<double>(value)) {}
    JsonValue(std::int64_t value) : data_(static_cast<double>(value)) {}
    JsonValue(double value) : data_(value) {}
    JsonValue(const char* value) : data_(std::string(value ? value : "")) {}
    JsonValue(std::string value) : data_(std::move(value)) {}
    JsonValue(Array value) : data_(std::move(value)) {}
    JsonValue(Object value) : data_(std::move(value)) {}

    bool is_null() const noexcept { return std::holds_alternative<std::nullptr_t>(data_); }
    bool is_bool() const noexcept { return std::holds_alternative<bool>(data_); }
    bool is_number() const noexcept { return std::holds_alternative<double>(data_); }
    bool is_string() const noexcept { return std::holds_alternative<std::string>(data_); }
    bool is_array() const noexcept { return std::holds_alternative<Array>(data_); }
    bool is_object() const noexcept { return std::holds_alternative<Object>(data_); }

    bool as_bool(bool fallback = false) const noexcept {
        if (const auto* v = std::get_if<bool>(&data_)) {
            return *v;
        }
        return fallback;
    }

    double as_double(double fallback = 0.0) const noexcept {
        if (const auto* v = std::get_if<double>(&data_)) {
            return *v;
        }
        return fallback;
    }

    int as_int(int fallback = 0) const noexcept {
        if (const auto* v = std::get_if<double>(&data_)) {
            return static_cast<int>(*v);
        }
        return fallback;
    }

    std::string as_string(const std::string& fallback = "") const {
        if (const auto* v = std::get_if<std::string>(&data_)) {
            return *v;
        }
        return fallback;
    }

    const Array& as_array() const {
        static const Array kEmpty;
        if (const auto* v = std::get_if<Array>(&data_)) {
            return *v;
        }
        return kEmpty;
    }

    const Object& as_object() const {
        static const Object kEmpty;
        if (const auto* v = std::get_if<Object>(&data_)) {
            return *v;
        }
        return kEmpty;
    }

    const JsonValue* find(const std::string& key) const {
        const auto* obj = std::get_if<Object>(&data_);
        if (!obj) {
            return nullptr;
        }
        const auto it = obj->find(key);
        if (it == obj->end()) {
            return nullptr;
        }
        return &it->second;
    }

private:
    Storage data_;
};

namespace detail {

inline std::string trim(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

inline std::string to_lower_ascii(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

inline std::string escape_json(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 2);
    out.push_back('"');
    for (unsigned char c : input) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
    return out;
}

inline std::string url_encode_segment(const std::string& segment) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(segment.size());
    for (unsigned char c : segment) {
        const bool unreserved =
            (c >= 'A' && c <= 'Z') ||
            (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~';
        if (unreserved) {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(kHex[(c >> 4) & 0x0F]);
            out.push_back(kHex[c & 0x0F]);
        }
    }
    return out;
}

inline std::string encode_string_array(const std::vector<std::string>& items) {
    std::string out = "[";
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) {
            out.push_back(',');
        }
        out += escape_json(items[i]);
    }
    out.push_back(']');
    return out;
}

class JsonObjectBuilder {
public:
    void add_string(const std::string& key, const std::string& value) {
        append_field(key, escape_json(value));
    }

    void add_string_if_non_empty(const std::string& key, const std::string& value) {
        if (!value.empty()) {
            add_string(key, value);
        }
    }

    void add_bool(const std::string& key, bool value) {
        append_field(key, value ? "true" : "false");
    }

    void add_int(const std::string& key, int value) {
        append_field(key, std::to_string(value));
    }

    void add_raw(const std::string& key, const std::string& raw_json) {
        append_field(key, raw_json);
    }

    void add_string_array_if_non_empty(const std::string& key, const std::vector<std::string>& items) {
        if (!items.empty()) {
            append_field(key, encode_string_array(items));
        }
    }

    std::string str() const {
        return "{" + body_ + "}";
    }

private:
    void append_field(const std::string& key, const std::string& raw_value) {
        if (!body_.empty()) {
            body_.push_back(',');
        }
        body_ += escape_json(key);
        body_.push_back(':');
        body_ += raw_value;
    }

    std::string body_;
};

class JsonParser {
public:
    explicit JsonParser(const std::string& text) : text_(text), pos_(0) {}

    bool parse(JsonValue& out) {
        skip_ws();
        if (!parse_value(out, 0)) {
            return false;
        }
        skip_ws();
        return pos_ == text_.size();
    }

private:
    static constexpr int kMaxDepth = 64;

    void skip_ws() {
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool parse_value(JsonValue& out, int depth) {
        if (depth > kMaxDepth || pos_ >= text_.size()) {
            return false;
        }
        skip_ws();
        if (pos_ >= text_.size()) {
            return false;
        }
        const char c = text_[pos_];
        if (c == 'n') return parse_null(out);
        if (c == 't' || c == 'f') return parse_bool(out);
        if (c == '"') {
            std::string s;
            if (!parse_string(s)) return false;
            out = JsonValue(std::move(s));
            return true;
        }
        if (c == '[') return parse_array(out, depth + 1);
        if (c == '{') return parse_object(out, depth + 1);
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number(out);
        return false;
    }

    bool parse_null(JsonValue& out) {
        if (text_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            out = JsonValue(nullptr);
            return true;
        }
        return false;
    }

    bool parse_bool(JsonValue& out) {
        if (text_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out = JsonValue(true);
            return true;
        }
        if (text_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out = JsonValue(false);
            return true;
        }
        return false;
    }

    static void append_utf8(std::string& out, std::uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0x10FFFF) {
            out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool parse_hex4(std::uint32_t& value) {
        if (pos_ + 4 > text_.size()) {
            return false;
        }
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text_[pos_++];
            value <<= 4;
            if (c >= '0' && c <= '9') value |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') value |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') value |= static_cast<std::uint32_t>(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool parse_string(std::string& out) {
        if (pos_ >= text_.size() || text_[pos_] != '"') {
            return false;
        }
        ++pos_;
        out.clear();
        while (pos_ < text_.size()) {
            const char c = text_[pos_++];
            if (c == '"') {
                return true;
            }
            if (static_cast<unsigned char>(c) < 0x20) {
                return false;
            }
            if (c == '\\') {
                if (pos_ >= text_.size()) return false;
                const char esc = text_[pos_++];
                switch (esc) {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        std::uint32_t cp = 0;
                        if (!parse_hex4(cp)) return false;
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            if (pos_ + 2 <= text_.size() && text_[pos_] == '\\' && text_[pos_ + 1] == 'u') {
                                pos_ += 2;
                                std::uint32_t low = 0;
                                if (!parse_hex4(low)) return false;
                                if (low >= 0xDC00 && low <= 0xDFFF) {
                                    cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                                }
                            }
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        return false;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parse_number(JsonValue& out) {
        const std::size_t start = pos_;
        if (text_[pos_] == '-') ++pos_;
        if (pos_ >= text_.size()) return false;
        if (text_[pos_] == '0') {
            ++pos_;
        } else if (text_[pos_] >= '1' && text_[pos_] <= '9') {
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        } else {
            return false;
        }
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') return false;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') return false;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        const std::string num_str = text_.substr(start, pos_ - start);
        char* end_ptr = nullptr;
        const double val = std::strtod(num_str.c_str(), &end_ptr);
        if (!end_ptr || static_cast<std::size_t>(end_ptr - num_str.c_str()) != num_str.size()) {
            return false;
        }
        out = JsonValue(val);
        return true;
    }

    bool parse_array(JsonValue& out, int depth) {
        ++pos_; // skip '['
        JsonValue::Array arr;
        skip_ws();
        if (pos_ < text_.size() && text_[pos_] == ']') {
            ++pos_;
            out = JsonValue(std::move(arr));
            return true;
        }
        while (pos_ < text_.size()) {
            JsonValue elem;
            if (!parse_value(elem, depth)) return false;
            arr.push_back(std::move(elem));
            skip_ws();
            if (pos_ >= text_.size()) return false;
            if (text_[pos_] == ']') {
                ++pos_;
                out = JsonValue(std::move(arr));
                return true;
            }
            if (text_[pos_] != ',') return false;
            ++pos_;
        }
        return false;
    }

    bool parse_object(JsonValue& out, int depth) {
        ++pos_; // skip '{'
        JsonValue::Object obj;
        skip_ws();
        if (pos_ < text_.size() && text_[pos_] == '}') {
            ++pos_;
            out = JsonValue(std::move(obj));
            return true;
        }
        while (pos_ < text_.size()) {
            skip_ws();
            std::string key;
            if (!parse_string(key)) return false;
            skip_ws();
            if (pos_ >= text_.size() || text_[pos_] != ':') return false;
            ++pos_;
            JsonValue val;
            if (!parse_value(val, depth)) return false;
            obj[std::move(key)] = std::move(val);
            skip_ws();
            if (pos_ >= text_.size()) return false;
            if (text_[pos_] == '}') {
                ++pos_;
                out = JsonValue(std::move(obj));
                return true;
            }
            if (text_[pos_] != ',') return false;
            ++pos_;
        }
        return false;
    }

    const std::string& text_;
    std::size_t pos_;
};

inline bool parse_json(const std::string& text, JsonValue& out) {
    JsonParser parser(text);
    return parser.parse(out);
}

inline std::string read_string(const JsonValue& obj, const std::string& key) {
    if (const auto* v = obj.find(key)) {
        if (v->is_string()) {
            return v->as_string();
        }
    }
    return "";
}

inline bool read_bool(const JsonValue& obj, const std::string& key, bool fallback = false) {
    if (const auto* v = obj.find(key)) {
        if (v->is_bool()) {
            return v->as_bool(fallback);
        }
    }
    return fallback;
}

inline std::optional<int> read_optional_int(const JsonValue& obj, const std::string& key) {
    if (const auto* v = obj.find(key)) {
        if (v->is_number()) {
            return v->as_int();
        }
    }
    return std::nullopt;
}

inline std::vector<std::string> read_string_vector(const JsonValue& obj, const std::string& key) {
    std::vector<std::string> out;
    if (const auto* v = obj.find(key)) {
        if (v->is_array()) {
            for (const auto& item : v->as_array()) {
                if (item.is_string()) {
                    out.push_back(item.as_string());
                }
            }
        }
    }
    return out;
}

inline std::string extract_error_message(int status_code, const std::string& raw_body) {
    JsonValue parsed;
    if (parse_json(raw_body, parsed) && parsed.is_object()) {
        if (const auto* detail = parsed.find("detail")) {
            if (detail->is_string() && !trim(detail->as_string()).empty()) {
                return trim(detail->as_string());
            }
            if (detail->is_array()) {
                std::string joined;
                for (const auto& item : detail->as_array()) {
                    const std::string msg = trim(read_string(item, "msg"));
                    if (!msg.empty()) {
                        if (!joined.empty()) joined += "; ";
                        joined += msg;
                    }
                }
                if (!joined.empty()) {
                    return joined;
                }
            }
            if (detail->is_object()) {
                for (const char* key : {"message", "error", "detail"}) {
                    const std::string msg = trim(read_string(*detail, key));
                    if (!msg.empty()) return msg;
                }
            }
        }
        for (const char* key : {"message", "error"}) {
            const std::string msg = trim(read_string(parsed, key));
            if (!msg.empty()) return msg;
        }
    }
    const std::string trimmed = trim(raw_body);
    if (!trimmed.empty() && trimmed.size() <= 512) {
        return trimmed;
    }
    return "request failed with status " + std::to_string(status_code);
}

} // namespace detail

/// Exception thrown when the Autotouch AI REST API returns an HTTP 4xx or 5xx error.
class ApiError : public std::runtime_error {
public:
    ApiError(int status_code,
             std::string message,
             std::string raw_body,
             std::map<std::string, std::string> headers = {})
        : std::runtime_error(format_what(status_code, message)),
          status_code_(status_code),
          message_(std::move(message)),
          raw_body_(std::move(raw_body)),
          headers_(std::move(headers)) {}

    int status_code() const noexcept { return status_code_; }
    const std::string& message() const noexcept { return message_; }
    const std::string& raw_body() const noexcept { return raw_body_; }
    const std::map<std::string, std::string>& headers() const noexcept { return headers_; }

    bool is_auth_error() const noexcept { return status_code_ == 401; }
    bool is_forbidden() const noexcept { return status_code_ == 403; }
    bool is_not_found() const noexcept { return status_code_ == 404; }
    bool is_validation_error() const noexcept { return status_code_ == 400 || status_code_ == 422; }
    bool is_rate_limited() const noexcept { return status_code_ == 429; }
    bool is_server_error() const noexcept { return status_code_ >= 500 && status_code_ < 600; }

private:
    static std::string format_what(int code, const std::string& msg) {
        if (msg.empty()) {
            return "autotouch: HTTP " + std::to_string(code);
        }
        return "autotouch: HTTP " + std::to_string(code) + ": " + msg;
    }

    int status_code_;
    std::string message_;
    std::string raw_body_;
    std::map<std::string, std::string> headers_;
};

/// Response returned by GET /auth/check.
struct AuthCheckResponse {
    bool ok = false;
    std::string auth_type;
    std::string user_id;
    std::string email;
    std::string organization_id;
    std::string api_key_id;
    std::string api_key_name;
    std::vector<std::string> granted_scopes;
    std::vector<std::string> missing_sales_scopes;
    std::string raw_json;
};

/// Email entry attached to a Lead.
struct EmailAddress {
    std::string address;
    std::string type;
    std::string status;
    bool is_primary = false;
    bool verified = false;
};

/// Phone number entry attached to a Lead.
struct PhoneNumber {
    std::string number;
    std::string type;
    std::string status;
    bool is_primary = false;
};

/// Lead record returned by the Autotouch API.
struct Lead {
    std::string id;
    std::string email;
    std::string first_name;
    std::string last_name;
    std::string full_name;
    std::string title;
    std::string company_name;
    std::string company_domain;
    std::string company_id;
    std::string linkedin_url;
    std::string phone_number;
    std::string primary_phone;
    std::vector<EmailAddress> email_addresses;
    std::vector<PhoneNumber> phone_numbers;
    std::string city;
    std::string state;
    std::string country;
    std::string location;
    std::string lead_status;
    std::string notes;
    std::string created_at;
    std::string updated_at;
    std::string raw_json;

    /// Returns the lead's primary email address, checking email first and then email_addresses.
    std::string primary_email() const {
        const std::string direct = detail::trim(email);
        if (!direct.empty()) {
            return direct;
        }
        std::string first;
        for (const auto& entry : email_addresses) {
            const std::string val = detail::trim(entry.address);
            if (val.empty()) continue;
            if (entry.is_primary) return val;
            if (first.empty()) first = val;
        }
        return first;
    }
};

/// Request payload for POST /leads/.
struct CreateLeadRequest {
    std::string email;
    std::string first_name;
    std::string last_name;
    std::string title;
    std::string company_name;
    std::string company_domain;
    std::string linkedin_url;
    std::string phone_number;
    std::string city;
    std::string state;
    std::string country;
    std::string location;
    std::string lead_status;
    std::string notes;
};

/// Request payload for PUT /leads/{lead_id}.
struct UpdateLeadRequest {
    std::string first_name;
    std::string last_name;
    std::string title;
    std::string company_name;
    std::string company_domain;
    std::string linkedin_url;
    std::string city;
    std::string state;
    std::string country;
    std::string location;
    std::string lead_status;
    std::string notes;
};

/// Request payload for POST /leads/query.
struct QueryLeadsRequest {
    std::string search;
    std::string filter_json;
    std::string sort_json;
    int limit = 25;
    std::string cursor;
    std::optional<bool> include_count;
    std::optional<bool> include_research_data;
    std::vector<std::string> visible_columns;
};

/// Response returned by POST /leads/query.
struct QueryLeadsResponse {
    std::vector<Lead> leads;
    std::string next_cursor;
    bool has_more = false;
    std::optional<int> total_count;
    std::string raw_json;
};

/// Company record returned by the Autotouch API.
struct Company {
    std::string id;
    std::string name;
    std::string domain;
    std::string website;
    std::string linkedin_url;
    std::string industry;
    std::string description;
    std::string employee_count;
    std::string revenue;
    std::string city;
    std::string state;
    std::string country;
    std::string zip_code;
    std::string timezone;
    std::string created_at;
    std::string updated_at;
    std::string raw_json;
};

/// Request payload for POST /companies/.
struct CreateCompanyRequest {
    std::string name;
    std::string domain;
    std::string website;
    std::string linkedin_url;
    std::string industry;
    std::string description;
    std::string employee_count;
    std::string revenue;
    std::string city;
    std::string state;
    std::string country;
    std::string zip_code;
    std::string timezone;
};

/// Request payload for PATCH /companies/{company_id}.
struct UpdateCompanyRequest {
    std::string name;
    std::string domain;
    std::string website;
    std::string linkedin_url;
    std::string industry;
    std::string description;
    std::string employee_count;
    std::string revenue;
    std::string city;
    std::string state;
    std::string country;
    std::string zip_code;
    std::string timezone;
};

/// Request payload for POST /companies/query.
struct QueryCompaniesRequest {
    std::string search;
    bool qualified_only = false;
    std::string filter_json;
    std::string sort;
    std::string order;
    int limit = 25;
    std::optional<int> offset;
    std::string cursor;
    std::optional<bool> include_memory;
    std::vector<std::string> columns;
};

/// Response returned by POST /companies/query.
struct QueryCompaniesResponse {
    std::vector<Company> companies;
    std::string next_cursor;
    bool has_more = false;
    std::optional<int> total_count;
    std::optional<int> total;
    std::string raw_json;
};

/// Response returned by POST /leads/delete and POST /companies/delete.
struct DeleteResponse {
    bool ok = true;
    int deleted_count = 0;
    std::string message;
    std::string raw_json;
};

namespace detail {

inline Lead parse_lead_value(const JsonValue& v, std::string raw_json = "") {
    Lead lead;
    lead.id = read_string(v, "id");
    if (lead.id.empty()) {
        lead.id = read_string(v, "_id");
    }
    lead.email = read_string(v, "email");
    lead.first_name = read_string(v, "first_name");
    lead.last_name = read_string(v, "last_name");
    lead.full_name = read_string(v, "full_name");
    lead.title = read_string(v, "title");
    lead.company_name = read_string(v, "company_name");
    lead.company_domain = read_string(v, "company_domain");
    lead.company_id = read_string(v, "company_id");
    lead.linkedin_url = read_string(v, "linkedin_url");
    lead.phone_number = read_string(v, "phone_number");
    lead.primary_phone = read_string(v, "primary_phone");
    lead.city = read_string(v, "city");
    lead.state = read_string(v, "state");
    lead.country = read_string(v, "country");
    lead.location = read_string(v, "location");
    lead.lead_status = read_string(v, "lead_status");
    lead.notes = read_string(v, "notes");
    lead.created_at = read_string(v, "created_at");
    lead.updated_at = read_string(v, "updated_at");
    lead.raw_json = std::move(raw_json);

    if (const auto* emails = v.find("email_addresses"); emails && emails->is_array()) {
        for (const auto& item : emails->as_array()) {
            EmailAddress entry;
            if (item.is_string()) {
                entry.address = item.as_string();
            } else if (item.is_object()) {
                entry.address = read_string(item, "address");
                if (entry.address.empty()) {
                    entry.address = read_string(item, "email");
                }
                entry.type = read_string(item, "type");
                entry.status = read_string(item, "status");
                entry.is_primary = read_bool(item, "is_primary") || read_bool(item, "primary");
                entry.verified = read_bool(item, "verified");
            }
            if (!entry.address.empty()) {
                lead.email_addresses.push_back(std::move(entry));
            }
        }
    }

    if (const auto* phones = v.find("phone_numbers"); phones && phones->is_array()) {
        for (const auto& item : phones->as_array()) {
            PhoneNumber entry;
            if (item.is_string()) {
                entry.number = item.as_string();
            } else if (item.is_object()) {
                entry.number = read_string(item, "number");
                if (entry.number.empty()) {
                    entry.number = read_string(item, "phone");
                }
                entry.type = read_string(item, "type");
                entry.status = read_string(item, "status");
                entry.is_primary = read_bool(item, "is_primary") || read_bool(item, "primary");
            }
            if (!entry.number.empty()) {
                lead.phone_numbers.push_back(std::move(entry));
            }
        }
    }

    return lead;
}

inline Company parse_company_value(const JsonValue& v, std::string raw_json = "") {
    Company company;
    company.id = read_string(v, "id");
    if (company.id.empty()) {
        company.id = read_string(v, "_id");
    }
    company.name = read_string(v, "name");
    company.domain = read_string(v, "domain");
    company.website = read_string(v, "website");
    company.linkedin_url = read_string(v, "linkedin_url");
    company.industry = read_string(v, "industry");
    company.description = read_string(v, "description");
    company.employee_count = read_string(v, "employee_count");
    company.revenue = read_string(v, "revenue");
    company.city = read_string(v, "city");
    company.state = read_string(v, "state");
    company.country = read_string(v, "country");
    company.zip_code = read_string(v, "zip_code");
    company.timezone = read_string(v, "timezone");
    company.created_at = read_string(v, "created_at");
    company.updated_at = read_string(v, "updated_at");
    company.raw_json = std::move(raw_json);
    return company;
}

inline DeleteResponse parse_delete_response(const JsonValue& v, std::string raw_json) {
    DeleteResponse resp;
    resp.ok = read_bool(v, "ok", true);
    if (const auto count = read_optional_int(v, "deleted_count")) {
        resp.deleted_count = *count;
    } else if (const auto count_alt = read_optional_int(v, "deleted")) {
        resp.deleted_count = *count_alt;
    }
    resp.message = read_string(v, "message");
    resp.raw_json = std::move(raw_json);
    return resp;
}

inline std::vector<std::string> normalize_ids(const std::vector<std::string>& ids, const char* param_name) {
    std::vector<std::string> normalized;
    normalized.reserve(ids.size());
    for (const auto& id : ids) {
        const std::string t = trim(id);
        if (!t.empty()) {
            normalized.push_back(t);
        }
    }
    if (normalized.empty()) {
        throw std::invalid_argument(std::string("autotouch: ") + param_name + " must contain at least one non-empty ID");
    }
    return normalized;
}

inline std::string require_non_empty(const std::string& value, const char* param_name) {
    const std::string t = trim(value);
    if (t.empty()) {
        throw std::invalid_argument(std::string("autotouch: ") + param_name + " must not be empty");
    }
    return t;
}

} // namespace detail

/// Client for the Autotouch AI REST API.
class Client {
public:
    /// Constructs a Client with a Developer API Key, pluggable Transport callback,
    /// and optional ClientOptions (defaults to https://app.autotouch.ai/api).
    Client(std::string api_key, Transport transport, ClientOptions options = {})
        : api_key_(detail::trim(api_key)),
          base_url_(normalize_base_url(options.base_url)),
          user_agent_(detail::trim(options.user_agent)),
          transport_(std::move(transport)) {
        if (api_key_.empty()) {
            throw std::invalid_argument("autotouch: API key must not be empty");
        }
        if (!transport_) {
            throw std::invalid_argument("autotouch: transport callback must not be empty");
        }
        if (user_agent_.empty()) {
            user_agent_ = std::string("autotouch-cpp/") + kVersion;
        }
    }

    const std::string& base_url() const noexcept { return base_url_; }
    const std::string& user_agent() const noexcept { return user_agent_; }

    /// Sends an authenticated HTTP request to any Autotouch REST API path.
    HttpResponse raw_request(const std::string& method,
                             const std::string& path,
                             const std::string& json_body = "") const {
        if (path.empty() || path[0] != '/') {
            throw std::invalid_argument("autotouch: request path must start with '/'");
        }
        HttpRequest req;
        req.method = method;
        req.url = base_url_ + path;
        req.headers["Authorization"] = "Bearer " + api_key_;
        req.headers["Accept"] = "application/json";
        req.headers["User-Agent"] = user_agent_;
        if (!json_body.empty()) {
            req.headers["Content-Type"] = "application/json";
            req.body = json_body;
        }

        HttpResponse resp = transport_(req);
        if (resp.status_code < 200 || resp.status_code >= 300) {
            throw ApiError(
                resp.status_code,
                detail::extract_error_message(resp.status_code, resp.body),
                resp.body,
                resp.headers
            );
        }
        return resp;
    }

    // -------------------------------------------------------------------------
    // Auth
    // -------------------------------------------------------------------------

    /// Verifies the configured Developer API Key via GET /auth/check.
    AuthCheckResponse auth_check() const {
        const HttpResponse resp = raw_request("GET", "/auth/check");
        const JsonValue parsed = parse_or_throw(resp.body);

        AuthCheckResponse out;
        out.ok = detail::read_bool(parsed, "ok", false);
        out.auth_type = detail::read_string(parsed, "auth_type");
        out.user_id = detail::read_string(parsed, "user_id");
        out.email = detail::read_string(parsed, "email");
        out.organization_id = detail::read_string(parsed, "organization_id");
        out.api_key_id = detail::read_string(parsed, "api_key_id");
        out.api_key_name = detail::read_string(parsed, "api_key_name");
        out.granted_scopes = detail::read_string_vector(parsed, "granted_scopes");
        out.missing_sales_scopes = detail::read_string_vector(parsed, "missing_sales_scopes");
        out.raw_json = resp.body;
        return out;
    }

    // -------------------------------------------------------------------------
    // Leads
    // -------------------------------------------------------------------------

    /// Creates a new lead via POST /leads/.
    Lead create_lead(const CreateLeadRequest& request) const {
        detail::JsonObjectBuilder payload;
        payload.add_string_if_non_empty("email", request.email);
        payload.add_string_if_non_empty("first_name", request.first_name);
        payload.add_string_if_non_empty("last_name", request.last_name);
        payload.add_string_if_non_empty("title", request.title);
        payload.add_string_if_non_empty("company_name", request.company_name);
        payload.add_string_if_non_empty("company_domain", request.company_domain);
        payload.add_string_if_non_empty("linkedin_url", request.linkedin_url);
        payload.add_string_if_non_empty("phone_number", request.phone_number);
        payload.add_string_if_non_empty("city", request.city);
        payload.add_string_if_non_empty("state", request.state);
        payload.add_string_if_non_empty("country", request.country);
        payload.add_string_if_non_empty("location", request.location);
        payload.add_string_if_non_empty("lead_status", request.lead_status);
        payload.add_string_if_non_empty("notes", request.notes);

        const HttpResponse resp = raw_request("POST", "/leads/", payload.str());
        const JsonValue parsed = parse_or_throw(resp.body);
        return detail::parse_lead_value(parsed, resp.body);
    }

    /// Retrieves a single lead by ID via GET /leads/{lead_id}.
    Lead get_lead(const std::string& lead_id) const {
        const std::string id = detail::require_non_empty(lead_id, "lead_id");
        const HttpResponse resp = raw_request("GET", "/leads/" + detail::url_encode_segment(id));
        const JsonValue parsed = parse_or_throw(resp.body);
        return detail::parse_lead_value(parsed, resp.body);
    }

    /// Updates mutable scalar fields on a lead via PUT /leads/{lead_id}.
    Lead update_lead(const std::string& lead_id, const UpdateLeadRequest& request) const {
        const std::string id = detail::require_non_empty(lead_id, "lead_id");
        detail::JsonObjectBuilder payload;
        payload.add_string_if_non_empty("first_name", request.first_name);
        payload.add_string_if_non_empty("last_name", request.last_name);
        payload.add_string_if_non_empty("title", request.title);
        payload.add_string_if_non_empty("company_name", request.company_name);
        payload.add_string_if_non_empty("company_domain", request.company_domain);
        payload.add_string_if_non_empty("linkedin_url", request.linkedin_url);
        payload.add_string_if_non_empty("city", request.city);
        payload.add_string_if_non_empty("state", request.state);
        payload.add_string_if_non_empty("country", request.country);
        payload.add_string_if_non_empty("location", request.location);
        payload.add_string_if_non_empty("lead_status", request.lead_status);
        payload.add_string_if_non_empty("notes", request.notes);

        const HttpResponse resp = raw_request("PUT", "/leads/" + detail::url_encode_segment(id), payload.str());
        const JsonValue parsed = parse_or_throw(resp.body);
        return detail::parse_lead_value(parsed, resp.body);
    }

    /// Searches, filters, and paginates leads via POST /leads/query.
    QueryLeadsResponse query_leads(const QueryLeadsRequest& request = {}) const {
        const int limit = request.limit == 0 ? 25 : request.limit;
        if (limit < 0) {
            throw std::invalid_argument("autotouch: limit must be at least 1");
        }

        detail::JsonObjectBuilder pagination;
        pagination.add_int("limit", limit);
        const std::string cursor = detail::trim(request.cursor);
        if (!cursor.empty()) {
            pagination.add_string("cursor", cursor);
        }

        detail::JsonObjectBuilder payload;
        payload.add_raw("pagination", pagination.str());
        payload.add_string_if_non_empty("search", request.search);
        if (!request.filter_json.empty()) {
            payload.add_raw("filter", request.filter_json);
        }
        if (!request.sort_json.empty()) {
            payload.add_raw("sort", request.sort_json);
        }
        if (request.include_count.has_value()) {
            payload.add_bool("include_count", *request.include_count);
        }
        if (request.include_research_data.has_value()) {
            payload.add_bool("include_research_data", *request.include_research_data);
        }
        payload.add_string_array_if_non_empty("visible_columns", request.visible_columns);

        const HttpResponse resp = raw_request("POST", "/leads/query", payload.str());
        const JsonValue parsed = parse_or_throw(resp.body);

        QueryLeadsResponse out;
        if (const auto* items = parsed.find("leads"); items && items->is_array()) {
            out.leads.reserve(items->as_array().size());
            for (const auto& item : items->as_array()) {
                out.leads.push_back(detail::parse_lead_value(item));
            }
        }
        out.next_cursor = detail::read_string(parsed, "next_cursor");
        out.has_more = detail::read_bool(parsed, "has_more", false);
        out.total_count = detail::read_optional_int(parsed, "total_count");
        out.raw_json = resp.body;
        return out;
    }

    /// Deletes one or more leads by ID via POST /leads/delete.
    DeleteResponse delete_leads(const std::vector<std::string>& lead_ids) const {
        const auto ids = detail::normalize_ids(lead_ids, "lead_ids");
        detail::JsonObjectBuilder selection;
        selection.add_string("mode", "ids");
        selection.add_raw("ids", detail::encode_string_array(ids));

        detail::JsonObjectBuilder payload;
        payload.add_raw("selection", selection.str());

        const HttpResponse resp = raw_request("POST", "/leads/delete", payload.str());
        const JsonValue parsed = parse_or_throw(resp.body);
        return detail::parse_delete_response(parsed, resp.body);
    }

    // -------------------------------------------------------------------------
    // Companies
    // -------------------------------------------------------------------------

    /// Creates a new company via POST /companies/.
    Company create_company(const CreateCompanyRequest& request) const {
        detail::JsonObjectBuilder payload;
        payload.add_string_if_non_empty("name", request.name);
        payload.add_string_if_non_empty("domain", request.domain);
        payload.add_string_if_non_empty("website", request.website);
        payload.add_string_if_non_empty("linkedin_url", request.linkedin_url);
        payload.add_string_if_non_empty("industry", request.industry);
        payload.add_string_if_non_empty("description", request.description);
        payload.add_string_if_non_empty("employee_count", request.employee_count);
        payload.add_string_if_non_empty("revenue", request.revenue);
        payload.add_string_if_non_empty("city", request.city);
        payload.add_string_if_non_empty("state", request.state);
        payload.add_string_if_non_empty("country", request.country);
        payload.add_string_if_non_empty("zip_code", request.zip_code);
        payload.add_string_if_non_empty("timezone", request.timezone);

        const HttpResponse resp = raw_request("POST", "/companies/", payload.str());
        const JsonValue parsed = parse_or_throw(resp.body);
        return detail::parse_company_value(parsed, resp.body);
    }

    /// Retrieves a single company by ID via GET /companies/{company_id}.
    Company get_company(const std::string& company_id) const {
        const std::string id = detail::require_non_empty(company_id, "company_id");
        const HttpResponse resp = raw_request("GET", "/companies/" + detail::url_encode_segment(id));
        const JsonValue parsed = parse_or_throw(resp.body);
        return detail::parse_company_value(parsed, resp.body);
    }

    /// Updates mutable fields on an existing company via PATCH /companies/{company_id}.
    Company update_company(const std::string& company_id, const UpdateCompanyRequest& request) const {
        const std::string id = detail::require_non_empty(company_id, "company_id");
        detail::JsonObjectBuilder payload;
        payload.add_string_if_non_empty("name", request.name);
        payload.add_string_if_non_empty("domain", request.domain);
        payload.add_string_if_non_empty("website", request.website);
        payload.add_string_if_non_empty("linkedin_url", request.linkedin_url);
        payload.add_string_if_non_empty("industry", request.industry);
        payload.add_string_if_non_empty("description", request.description);
        payload.add_string_if_non_empty("employee_count", request.employee_count);
        payload.add_string_if_non_empty("revenue", request.revenue);
        payload.add_string_if_non_empty("city", request.city);
        payload.add_string_if_non_empty("state", request.state);
        payload.add_string_if_non_empty("country", request.country);
        payload.add_string_if_non_empty("zip_code", request.zip_code);
        payload.add_string_if_non_empty("timezone", request.timezone);

        const HttpResponse resp = raw_request("PATCH", "/companies/" + detail::url_encode_segment(id), payload.str());
        const JsonValue parsed = parse_or_throw(resp.body);
        return detail::parse_company_value(parsed, resp.body);
    }

    /// Searches, filters, and paginates companies via POST /companies/query.
    QueryCompaniesResponse query_companies(const QueryCompaniesRequest& request = {}) const {
        const int limit = request.limit == 0 ? 25 : request.limit;
        if (limit < 0) {
            throw std::invalid_argument("autotouch: limit must be at least 1");
        }

        detail::JsonObjectBuilder payload;
        payload.add_bool("qualified_only", request.qualified_only);
        payload.add_int("limit", limit);
        payload.add_string_if_non_empty("search", request.search);
        if (!request.filter_json.empty()) {
            payload.add_raw("filter", request.filter_json);
        }
        payload.add_string_if_non_empty("sort", request.sort);
        payload.add_string_if_non_empty("order", request.order);
        if (request.offset.has_value()) {
            payload.add_int("offset", *request.offset);
        }
        const std::string cursor = detail::trim(request.cursor);
        if (!cursor.empty()) {
            payload.add_string("cursor", cursor);
        }
        if (request.include_memory.has_value()) {
            payload.add_bool("include_memory", *request.include_memory);
        }
        payload.add_string_array_if_non_empty("columns", request.columns);

        const HttpResponse resp = raw_request("POST", "/companies/query", payload.str());
        const JsonValue parsed = parse_or_throw(resp.body);

        QueryCompaniesResponse out;
        if (const auto* items = parsed.find("companies"); items && items->is_array()) {
            out.companies.reserve(items->as_array().size());
            for (const auto& item : items->as_array()) {
                out.companies.push_back(detail::parse_company_value(item));
            }
        }
        out.next_cursor = detail::read_string(parsed, "next_cursor");
        out.has_more = detail::read_bool(parsed, "has_more", false);
        out.total_count = detail::read_optional_int(parsed, "total_count");
        out.total = detail::read_optional_int(parsed, "total");
        out.raw_json = resp.body;
        return out;
    }

    /// Deletes one or more companies by ID via POST /companies/delete.
    DeleteResponse delete_companies(const std::vector<std::string>& company_ids) const {
        const auto ids = detail::normalize_ids(company_ids, "company_ids");
        detail::JsonObjectBuilder selection;
        selection.add_string("mode", "ids");
        selection.add_raw("ids", detail::encode_string_array(ids));

        detail::JsonObjectBuilder payload;
        payload.add_raw("selection", selection.str());

        const HttpResponse resp = raw_request("POST", "/companies/delete", payload.str());
        const JsonValue parsed = parse_or_throw(resp.body);
        return detail::parse_delete_response(parsed, resp.body);
    }

private:
    static std::string normalize_base_url(const std::string& raw) {
        std::string url = detail::trim(raw);
        while (!url.empty() && url.back() == '/') {
            url.pop_back();
        }
        if (url.empty()) {
            throw std::invalid_argument("autotouch: base URL must not be empty");
        }
        const std::string lower = detail::to_lower_ascii(url);
        const bool has_http = lower.rfind("http://", 0) == 0 && url.size() > 7;
        const bool has_https = lower.rfind("https://", 0) == 0 && url.size() > 8;
        if (!has_http && !has_https) {
            throw std::invalid_argument("autotouch: base URL must start with http:// or https://");
        }
        return url;
    }

    static JsonValue parse_or_throw(const std::string& body) {
        if (detail::trim(body).empty()) {
            return JsonValue(JsonValue::Object{});
        }
        JsonValue parsed;
        if (!detail::parse_json(body, parsed)) {
            throw std::runtime_error("autotouch: failed to parse JSON response body");
        }
        return parsed;
    }

    std::string api_key_;
    std::string base_url_;
    std::string user_agent_;
    Transport transport_;
};

} // namespace autotouch

#endif // AUTOTOUCH_CLIENT_HPP
