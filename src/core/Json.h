#pragma once

#include <cctype>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace tl {

// Minimal recursive-descent JSON reader for data-driven configs.
class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    std::string text;
    std::vector<Json> array;
    std::map<std::string, Json> object;

    bool Parse(const std::string& src) {
        Parser parser(src);
        Json root;
        if (!parser.ParseValue(root)) return false;
        parser.SkipWs();
        if (!parser.AtEnd()) return false;
        *this = std::move(root);
        return true;
    }

    const Json* Find(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        auto it = object.find(key);
        return it == object.end() ? nullptr : &it->second;
    }

    double Number(const std::string& key, double def) const {
        const Json* v = Find(key);
        return (v && v->type == Type::Number) ? v->number : def;
    }

    bool Bool(const std::string& key, bool def) const {
        const Json* v = Find(key);
        return (v && v->type == Type::Bool) ? v->boolean : def;
    }

    std::string String(const std::string& key, const std::string& def) const {
        const Json* v = Find(key);
        return (v && v->type == Type::String) ? v->text : def;
    }

private:
    struct Parser {
        const std::string& src;
        std::size_t pos = 0;

        explicit Parser(const std::string& s) : src(s) {}

        bool AtEnd() const { return pos >= src.size(); }
        void SkipWs() {
            while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) {
                ++pos;
            }
        }

        bool Literal(const char* lit) {
            const std::size_t n = std::char_traits<char>::length(lit);
            if (pos + n > src.size()) return false;
            if (src.compare(pos, n, lit) != 0) return false;
            pos += n;
            return true;
        }

        bool ParseString(std::string& out) {
            if (AtEnd() || src[pos] != '"') return false;
            ++pos;
            out.clear();
            while (!AtEnd()) {
                const char c = src[pos++];
                if (c == '"') return true;
                if (c == '\\') {
                    if (AtEnd()) return false;
                    const char esc = src[pos++];
                    if (esc == 'n') out.push_back('\n');
                    else if (esc == 't') out.push_back('\t');
                    else if (esc == 'r') out.push_back('\r');
                    else out.push_back(esc);
                } else {
                    out.push_back(c);
                }
            }
            return false;
        }

        bool ParseNumber(double& out) {
            const std::size_t start = pos;
            if (!AtEnd() && src[pos] == '-') ++pos;
            bool digits = false;
            while (!AtEnd() && std::isdigit(static_cast<unsigned char>(src[pos]))) {
                ++pos; digits = true;
            }
            if (!AtEnd() && src[pos] == '.') {
                ++pos;
                while (!AtEnd() && std::isdigit(static_cast<unsigned char>(src[pos]))) {
                    ++pos; digits = true;
                }
            }
            if (!digits) return false;
            try {
                out = std::stod(src.substr(start, pos - start));
            } catch (...) {
                return false;
            }
            return true;
        }

        bool ParseValue(Json& out) {
            SkipWs();
            if (AtEnd()) return false;
            const char c = src[pos];
            if (c == '{') {
                out.type = Type::Object;
                ++pos;
                SkipWs();
                if (!AtEnd() && src[pos] == '}') { ++pos; return true; }
                while (true) {
                    SkipWs();
                    std::string key;
                    if (!ParseString(key)) return false;
                    SkipWs();
                    if (AtEnd() || src[pos] != ':') return false;
                    ++pos;
                    Json val;
                    if (!ParseValue(val)) return false;
                    out.object[key] = std::move(val);
                    SkipWs();
                    if (AtEnd()) return false;
                    if (src[pos] == '}') { ++pos; return true; }
                    if (src[pos] != ',') return false;
                    ++pos;
                }
            }
            if (c == '[') {
                out.type = Type::Array;
                ++pos;
                SkipWs();
                if (!AtEnd() && src[pos] == ']') { ++pos; return true; }
                while (true) {
                    Json val;
                    if (!ParseValue(val)) return false;
                    out.array.push_back(std::move(val));
                    SkipWs();
                    if (AtEnd()) return false;
                    if (src[pos] == ']') { ++pos; return true; }
                    if (src[pos] != ',') return false;
                    ++pos;
                }
            }
            if (c == '"') {
                out.type = Type::String;
                return ParseString(out.text);
            }
            if (c == 't' && Literal("true")) {
                out.type = Type::Bool; out.boolean = true; return true;
            }
            if (c == 'f' && Literal("false")) {
                out.type = Type::Bool; out.boolean = false; return true;
            }
            if (c == 'n' && Literal("null")) {
                out.type = Type::Null; return true;
            }
            out.type = Type::Number;
            return ParseNumber(out.number);
        }
    };
};

} // namespace tl
