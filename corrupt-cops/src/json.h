#pragma once
#include <map>
#include <string>
#include <vector>

struct Json {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ } type = NUL;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> a;
    std::map<std::string, Json> o;

    bool isNull() const { return type == NUL; }
    bool isBool() const { return type == BOOL; }
    bool isNum() const { return type == NUM; }
    bool isStr() const { return type == STR; }
    bool isArr() const { return type == ARR; }
    bool isObj() const { return type == OBJ; }
    const Json* get(const char* key) const;
};

// Parses one JSON value. Returns false on any syntax error; never throws.
bool parseJson(const std::string& text, Json& out, std::string& err);
