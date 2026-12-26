#include "test.h"

#include "rtweekend.h"
#include "json.h"

#include <stdexcept>

// true if parsing the text throws
static bool throws(const std::string& text) {
    try {
        parse_json(text);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

TEST(json_scalars) {
    CHECK(parse_json("null").is_null());
    CHECK(parse_json("true").as_bool() == true);
    CHECK(parse_json("false").as_bool() == false);
    CHECK_NEAR(parse_json("42").as_number(), 42, 1e-12);
    CHECK_NEAR(parse_json("-0.5").as_number(), -0.5, 1e-12);
    CHECK(parse_json("\"hi\"").as_string() == "hi");
}

TEST(json_numbers_exponents) {
    CHECK_NEAR(parse_json("1e3").as_number(), 1000, 1e-9);
    CHECK_NEAR(parse_json("2.5E-2").as_number(), 0.025, 1e-12);
    CHECK_NEAR(parse_json("-1.5e+2").as_number(), -150, 1e-9);
    CHECK_NEAR(parse_json("0").as_number(), 0, 1e-12);
}

TEST(json_whitespace) {
    json v = parse_json(" \n\t{ \"a\" :\r\n [ 1 ,\t2 ] } \n");
    CHECK(v.at("a").size() == 2);
    CHECK_NEAR(v.at("a")[1].as_number(), 2, 1e-12);
}

TEST(json_nesting) {
    json v = parse_json("{\"cam\": {\"pos\": [1, 2, 3], \"on\": true}, \"list\": [[1], [2, 3], []], \"e\": {}}");
    CHECK(v.is_object());
    CHECK(v.at("cam").at("on").as_bool());
    vec3 p = v.at("cam").at("pos").as_vec3();
    CHECK_NEAR(p.x(), 1, 1e-12);
    CHECK_NEAR(p.z(), 3, 1e-12);
    CHECK(v.at("list").size() == 3);
    CHECK_NEAR(v.at("list")[1][1].as_number(), 3, 1e-12);
    CHECK(v.at("list")[2].size() == 0);
    CHECK(v.at("e").size() == 0);
}

TEST(json_object_access) {
    json v = parse_json("{\"b\": 1, \"a\": 2}");
    CHECK(v.contains("a"));
    CHECK(!v.contains("c"));
    CHECK(v.find("c") == nullptr);
    // keys stay in file order
    CHECK(v.members[0].first == "b");
    CHECK(v.members[1].first == "a");
}

TEST(json_string_escapes) {
    CHECK(parse_json("\"a\\\"b\"").as_string() == "a\"b");
    CHECK(parse_json("\"a\\\\b\"").as_string() == "a\\b");
    CHECK(parse_json("\"a\\/b\"").as_string() == "a/b");
    CHECK(parse_json("\"a\\nb\\tc\"").as_string() == "a\nb\tc");
    CHECK(parse_json("\"\\u0041\\u007a\"").as_string() == "Az");
    CHECK(parse_json("\"\\u00e9\"").as_string() == "\xc3\xa9");   // utf-8 for e acute
}

TEST(json_accessor_errors) {
    json v = parse_json("{\"a\": 1}");
    bool threw = false;
    try { v.at("zzz"); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { v.at("a").as_string(); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { parse_json("[1, 2]").as_vec3(); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
}

TEST(json_malformed_throws) {
    CHECK(throws("[1 2]"));                // missing comma
    CHECK(throws("{\"a\": 1 \"b\": 2}"));  // missing comma in object
    CHECK(throws("\"abc"));                // unterminated string
    CHECK(throws("[1, 2"));                // unterminated array
    CHECK(throws("{\"a\": 1"));            // unterminated object
    CHECK(throws("1 2"));                  // trailing garbage
    CHECK(throws("{} x"));
    CHECK(throws(""));
    CHECK(throws("{\"a\" 1}"));            // missing colon
    CHECK(throws("{a: 1}"));               // unquoted key
    CHECK(throws("tru"));
    CHECK(throws("-"));
    CHECK(throws("1."));
    CHECK(throws("1e"));
    CHECK(throws("\"\\q\""));              // bad escape
    CHECK(throws("\"\\u12g4\""));          // bad hex
}

TEST(json_error_has_line_and_column) {
    std::string msg;
    try {
        parse_json("{\n  \"a\": 1,\n  \"b\": ?\n}");
    } catch (const std::runtime_error& e) {
        msg = e.what();
    }
    CHECK(msg.find("line 3") != std::string::npos);
    CHECK(msg.find("column 8") != std::string::npos);
}

TEST(json_missing_file_throws) {
    bool threw = false;
    try { load_json_file("/no/such/file.json"); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
}
