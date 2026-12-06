#include "jsonw/json_value.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

using jsonw::JsonError;
using jsonw::JsonValue;

void testReading() {
    const std::string text =
        "{ \"device\": { \"name\": \"thermostat-1\", \"port\": 161 } }";

    JsonValue root = JsonValue::parseFromText(text);

    std::string deviceName = root.getObject("device").getString("name");
    std::cout << "device name: " << deviceName << std::endl;
    std::cout << "whole text:  " << root.toText() << std::endl;

    try {
        root.getObject("device").getString("port");  // port is a number
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    JsonValue device = root.getObject("device");
    std::cout << "port: " << device.getInt("port") << std::endl;
    std::cout << "has 'name': " << device.hasKey("name") << std::endl;
    std::cout << "has 'location': " << device.hasKey("location") << std::endl;
    std::cout << "timeout (default 30): "
              << device.getIntOrDefault("timeout", 30) << std::endl;
    std::cout << "location (default 'unknown'): "
              << device.getStringOrDefault("location", "unknown") << std::endl;

    try {
        device.getInt("location");  // key does not exist
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }
}

void testCreating() {
    JsonValue device = JsonValue::createEmptyObject();
    device.setString("name", "thermostat-2");
    device.setInt("port", 162);

    JsonValue root = JsonValue::createEmptyObject();
    root.setObject("device", device);
    std::cout << "created: " << root.toText() << std::endl;

    // 'device' and the one inside 'root' are the same JSON, not two copies:
    device.setInt("port", 999);
    std::cout << "after change: " << root.toText() << std::endl;

    // setting an existing key replaces it:
    device.setString("name", "thermostat-3");
    std::cout << "after replace: " << root.toText() << std::endl;
}

void testAskingForTheType() {
    JsonValue root = JsonValue::parseFromText(
        "{ \"name\": \"thermostat-1\", \"port\": 161, \"enabled\": true,"
        "  \"location\": null }");

    // What a value is, without having to guess and catch:
    std::cout << "this value is: "
              << jsonw::describeValueType(root.valueType()) << std::endl;
    std::cout << "'port' is: "
              << jsonw::describeValueType(root.valueTypeOf("port")) << std::endl;
    std::cout << "'location' is: "
              << jsonw::describeValueType(root.valueTypeOf("location")) << std::endl;

    if (root.valueTypeOf("port") == jsonw::ValueType::Int) {
        std::cout << "port: " << root.getInt("port") << std::endl;
    }

    // The type is also in the error message now:
    try {
        root.getString("port");
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }
}

void testKeysOfAnObject() {
    JsonValue root = JsonValue::parseFromText(
        "{ \"thresholds\": { \"cpu\": 80, \"ram\": 90, \"label\": \"high\" } }");

    JsonValue thresholds = root.getObject("thresholds");
    std::cout << "the section has " << thresholds.keyCount() << " keys"
              << std::endl;

    // The keys are not known in advance, so they are asked for, and the type of
    // each one is asked for too:
    std::vector<std::string> keys = thresholds.keys();
    for (size_t index = 0; index < keys.size(); ++index) {
        const std::string& key = keys[index];
        std::cout << "  " << key << " is "
                  << jsonw::describeValueType(thresholds.valueTypeOf(key));
        if (thresholds.valueTypeOf(key) == jsonw::ValueType::Int) {
            std::cout << " = " << thresholds.getInt(key);
        }
        std::cout << std::endl;
    }

    // The other way round: a key the program does not know about.
    std::vector<std::string> knownKeys;
    knownKeys.push_back("cpu");
    knownKeys.push_back("ram");
    for (size_t index = 0; index < keys.size(); ++index) {
        if (std::find(knownKeys.begin(), knownKeys.end(), keys[index]) ==
            knownKeys.end()) {
            std::cout << "unknown key in the file: " << keys[index] << std::endl;
        }
    }
}

void testReadingArrays() {
    const std::string text =
        "{ \"tags\": [\"indoor\", \"heating\"],"
        "  \"devices\": [ { \"name\": \"thermostat-1\", \"port\": 161 },"
        "                 { \"name\": \"thermostat-2\", \"port\": 162 } ] }";

    JsonValue root = JsonValue::parseFromText(text);

    JsonValue tags = root.getArray("tags");
    for (size_t index = 0; index < tags.arraySize(); ++index) {
        std::cout << "tag " << index << ": " << tags.getStringAt(index)
                  << std::endl;
    }

    JsonValue devices = root.getArray("devices");
    for (size_t index = 0; index < devices.arraySize(); ++index) {
        JsonValue device = devices.getObjectAt(index);
        std::cout << "device " << index << ": " << device.getString("name")
                  << " port " << device.getInt("port") << std::endl;
    }

    try {
        devices.getObjectAt(5);
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    try {
        root.getArray("devices").getStringAt(0);  // element 0 is an object
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    try {
        root.getObject("tags");  // tags is an array, not an object
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }
}

void testCreatingArrays() {
    JsonValue tags = JsonValue::createEmptyArray();
    tags.appendString("indoor");
    tags.appendString("heating");

    JsonValue firstDevice = JsonValue::createEmptyObject();
    firstDevice.setString("name", "thermostat-1");
    firstDevice.setInt("port", 161);

    JsonValue devices = JsonValue::createEmptyArray();
    devices.appendObject(firstDevice);
    devices.appendInt(42);  // arrays can hold mixed types

    JsonValue root = JsonValue::createEmptyObject();
    root.setArray("tags", tags);
    root.setArray("devices", devices);
    std::cout << "created: " << root.toText() << std::endl;

    try {
        root.setObject("tags", tags);  // tags is an array, not an object
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }
}

void testBooleansDoublesAndNull() {
    JsonValue root = JsonValue::parseFromText(
        "{ \"enabled\": true, \"temperature\": 21.5, \"count\": 3,"
        "  \"location\": null }");

    std::cout << "enabled: " << root.getBool("enabled") << std::endl;
    std::cout << "temperature: " << root.getDouble("temperature") << std::endl;
    std::cout << "count as double: " << root.getDouble("count") << std::endl;
    std::cout << "has 'location': " << root.hasKey("location") << std::endl;
    std::cout << "location is null: " << root.isNull("location") << std::endl;
    std::cout << "enabled is null: " << root.isNull("enabled") << std::endl;
    std::cout << "flag (default false): "
              << root.getBoolOrDefault("flag", false) << std::endl;
    std::cout << "ratio (default 0.5): "
              << root.getDoubleOrDefault("ratio", 0.5) << std::endl;

    try {
        root.getString("location");  // value is null, not a string
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    try {
        root.getBool("count");  // value is a number, not a boolean
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    JsonValue created = JsonValue::createEmptyObject();
    created.setBool("enabled", false);
    created.setDouble("temperature", 19.25);
    created.setNull("location");
    std::cout << "created: " << created.toText() << std::endl;

    JsonValue mixed = JsonValue::createEmptyArray();
    mixed.appendBool(true);
    mixed.appendDouble(2.5);
    mixed.appendNull();
    std::cout << "array: " << mixed.toText() << std::endl;
    std::cout << "element 0: " << mixed.getBoolAt(0) << std::endl;
    std::cout << "element 1: " << mixed.getDoubleAt(1) << std::endl;
    std::cout << "element 2 is null: " << mixed.isNullAt(2) << std::endl;
}

void testIntegerSizes() {
    JsonValue root = JsonValue::parseFromText(
        "{ \"small\": 161, \"negative\": -5, \"big\": 5000000000 }");

    std::cout << "small as unsigned 32: " << root.getUnsignedInt32("small")
              << std::endl;
    std::cout << "big as int64: " << root.getInt64("big") << std::endl;
    std::cout << "missing (default 7): " << root.getInt64OrDefault("missing", 7)
              << std::endl;
    std::cout << "missing (default 80): "
              << root.getUnsignedInt32OrDefault("missing", 80) << std::endl;

    try {
        root.getInt("big");  // 5000000000 does not fit into an int
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    try {
        root.getUnsignedInt32("negative");  // -5 is not unsigned
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    try {
        root.getUnsignedInt32("big");  // bigger than 4294967295
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    JsonValue created = JsonValue::createEmptyObject();
    created.setInt64("big", 5000000000LL);
    created.setUnsignedInt32("port", 4294967295u);
    std::cout << "created: " << created.toText() << std::endl;

    JsonValue numbers = JsonValue::createEmptyArray();
    numbers.appendInt64(-1);
    numbers.appendUnsignedInt32(7);
    std::cout << "array: " << numbers.toText() << std::endl;
    std::cout << "element 0: " << numbers.getInt64At(0) << std::endl;
    std::cout << "element 1: " << numbers.getUnsignedInt32At(1) << std::endl;
}

void testFiles() {
    const std::string inputPath = "/tmp/jsonw_demo_devices.json";
    const std::string outputPath = "/tmp/jsonw_demo_devices_modified.json";

    // 1) create a JSON and write it to a file
    JsonValue firstDevice = JsonValue::createEmptyObject();
    firstDevice.setString("name", "thermostat-1");
    firstDevice.setInt("port", 161);
    firstDevice.setBool("enabled", true);

    JsonValue devices = JsonValue::createEmptyArray();
    devices.appendObject(firstDevice);

    JsonValue original = JsonValue::createEmptyObject();
    original.setString("site", "athens-office");
    original.setArray("devices", devices);
    original.writeToFile(inputPath);

    // 2) read it back, change it, write it to another file
    JsonValue loaded = JsonValue::parseFromFile(inputPath);
    loaded.setString("site", "athens-lab");

    JsonValue loadedDevices = loaded.getArray("devices");
    JsonValue loadedFirstDevice = loadedDevices.getObjectAt(0);
    loadedFirstDevice.setBool("enabled", false);
    loadedFirstDevice.setInt("port", 170);

    JsonValue secondDevice = JsonValue::createEmptyObject();
    secondDevice.setString("name", "thermostat-2");
    secondDevice.setInt("port", 162);
    loadedDevices.appendObject(secondDevice);

    loaded.writeToFile(outputPath);
    std::cout << "written " << outputPath << ":" << std::endl;
    std::cout << loaded.toPrettyText() << std::endl;

    // 3) errors
    try {
        JsonValue::parseFromFile("/tmp/jsonw_demo_missing.json");
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }

    try {
        JsonValue::parseFromText("{ \"name\": ");  // text is cut in the middle
    } catch (const JsonError& error) {
        std::cout << "expected error: " << error.what() << std::endl;
    }
}

int main() {
    std::cout << "--- reading ---" << std::endl;
    testReading();
    std::cout << "--- creating ---" << std::endl;
    testCreating();
    std::cout << "--- asking for the type ---" << std::endl;
    testAskingForTheType();
    std::cout << "--- the keys of an object ---" << std::endl;
    testKeysOfAnObject();
    std::cout << "--- reading arrays ---" << std::endl;
    testReadingArrays();
    std::cout << "--- creating arrays ---" << std::endl;
    testCreatingArrays();
    std::cout << "--- booleans, doubles, null ---" << std::endl;
    testBooleansDoublesAndNull();
    std::cout << "--- integer sizes ---" << std::endl;
    testIntegerSizes();
    std::cout << "--- files ---" << std::endl;
    testFiles();
    return 0;
}
