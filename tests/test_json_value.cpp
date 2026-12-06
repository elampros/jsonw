// Automated tests for jsonw.
//
// Two kinds of checks live here:
//   * ordinary checks  - the behaviour the library promises. Must always pass.
//   * TT_KNOWN_* checks - bugs that are known and not fixed yet. They print
//     KNOWN while they fail, and FIXED (breaking the build) once they pass.

#include "jsonw/json_value.hpp"
#include "tinytest.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using jsonw::JsonError;
using jsonw::JsonValue;

// ===========================================================================
//  behaviour we rely on
// ===========================================================================

static void testReadingObjects() {
    TT_SECTION("reading objects");

    JsonValue root = JsonValue::parseFromText(
        "{ \"device\": { \"name\": \"thermostat-1\", \"port\": 161 } }");

    TT_EQ("nested string is read", std::string("thermostat-1"),
          root.getObject("device").getString("name"));
    TT_EQ("nested int is read", 161, root.getObject("device").getInt("port"));
    TT_EQ("toText round-trips",
          std::string("{ \"device\": { \"name\": \"thermostat-1\", \"port\": 161 } }"),
          root.toText());

    JsonValue device = root.getObject("device");
    TT_TRUE("hasKey finds an existing key", device.hasKey("name"));
    TT_TRUE("hasKey rejects a missing key", !device.hasKey("location"));

    TT_THROWS("getString on an int throws",
              "key 'port' is an integer, but a string was expected",
              device.getString("port"));
    TT_THROWS("getInt on a missing key throws", "does not exist",
              device.getInt("location"));
    TT_THROWS("getObject on an array throws",
              "key 'a' is an array, but an object was expected",
              JsonValue::parseFromText("{\"a\":[1]}").getObject("a"));
}

static void testDefaults() {
    TT_SECTION("...OrDefault");

    JsonValue root = JsonValue::parseFromText(
        "{ \"name\": \"x\", \"port\": 161, \"ratio\": 2.5, \"on\": true,"
        "  \"nothing\": null }");

    TT_EQ("default used for a missing int", 30, root.getIntOrDefault("timeout", 30));
    TT_EQ("default used for a missing string", std::string("unknown"),
          root.getStringOrDefault("location", "unknown"));
    TT_EQ("default used for a missing bool", false,
          root.getBoolOrDefault("flag", false));
    TT_EQ("default used for a missing double", 0.5,
          root.getDoubleOrDefault("fraction", 0.5));
    TT_EQ("default used for a missing int64", static_cast<std::int64_t>(7),
          root.getInt64OrDefault("missing", 7));
    TT_EQ("default used for a missing uint32", static_cast<std::uint32_t>(80),
          root.getUnsignedInt32OrDefault("missing", 80));

    TT_EQ("present value wins over the default", 161, root.getIntOrDefault("port", 30));
    TT_EQ("present string wins over the default", std::string("x"),
          root.getStringOrDefault("name", "unknown"));

    TT_THROWS("a present key of the wrong type still throws",
              "is a string, but an integer was expected",
              root.getIntOrDefault("name", 30));
    TT_THROWS("a present null still throws",
              "key 'nothing' is null, but an integer was expected",
              root.getIntOrDefault("nothing", 30));
}

static void testNullAndTypes() {
    TT_SECTION("null, booleans, doubles");

    JsonValue root = JsonValue::parseFromText(
        "{ \"enabled\": true, \"temperature\": 21.5, \"count\": 3,"
        "  \"location\": null }");

    TT_EQ("bool is read", true, root.getBool("enabled"));
    TT_EQ("double is read", 21.5, root.getDouble("temperature"));
    TT_EQ("an int is accepted as a double", 3.0, root.getDouble("count"));
    TT_TRUE("a null key exists", root.hasKey("location"));
    TT_TRUE("isNull is true for null", root.isNull("location"));
    TT_TRUE("isNull is false for a real value", !root.isNull("enabled"));

    TT_THROWS("getString on null throws",
              "key 'location' is null, but a string was expected",
              root.getString("location"));
    TT_THROWS("getBool on a number throws",
              "key 'count' is an integer, but a boolean was expected",
              root.getBool("count"));
    TT_THROWS("getDouble on a string names the number it wanted",
              "key 'where' is a string, but a number was expected",
              JsonValue::parseFromText("{\"where\":\"here\"}").getDouble("where"));
}

static void testAskingForTheType() {
    TT_SECTION("asking for the type");

    JsonValue root = JsonValue::parseFromText(
        "{ \"name\": \"x\", \"port\": 161, \"ratio\": 2.5, \"on\": true,"
        "  \"nothing\": null, \"device\": { }, \"tags\": [ \"a\", 1, null ] }");

    TT_TRUE("an object knows it is an object",
            root.valueType() == jsonw::ValueType::Object);
    TT_TRUE("an array knows it is an array",
            root.getArray("tags").valueType() == jsonw::ValueType::Array);

    TT_TRUE("a string key", root.valueTypeOf("name") == jsonw::ValueType::String);
    TT_TRUE("an int key", root.valueTypeOf("port") == jsonw::ValueType::Int);
    TT_TRUE("a double key", root.valueTypeOf("ratio") == jsonw::ValueType::Double);
    TT_TRUE("a boolean key", root.valueTypeOf("on") == jsonw::ValueType::Boolean);
    TT_TRUE("a null key", root.valueTypeOf("nothing") == jsonw::ValueType::Null);
    TT_TRUE("an object key", root.valueTypeOf("device") == jsonw::ValueType::Object);
    TT_TRUE("an array key", root.valueTypeOf("tags") == jsonw::ValueType::Array);

    JsonValue tags = root.getArray("tags");
    TT_TRUE("a string element", tags.valueTypeAt(0) == jsonw::ValueType::String);
    TT_TRUE("an int element", tags.valueTypeAt(1) == jsonw::ValueType::Int);
    TT_TRUE("a null element", tags.valueTypeAt(2) == jsonw::ValueType::Null);

    TT_THROWS("the type of a missing key throws", "does not exist",
              root.valueTypeOf("location"));
    TT_THROWS("the type of an element past the end throws", "out of range",
              tags.valueTypeAt(3));
    TT_THROWS("valueTypeOf needs an object", "not a JSON object",
              tags.valueTypeOf("name"));
    TT_THROWS("valueTypeAt needs an array", "not a JSON array",
              root.valueTypeAt(0));

    TT_EQ("a type is described for a message", std::string("an integer"),
          jsonw::describeValueType(jsonw::ValueType::Int));
    TT_EQ("null is described without an article", std::string("null"),
          jsonw::describeValueType(jsonw::ValueType::Null));

    TT_THROWS("the type of this value is named too", "value is an array",
              tags.getString("name"));
}

static void testWritingObjects() {
    TT_SECTION("writing objects");

    JsonValue device = JsonValue::createEmptyObject();
    device.setString("name", "thermostat-2");
    device.setInt("port", 162);
    TT_EQ("object is built", std::string("{ \"name\": \"thermostat-2\", \"port\": 162 }"),
          device.toText());

    device.setInt("port", 999);
    TT_EQ("setting an existing key replaces it",
          std::string("{ \"name\": \"thermostat-2\", \"port\": 999 }"), device.toText());

    JsonValue root = JsonValue::createEmptyObject();
    root.setObject("device", device);
    TT_EQ("nested object is inserted",
          std::string("{ \"device\": { \"name\": \"thermostat-2\", \"port\": 999 } }"),
          root.toText());

    // Documented design decision: copies share one underlying node.
    device.setInt("port", 1);
    TT_EQ("copies share data (reference semantics, by design)",
          std::string("{ \"device\": { \"name\": \"thermostat-2\", \"port\": 1 } }"),
          root.toText());

    JsonValue mixed = JsonValue::createEmptyObject();
    mixed.setBool("enabled", false);
    mixed.setDouble("temperature", 19.25);
    mixed.setNull("location");
    TT_EQ("bool, double and null are written",
          std::string("{ \"enabled\": false, \"temperature\": 19.25, \"location\": null }"),
          mixed.toText());

    TT_THROWS("setObject rejects an array", "not an object",
              root.setObject("bad", JsonValue::createEmptyArray()));
    TT_THROWS("setArray rejects an object", "not an array",
              root.setArray("bad", JsonValue::createEmptyObject()));
    TT_THROWS("a key cannot be used on an array", "not a JSON object",
              JsonValue::createEmptyArray().setInt("k", 1));
}

static void testKeysOfAnObject() {
    TT_SECTION("the keys of an object");

    JsonValue root = JsonValue::parseFromText(
        "{ \"name\": \"x\", \"port\": 161, \"nothing\": null,"
        "  \"device\": { \"inner\": 1 } }");

    std::vector<std::string> keys = root.keys();
    TT_EQ("keyCount counts the keys", static_cast<size_t>(4), root.keyCount());
    TT_EQ("keys returns one entry per key", static_cast<size_t>(4), keys.size());
    TT_EQ("keys are in document order, 0", std::string("name"), keys[0]);
    TT_EQ("keys are in document order, 1", std::string("port"), keys[1]);
    TT_EQ("a null value is still a key", std::string("nothing"), keys[2]);
    TT_EQ("keys are in document order, 3", std::string("device"), keys[3]);

    TT_EQ("only this object's keys are listed, not the nested ones",
          static_cast<size_t>(1), root.getObject("device").keyCount());

    // Every key that comes out can be read back.
    for (size_t index = 0; index < keys.size(); ++index) {
        TT_TRUE("a listed key exists: " + keys[index], root.hasKey(keys[index]));
    }

    JsonValue empty = JsonValue::createEmptyObject();
    TT_EQ("an empty object has no keys", static_cast<size_t>(0), empty.keyCount());
    TT_TRUE("keys of an empty object is empty", empty.keys().empty());

    JsonValue built = JsonValue::createEmptyObject();
    built.setString("second", "b");
    built.setInt("first", 1);
    built.setString("second", "c");  // replacing a key keeps its position
    TT_EQ("a replaced key is not listed twice", static_cast<size_t>(2),
          built.keyCount());
    TT_EQ("insertion order is kept", std::string("second"), built.keys()[0]);

    TT_THROWS("keys needs an object", "not a JSON object",
              JsonValue::createEmptyArray().keys());
    TT_THROWS("keyCount needs an object", "not a JSON object",
              JsonValue::parseFromText("{\"a\":[1]}").getArray("a").keyCount());

    // What the keys are for: walking a section whose keys are not known in
    // advance, with the type asked for rather than guessed.
    JsonValue thresholds = JsonValue::parseFromText(
        "{ \"cpu\": 80, \"ram\": 90, \"label\": \"high\" }");
    int sumOfNumbers = 0;
    std::vector<std::string> thresholdKeys = thresholds.keys();
    for (size_t index = 0; index < thresholdKeys.size(); ++index) {
        if (thresholds.valueTypeOf(thresholdKeys[index]) == jsonw::ValueType::Int) {
            sumOfNumbers += thresholds.getInt(thresholdKeys[index]);
        }
    }
    TT_EQ("a section with unknown keys can be walked", 170, sumOfNumbers);
}

static void testArrays() {
    TT_SECTION("arrays");

    JsonValue root = JsonValue::parseFromText(
        "{ \"tags\": [\"indoor\", \"heating\"],"
        "  \"devices\": [ { \"name\": \"thermostat-1\", \"port\": 161 } ] }");

    JsonValue tags = root.getArray("tags");
    TT_EQ("arraySize counts elements", static_cast<size_t>(2), tags.arraySize());
    TT_EQ("string element 0", std::string("indoor"), tags.getStringAt(0));
    TT_EQ("string element 1", std::string("heating"), tags.getStringAt(1));

    JsonValue devices = root.getArray("devices");
    TT_EQ("object element is read", std::string("thermostat-1"),
          devices.getObjectAt(0).getString("name"));

    TT_THROWS("index past the end throws", "out of range", devices.getObjectAt(5));
    TT_THROWS("wrong element type throws",
              "array element 0 is an object, but a string was expected",
              devices.getStringAt(0));
    TT_THROWS("arraySize on an object throws", "not a JSON array",
              JsonValue::createEmptyObject().arraySize());

    JsonValue built = JsonValue::createEmptyArray();
    built.appendString("indoor");
    built.appendInt(42);
    built.appendBool(true);
    built.appendDouble(2.5);
    built.appendNull();
    built.appendInt64(-1);
    built.appendUnsignedInt32(7);
    TT_EQ("array is built with mixed types",
          std::string("[ \"indoor\", 42, true, 2.5, null, -1, 7 ]"), built.toText());
    TT_EQ("bool element reads back", true, built.getBoolAt(2));
    TT_EQ("double element reads back", 2.5, built.getDoubleAt(3));
    TT_TRUE("null element is detected", built.isNullAt(4));
    TT_EQ("int64 element reads back", static_cast<std::int64_t>(-1),
          built.getInt64At(5));
    TT_EQ("uint32 element reads back", static_cast<std::uint32_t>(7),
          built.getUnsignedInt32At(6));

    JsonValue holder = JsonValue::createEmptyArray();
    holder.appendObject(JsonValue::createEmptyObject());
    TT_EQ("object is appended", std::string("[ { } ]"), holder.toText());
    TT_THROWS("appendObject rejects an array", "not an object",
              holder.appendObject(JsonValue::createEmptyArray()));
    TT_THROWS("append on an object throws", "not a JSON array",
              JsonValue::createEmptyObject().appendInt(1));
}

static void testIntegerRanges() {
    TT_SECTION("integer ranges");

    JsonValue root = JsonValue::parseFromText(
        "{ \"small\": 161, \"negative\": -5, \"big\": 5000000000 }");

    TT_EQ("uint32 in range is read", static_cast<std::uint32_t>(161),
          root.getUnsignedInt32("small"));
    TT_EQ("int64 is read", static_cast<std::int64_t>(5000000000LL),
          root.getInt64("big"));

    TT_THROWS("too big for int throws", "does not fit into an int",
              root.getInt("big"));
    TT_THROWS("negative is not unsigned", "unsigned 32-bit",
              root.getUnsignedInt32("negative"));
    TT_THROWS("too big for uint32 throws", "unsigned 32-bit",
              root.getUnsignedInt32("big"));

    JsonValue built = JsonValue::createEmptyObject();
    built.setInt64("big", 5000000000LL);
    built.setUnsignedInt32("port", 4294967295u);
    TT_EQ("int64 and uint32 are written",
          std::string("{ \"big\": 5000000000, \"port\": 4294967295 }"), built.toText());

    // Documented limit, not a bug we can fix: json-c stores integers as int64_t
    // only (0.11 has no unsigned type at all). A JSON number above INT64_MAX is
    // already saturated by json-c before the wrapper can see it, and json-c
    // reports success, so there is nothing left to detect. Use the string-based
    // accessors for values above INT64_MAX. This check pins the behaviour down so
    // that a future json-c change does not slip past us unnoticed.
    JsonValue huge = JsonValue::parseFromText("{ \"n\": 99999999999999999999 }");
    TT_EQ("above INT64_MAX saturates (documented json-c limit)",
          static_cast<std::int64_t>(9223372036854775807LL), huge.getInt64("n"));
}

static void testParsingErrors() {
    TT_SECTION("parsing errors");

    TT_THROWS("truncated JSON throws", "cannot parse JSON",
              JsonValue::parseFromText("{ \"name\": "));
    TT_THROWS("empty text throws", "cannot parse JSON",
              JsonValue::parseFromText(""));
    TT_THROWS("a missing file throws", "cannot open file for reading",
              JsonValue::parseFromFile("/tmp/jsonw_does_not_exist_12345.json"));

    TT_NO_THROW("a bare scalar is valid JSON", JsonValue::parseFromText("161"));
}

static void testFiles() {
    TT_SECTION("files");

    const std::string path = "/tmp/jsonw_test_roundtrip.json";

    JsonValue original = JsonValue::createEmptyObject();
    original.setString("site", "athens-office");
    JsonValue devices = JsonValue::createEmptyArray();
    JsonValue first = JsonValue::createEmptyObject();
    first.setString("name", "thermostat-1");
    first.setInt("port", 161);
    devices.appendObject(first);
    original.setArray("devices", devices);
    TT_NO_THROW("writeToFile succeeds", original.writeToFile(path));

    JsonValue loaded = JsonValue::parseFromFile(path);
    TT_EQ("file round-trips the string", std::string("athens-office"),
          loaded.getString("site"));
    TT_EQ("file round-trips the nested int", 161,
          loaded.getArray("devices").getObjectAt(0).getInt("port"));

    TT_THROWS("an unwritable path throws", "cannot open file for writing",
              original.writeToFile("/jsonw_no_permission_here/out.json"));

    std::remove(path.c_str());
}

// ===========================================================================
//  known issues - these fail today and are the target of the next step
// ===========================================================================

static void testKnownIssues() {
    TT_SECTION("known issues (expected to fail until fixed)");

    // BUG-1  inserting a value into itself is silently dropped (and leaks a
    //        reference). json-c 0.11 cannot even report it: object_add returns
    //        void there, so the wrapper has to check before calling.
    {
        JsonValue root = JsonValue::createEmptyObject();
        root.setString("name", "loop");
        TT_KNOWN_THROWS("BUG-1", "inserting a value into itself throws", "cycle",
                        root.setObject("self", root));
    }

    // BUG-2  an indirect cycle crashes the serialiser with a stack overflow.
    {
        TT_KNOWN_TRUE("BUG-2", "an indirect cycle does not crash toText()",
                      ::tinytest::survivesInChildProcess([]() {
                          JsonValue arr = JsonValue::createEmptyArray();
                          JsonValue holder = JsonValue::createEmptyObject();
                          holder.setArray("items", arr);
                          arr.appendObject(holder);
                          arr.toText();
                      }));
    }

    // BUG-3  strings are cut at the first NUL, both on the way in and on the way
    //        out, because c_str() and json_object_get_string() are used.
    //        json_object_get_string_len() exists in 0.11, so this is fixable.
    {
        std::string withNul("ab", 2);
        withNul.push_back('\0');
        withNul += "cd";
        JsonValue root = JsonValue::createEmptyObject();
        root.setString("s", withNul);
        TT_KNOWN_EQ("BUG-3", "a string with an embedded NUL survives writing",
                    static_cast<size_t>(5), root.getString("s").size());

        JsonValue parsed = JsonValue::parseFromText("{ \"s\": \"ab\\u0000cd\" }");
        TT_KNOWN_EQ("BUG-3", "a string with an embedded NUL survives reading",
                    static_cast<size_t>(4), parsed.getString("s").size());
    }

    // BUG-4  NaN and infinity are written out as NaN / Infinity / nan / inf,
    //        none of which is valid JSON. Agreed fix: setDouble throws.
    {
        JsonValue root = JsonValue::createEmptyObject();
        TT_KNOWN_THROWS("BUG-4", "setDouble rejects NaN", "finite",
                        root.setDouble("x", std::numeric_limits<double>::quiet_NaN()));
        TT_KNOWN_THROWS("BUG-4", "setDouble rejects infinity", "finite",
                        root.setDouble("y", std::numeric_limits<double>::infinity()));
    }

    // BUG-5  anything after the end of the JSON document is ignored instead of
    //        being reported, so typos and concatenated documents pass silently.
    {
        TT_KNOWN_THROWS("BUG-5", "trailing garbage is rejected", "cannot parse JSON",
                        JsonValue::parseFromText("{\"a\":1} THIS IS NOT JSON"));
        TT_KNOWN_THROWS("BUG-5", "a second document is rejected", "cannot parse JSON",
                        JsonValue::parseFromText("{\"a\":1}{\"b\":2}"));
    }

    // BUG-7  doubles lose precision on json-c 0.11, whose serialiser is
    //        snprintf("%f"): 1e-10 becomes 0.000000. This check passes on json-c
    //        0.14+ already; the agreed fix (a custom serialiser) makes it pass on
    //        0.11 too. The API-compatibility script covers the 0.11 side.
    {
        JsonValue root = JsonValue::createEmptyObject();
        root.setDouble("tiny", 1e-10);
        JsonValue reloaded = JsonValue::parseFromText(root.toText());
        TT_EQ("a small double survives a round-trip", 1e-10, reloaded.getDouble("tiny"));
    }
}

int main() {
    std::cout << "jsonw test suite" << std::endl;
    std::cout << "json-c version at compile time: " << JSON_C_VERSION << std::endl;

    testReadingObjects();
    testDefaults();
    testNullAndTypes();
    testAskingForTheType();
    testWritingObjects();
    testKeysOfAnObject();
    testArrays();
    testIntegerRanges();
    testParsingErrors();
    testFiles();
    testKnownIssues();

    return TT_SUMMARY();
}
