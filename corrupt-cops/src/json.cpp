#include "json.h"

#include <cctype>
#include <cstdlib>

const Json* Json::get(const char* key) const {
    if (type != OBJ) return nullptr;
    auto it = o.find(key);
    return it == o.end() ? nullptr : &it->second;
}

namespace {

struct Parser {
    const std::string& t;
    size_t i = 0;
    std::string err;

    explicit Parser(const std::string& text) : t(text) {}

    void skip() {
        while (i < t.size() && std::isspace(static_cast<unsigned char>(t[i]))) i++;
    }
    bool fail(const char* why) {
        err = why;
        return false;
    }
    bool eat(char c) {
        skip();
        if (i < t.size() && t[i] == c) {
            i++;
            return true;
        }
        return false;
    }
    bool parseValue(Json& out) {
        skip();
        if (i >= t.size()) return fail("unexpected end of JSON");
        const char c = t[i];
        if (c == '{') return parseObj(out);
        if (c == '[') return parseArr(out);
        if (c == '"') return parseStr(out);
        if (c == 't' || c == 'f') return parseBool(out);
        if (c == 'n') return parseNull(out);
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parseNum(out);
        return fail("unexpected character in JSON");
    }
    bool parseNull(Json& out) {
        if (t.compare(i, 4, "null") != 0) return fail("bad null");
        i += 4;
        out = Json{};
        return true;
    }
    bool parseBool(Json& out) {
        if (t.compare(i, 4, "true") == 0) {
            i += 4;
            out = Json{};
            out.type = Json::BOOL;
            out.b = true;
            return true;
        }
        if (t.compare(i, 5, "false") == 0) {
            i += 5;
            out = Json{};
            out.type = Json::BOOL;
            out.b = false;
            return true;
        }
        return fail("bad boolean");
    }
    bool parseNum(Json& out) {
        const char* start = t.c_str() + i;
        char* end = nullptr;
        const double v = std::strtod(start, &end);
        if (end == start) return fail("bad number");
        i += static_cast<size_t>(end - start);
        out = Json{};
        out.type = Json::NUM;
        out.n = v;
        return true;
    }
    bool parseStr(Json& out) {
        if (t[i] != '"') return fail("expected string");
        i++;
        std::string s;
        while (i < t.size()) {
            const unsigned char c = static_cast<unsigned char>(t[i++]);
            if (c == '"') {
                out = Json{};
                out.type = Json::STR;
                out.s = std::move(s);
                return true;
            }
            if (c == '\\') {
                if (i >= t.size()) return fail("unterminated escape");
                const char e = t[i++];
                if (e == '"' || e == '\\' || e == '/') s += e;
                else if (e == 'b') s += '\b';
                else if (e == 'f') s += '\f';
                else if (e == 'n') s += '\n';
                else if (e == 'r') s += '\r';
                else if (e == 't') s += '\t';
                else if (e == 'u') {
                    if (i + 4 > t.size()) return fail("bad unicode escape");
                    i += 4;  // keep the source; locations.json is ASCII
                    s += '?';
                } else return fail("bad escape");
            } else if (c < 0x20) return fail("control character in string");
            else s += static_cast<char>(c);
        }
        return fail("unterminated string");
    }
    bool parseArr(Json& out) {
        i++;
        out = Json{};
        out.type = Json::ARR;
        skip();
        if (eat(']')) return true;
        for (;;) {
            Json item;
            if (!parseValue(item)) return false;
            out.a.push_back(std::move(item));
            skip();
            if (eat(']')) return true;
            if (!eat(',')) return fail("expected comma in array");
        }
    }
    bool parseObj(Json& out) {
        i++;
        out = Json{};
        out.type = Json::OBJ;
        skip();
        if (eat('}')) return true;
        for (;;) {
            skip();
            Json key;
            if (!parseStr(key)) return false;
            if (!eat(':')) return fail("expected colon in object");
            Json val;
            if (!parseValue(val)) return false;
            out.o[key.s] = std::move(val);
            skip();
            if (eat('}')) return true;
            if (!eat(',')) return fail("expected comma in object");
        }
    }
};

}  // namespace

bool parseJson(const std::string& text, Json& out, std::string& err) {
    Parser p(text);
    if (!p.parseValue(out)) {
        err = p.err;
        return false;
    }
    p.skip();
    if (p.i != text.size()) {
        err = "trailing data after JSON";
        return false;
    }
    return true;
}
