#ifndef JSON_H
#define JSON_H

#include "vec3.h"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// a small json value and recursive-descent parser, so scene files need no library.
// objects keep their keys in file order, which keeps scene building deterministic
class json {
public:
    enum class kind { null, boolean, number, string, array, object };

    kind type = kind::null;
    bool b = false;
    double num = 0;
    std::string str;
    std::vector<json> items;                           // array elements
    std::vector<std::pair<std::string, json>> members; // object entries

    bool is_null() const { return type == kind::null; }
    bool is_number() const { return type == kind::number; }
    bool is_string() const { return type == kind::string; }
    bool is_array() const { return type == kind::array; }
    bool is_object() const { return type == kind::object; }

    double as_number() const { expect(kind::number, "a number"); return num; }
    bool as_bool() const { expect(kind::boolean, "a bool"); return b; }
    const std::string& as_string() const { expect(kind::string, "a string"); return str; }

    size_t size() const {
        if (type == kind::array) return items.size();
        if (type == kind::object) return members.size();
        throw std::runtime_error("json: size of a value that is not an array or object");
    }

    const json& operator[](size_t i) const {
        expect(kind::array, "an array");
        if (i >= items.size()) throw std::runtime_error("json: index " + std::to_string(i) + " out of range");
        return items[i];
    }

    // pointer to the member, or nullptr if the key is missing
    const json* find(const std::string& key) const {
        expect(kind::object, "an object");
        for (const auto& m : members)
            if (m.first == key) return &m.second;
        return nullptr;
    }

    bool contains(const std::string& key) const { return find(key) != nullptr; }

    const json& at(const std::string& key) const {
        const json* v = find(key);
        if (!v) throw std::runtime_error("json: missing key \"" + key + "\"");
        return *v;
    }

    // reads [x, y, z] as a vec3
    vec3 as_vec3() const {
        expect(kind::array, "an array");
        if (items.size() != 3) throw std::runtime_error("json: expected 3 numbers, got " + std::to_string(items.size()));
        return vec3(items[0].as_number(), items[1].as_number(), items[2].as_number());
    }

private:
    void expect(kind k, const char* what) const {
        if (type != k) throw std::runtime_error(std::string("json: expected ") + what);
    }
};

class json_parser {
public:
    json_parser(const std::string& text) : s_(text) {}

    json parse() {
        json v = value();
        skip_space();
        if (pos_ < s_.size()) fail("unexpected text after the value");
        return v;
    }

private:
    const std::string& s_;
    size_t pos_ = 0;

    // reports line and column, counted from 1
    [[noreturn]] void fail(const std::string& msg) const {
        int line = 1, col = 1;
        for (size_t i = 0; i < pos_ && i < s_.size(); i++) {
            if (s_[i] == '\n') { line++; col = 1; }
            else col++;
        }
        throw std::runtime_error("json: " + msg + " at line " + std::to_string(line) +
                                 ", column " + std::to_string(col));
    }

    void skip_space() {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\n' || s_[pos_] == '\r'))
            pos_++;
    }

    char peek() const { return pos_ < s_.size() ? s_[pos_] : '\0'; }

    void expect_char(char c) {
        if (peek() != c) fail(std::string("expected '") + c + "'");
        pos_++;
    }

    bool match_word(const char* word) {
        std::string w(word);
        if (s_.compare(pos_, w.size(), w) != 0) return false;
        pos_ += w.size();
        return true;
    }

    json value() {
        skip_space();
        if (pos_ >= s_.size()) fail("unexpected end of input");
        char c = s_[pos_];
        json v;
        if (c == '{') return object();
        if (c == '[') return array();
        if (c == '"') { v.type = json::kind::string; v.str = string(); return v; }
        if (c == '-' || (c >= '0' && c <= '9')) { v.type = json::kind::number; v.num = number(); return v; }
        if (match_word("true")) { v.type = json::kind::boolean; v.b = true; return v; }
        if (match_word("false")) { v.type = json::kind::boolean; return v; }
        if (match_word("null")) return v;
        fail("unexpected character");
    }

    json object() {
        json v;
        v.type = json::kind::object;
        expect_char('{');
        skip_space();
        if (peek() == '}') { pos_++; return v; }
        while (true) {
            skip_space();
            if (peek() != '"') fail("expected a string key");
            std::string key = string();
            skip_space();
            expect_char(':');
            v.members.emplace_back(key, value());
            skip_space();
            if (peek() == ',') { pos_++; continue; }
            if (peek() == '}') { pos_++; return v; }
            fail("expected ',' or '}'");
        }
    }

    json array() {
        json v;
        v.type = json::kind::array;
        expect_char('[');
        skip_space();
        if (peek() == ']') { pos_++; return v; }
        while (true) {
            v.items.push_back(value());
            skip_space();
            if (peek() == ',') { pos_++; continue; }
            if (peek() == ']') { pos_++; return v; }
            fail("expected ',' or ']'");
        }
    }

    // json numbers: -? digits (. digits)? ((e|E) (+|-)? digits)?
    double number() {
        size_t start = pos_;
        if (peek() == '-') pos_++;
        if (!is_digit(peek())) fail("expected a digit");
        while (is_digit(peek())) pos_++;
        if (peek() == '.') {
            pos_++;
            if (!is_digit(peek())) fail("expected a digit after '.'");
            while (is_digit(peek())) pos_++;
        }
        if (peek() == 'e' || peek() == 'E') {
            pos_++;
            if (peek() == '+' || peek() == '-') pos_++;
            if (!is_digit(peek())) fail("expected a digit in the exponent");
            while (is_digit(peek())) pos_++;
        }
        return std::strtod(s_.substr(start, pos_ - start).c_str(), nullptr);
    }

    static bool is_digit(char c) { return c >= '0' && c <= '9'; }

    std::string string() {
        expect_char('"');
        std::string out;
        while (true) {
            if (pos_ >= s_.size()) fail("unterminated string");
            char c = s_[pos_++];
            if (c == '"') return out;
            if (c == '\n') { pos_--; fail("newline inside a string"); }
            if (c != '\\') { out += c; continue; }

            if (pos_ >= s_.size()) fail("unterminated string");
            char e = s_[pos_++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': out += unicode_escape(); break;
                default: pos_--; fail("bad escape");
            }
        }
    }

    // \uXXXX, written out as utf-8. surrogate pairs are not combined, scene files are ascii in practice
    std::string unicode_escape() {
        if (pos_ + 4 > s_.size()) fail("short \\u escape");
        unsigned code = 0;
        for (int i = 0; i < 4; i++) {
            char h = s_[pos_++];
            code <<= 4;
            if (h >= '0' && h <= '9') code |= h - '0';
            else if (h >= 'a' && h <= 'f') code |= h - 'a' + 10;
            else if (h >= 'A' && h <= 'F') code |= h - 'A' + 10;
            else { pos_--; fail("bad hex digit in \\u escape"); }
        }
        std::string out;
        if (code < 0x80) {
            out += char(code);
        } else if (code < 0x800) {
            out += char(0xC0 | (code >> 6));
            out += char(0x80 | (code & 0x3F));
        } else {
            out += char(0xE0 | (code >> 12));
            out += char(0x80 | ((code >> 6) & 0x3F));
            out += char(0x80 | (code & 0x3F));
        }
        return out;
    }
};

inline json parse_json(const std::string& text) {
    return json_parser(text).parse();
}

inline json load_json_file(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("can't open " + path);
    std::stringstream buf;
    buf << file.rdbuf();
    return parse_json(buf.str());
}

#endif
