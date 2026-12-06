// jsonw - a header-only C++11 wrapper around the json-c library.
//
// Target platform: json-c 0.11 on CentOS 7 (gcc 4.8.5, C++11).
// Also builds against modern json-c (tested with 0.17).
//
// Always compile with: -std=c++11 -Wall -Wextra -pedantic
//
// https://github.com/elampros/jsonw

#ifndef JSONW_JSON_VALUE_HPP
#define JSONW_JSON_VALUE_HPP

#include <json-c/json.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace jsonw {

class JsonError : public std::runtime_error {
public:
    explicit JsonError(const std::string& message)
        : std::runtime_error(message) {}
};

// The type of a JSON value. json-c stores every integer as a signed 64-bit
// number, so Int covers getInt, getInt64 and getUnsignedInt32 alike, and Double
// is the type of a number that was written with a fractional part or an exponent.
enum class ValueType {
    Null,
    Boolean,
    Int,
    Double,
    String,
    Object,
    Array
};

// A readable name for a type, with its article, meant to be put in a message:
// "a string", "an integer", "an object", and "null" for ValueType::Null.
inline std::string describeValueType(ValueType type) {
    switch (type) {
        case ValueType::Null:    return "null";
        case ValueType::Boolean: return "a boolean";
        case ValueType::Int:     return "an integer";
        case ValueType::Double:  return "a double";
        case ValueType::String:  return "a string";
        case ValueType::Object:  return "an object";
        case ValueType::Array:   return "an array";
    }
    return "a type unknown to jsonw";  // not reachable: every type is above
}

class JsonValue {
public:
    // ---------- creating ----------

    static JsonValue parseFromText(const std::string& text) {
        enum json_tokener_error parseError = json_tokener_success;
        json_object* parsedObject =
            json_tokener_parse_verbose(text.c_str(), &parseError);
        if (parsedObject == NULL) {
            throw JsonError(std::string("cannot parse JSON: ") +
                            json_tokener_error_desc(parseError));
        }
        return JsonValue(parsedObject);
    }

    static JsonValue parseFromFile(const std::string& filePath) {
        std::ifstream file(filePath.c_str());
        if (!file) {
            throw JsonError("cannot open file for reading: " + filePath);
        }
        std::ostringstream fileContent;
        fileContent << file.rdbuf();
        return parseFromText(fileContent.str());
    }

    static JsonValue createEmptyObject() {
        return JsonValue(json_object_new_object());
    }

    static JsonValue createEmptyArray() {
        return JsonValue(json_object_new_array());
    }

    // ---------- asking for the type ----------

    // The type of this value.
    ValueType valueType() const {
        return typeOfValue(object_.get());
    }

    // The type of the value stored under a key.
    // Throws JsonError if the key does not exist; use hasKey first, or isNull
    // to tell a JSON null apart.
    ValueType valueTypeOf(const std::string& key) const {
        return typeOfValue(findExistingChild(key));
    }

    // The type of an array element.
    // Throws JsonError if the index is out of range.
    ValueType valueTypeAt(size_t index) const {
        return typeOfValue(findExistingElement(index));
    }

    // ---------- reading a JSON object by key ----------

    JsonValue getObject(const std::string& key) const {
        return getChildAsNewValue(key, json_type_object);
    }

    JsonValue getArray(const std::string& key) const {
        return getChildAsNewValue(key, json_type_array);
    }

    std::string getString(const std::string& key) const {
        json_object* child = findChildOfType(key, json_type_string);
        return std::string(json_object_get_string(child));
    }

    // Throws JsonError if the number does not fit into an int.
    int getInt(const std::string& key) const {
        json_object* child = findChildOfType(key, json_type_int);
        return readIntInRange(describeKey(key), child);
    }

    std::int64_t getInt64(const std::string& key) const {
        json_object* child = findChildOfType(key, json_type_int);
        return json_object_get_int64(child);
    }

    // Throws JsonError if the number is negative or bigger than 4294967295.
    std::uint32_t getUnsignedInt32(const std::string& key) const {
        json_object* child = findChildOfType(key, json_type_int);
        return readUnsignedInt32InRange(describeKey(key), child);
    }

    bool getBool(const std::string& key) const {
        json_object* child = findChildOfType(key, json_type_boolean);
        return json_object_get_boolean(child) != 0;
    }

    // Accepts both 21.5 and 3 (an integer is also a valid JSON number).
    double getDouble(const std::string& key) const {
        json_object* child = findExistingChild(key);
        requireIsNumber(describeKey(key), child);
        return json_object_get_double(child);
    }

    // True when the key exists, even if its value is null.
    bool hasKey(const std::string& key) const {
        json_object* child = NULL;
        return tryFindChild(key, &child);
    }

    // True when the key exists and its value is null.
    bool isNull(const std::string& key) const {
        return findExistingChild(key) == NULL;
    }

    // The ...OrDefault functions return the default only when the key is missing.
    // A key with a null value or with a different type throws JsonError.

    std::string getStringOrDefault(const std::string& key,
                                   const std::string& valueIfKeyIsMissing) const {
        json_object* child = NULL;
        if (!tryFindChild(key, &child)) {
            return valueIfKeyIsMissing;
        }
        requireType(describeKey(key), child, json_type_string);
        return std::string(json_object_get_string(child));
    }

    int getIntOrDefault(const std::string& key, int valueIfKeyIsMissing) const {
        json_object* child = NULL;
        if (!tryFindChild(key, &child)) {
            return valueIfKeyIsMissing;
        }
        requireType(describeKey(key), child, json_type_int);
        return readIntInRange(describeKey(key), child);
    }

    std::int64_t getInt64OrDefault(const std::string& key,
                                   std::int64_t valueIfKeyIsMissing) const {
        json_object* child = NULL;
        if (!tryFindChild(key, &child)) {
            return valueIfKeyIsMissing;
        }
        requireType(describeKey(key), child, json_type_int);
        return json_object_get_int64(child);
    }

    std::uint32_t getUnsignedInt32OrDefault(
        const std::string& key, std::uint32_t valueIfKeyIsMissing) const {
        json_object* child = NULL;
        if (!tryFindChild(key, &child)) {
            return valueIfKeyIsMissing;
        }
        requireType(describeKey(key), child, json_type_int);
        return readUnsignedInt32InRange(describeKey(key), child);
    }

    bool getBoolOrDefault(const std::string& key, bool valueIfKeyIsMissing) const {
        json_object* child = NULL;
        if (!tryFindChild(key, &child)) {
            return valueIfKeyIsMissing;
        }
        requireType(describeKey(key), child, json_type_boolean);
        return json_object_get_boolean(child) != 0;
    }

    double getDoubleOrDefault(const std::string& key,
                              double valueIfKeyIsMissing) const {
        json_object* child = NULL;
        if (!tryFindChild(key, &child)) {
            return valueIfKeyIsMissing;
        }
        requireIsNumber(describeKey(key), child);
        return json_object_get_double(child);
    }

    // ---------- writing a JSON object by key ----------
    // The set... functions add the key, or replace it if it already exists.

    void setString(const std::string& key, const std::string& value) {
        requireThisIsObject(key);
        json_object_object_add(object_.get(), key.c_str(),
                               json_object_new_string(value.c_str()));
    }

    void setInt(const std::string& key, int value) {
        requireThisIsObject(key);
        json_object_object_add(object_.get(), key.c_str(),
                               json_object_new_int(value));
    }

    void setInt64(const std::string& key, std::int64_t value) {
        requireThisIsObject(key);
        json_object_object_add(object_.get(), key.c_str(),
                               json_object_new_int64(value));
    }

    void setUnsignedInt32(const std::string& key, std::uint32_t value) {
        requireThisIsObject(key);
        json_object_object_add(object_.get(), key.c_str(),
                               json_object_new_int64(static_cast<std::int64_t>(value)));
    }

    void setBool(const std::string& key, bool value) {
        requireThisIsObject(key);
        json_object_object_add(object_.get(), key.c_str(),
                               json_object_new_boolean(value ? 1 : 0));
    }

    void setDouble(const std::string& key, double value) {
        requireThisIsObject(key);
        json_object_object_add(object_.get(), key.c_str(),
                               json_object_new_double(value));
    }

    void setNull(const std::string& key) {
        requireThisIsObject(key);
        json_object_object_add(object_.get(), key.c_str(), NULL);  // NULL = JSON null
    }

    void setObject(const std::string& key, const JsonValue& objectToInsert) {
        requireValueIsOfType(objectToInsert, json_type_object, "an object");
        insertChild(key, objectToInsert);
    }

    void setArray(const std::string& key, const JsonValue& arrayToInsert) {
        requireValueIsOfType(arrayToInsert, json_type_array, "an array");
        insertChild(key, arrayToInsert);
    }

    // ---------- the keys of an object ----------

    // All the keys of this object, in the order they appear in the document.
    // A key whose value is JSON null is in the list like any other.
    std::vector<std::string> keys() const {
        requireThisIsObject();

        std::vector<std::string> collectedKeys;
        collectedKeys.reserve(keyCount());

        json_object_iterator current = json_object_iter_begin(object_.get());
        const json_object_iterator behindLast = json_object_iter_end(object_.get());
        while (!json_object_iter_equal(&current, &behindLast)) {
            collectedKeys.push_back(std::string(json_object_iter_peek_name(&current)));
            json_object_iter_next(&current);
        }
        return collectedKeys;
    }

    // How many keys this object has.
    size_t keyCount() const {
        requireThisIsObject();
        return static_cast<size_t>(json_object_object_length(object_.get()));
    }

    // ---------- reading a JSON array by position ----------

    size_t arraySize() const {
        requireThisIsArray();
        return static_cast<size_t>(json_object_array_length(object_.get()));
    }

    std::string getStringAt(size_t index) const {
        json_object* element = findElementOfType(index, json_type_string);
        return std::string(json_object_get_string(element));
    }

    int getIntAt(size_t index) const {
        json_object* element = findElementOfType(index, json_type_int);
        return readIntInRange(describeElement(index), element);
    }

    std::int64_t getInt64At(size_t index) const {
        json_object* element = findElementOfType(index, json_type_int);
        return json_object_get_int64(element);
    }

    std::uint32_t getUnsignedInt32At(size_t index) const {
        json_object* element = findElementOfType(index, json_type_int);
        return readUnsignedInt32InRange(describeElement(index), element);
    }

    bool getBoolAt(size_t index) const {
        json_object* element = findElementOfType(index, json_type_boolean);
        return json_object_get_boolean(element) != 0;
    }

    double getDoubleAt(size_t index) const {
        json_object* element = findExistingElement(index);
        requireIsNumber(describeElement(index), element);
        return json_object_get_double(element);
    }

    JsonValue getObjectAt(size_t index) const {
        json_object* element = findElementOfType(index, json_type_object);
        json_object_get(element);  // we take our own reference to the element
        return JsonValue(element);
    }

    bool isNullAt(size_t index) const {
        return findExistingElement(index) == NULL;
    }

    // ---------- writing a JSON array at the end ----------

    void appendString(const std::string& value) {
        requireThisIsArray();
        json_object_array_add(object_.get(),
                              json_object_new_string(value.c_str()));
    }

    void appendInt(int value) {
        requireThisIsArray();
        json_object_array_add(object_.get(), json_object_new_int(value));
    }

    void appendInt64(std::int64_t value) {
        requireThisIsArray();
        json_object_array_add(object_.get(), json_object_new_int64(value));
    }

    void appendUnsignedInt32(std::uint32_t value) {
        requireThisIsArray();
        json_object_array_add(object_.get(),
                              json_object_new_int64(static_cast<std::int64_t>(value)));
    }

    void appendBool(bool value) {
        requireThisIsArray();
        json_object_array_add(object_.get(),
                              json_object_new_boolean(value ? 1 : 0));
    }

    void appendDouble(double value) {
        requireThisIsArray();
        json_object_array_add(object_.get(), json_object_new_double(value));
    }

    void appendNull() {
        requireThisIsArray();
        json_object_array_add(object_.get(), NULL);  // NULL = JSON null
    }

    void appendObject(const JsonValue& objectToAppend) {
        requireThisIsArray();
        requireValueIsOfType(objectToAppend, json_type_object, "an object");
        // json_object_array_add takes over one reference, so we give it its own.
        json_object_get(objectToAppend.object_.get());
        json_object_array_add(object_.get(), objectToAppend.object_.get());
    }

    // ---------- converting to text and files ----------

    std::string toText() const {
        return std::string(json_object_to_json_string(object_.get()));
    }

    // Same JSON, but with line breaks and indentation, easy for people to read.
    std::string toPrettyText() const {
        return std::string(json_object_to_json_string_ext(
            object_.get(), JSON_C_TO_STRING_PRETTY));
    }

    void writeToFile(const std::string& filePath) const {
        std::ofstream file(filePath.c_str());
        if (!file) {
            throw JsonError("cannot open file for writing: " + filePath);
        }
        file << toPrettyText() << std::endl;
        if (!file) {
            throw JsonError("cannot write to file: " + filePath);
        }
    }

private:
    // Takes ownership of ownedObject: it will be released automatically.
    explicit JsonValue(json_object* ownedObject)
        : object_(ownedObject, &JsonValue::releaseObject) {}

    static void releaseObject(json_object* objectToRelease) {
        json_object_put(objectToRelease);
    }

    // ----- checks on this value -----

    void requireThisIsObject() const {
        if (!json_object_is_type(object_.get(), json_type_object)) {
            throw JsonError("value is " + describeValueType(valueType()) +
                            ", not a JSON object");
        }
    }

    void requireThisIsObject(const std::string& key) const {
        if (!json_object_is_type(object_.get(), json_type_object)) {
            throw JsonError("value is " + describeValueType(valueType()) +
                            ", not a JSON object, cannot use key '" + key + "'");
        }
    }

    void requireThisIsArray() const {
        if (!json_object_is_type(object_.get(), json_type_array)) {
            throw JsonError("value is " + describeValueType(valueType()) +
                            ", not a JSON array");
        }
    }

    static void requireValueIsOfType(const JsonValue& value, json_type expectedType,
                                     const std::string& expectedTypeName) {
        if (!json_object_is_type(value.object_.get(), expectedType)) {
            throw JsonError("the given value is " +
                            describeValueType(value.valueType()) + ", not " +
                            expectedTypeName);
        }
    }

    // ----- the type of a json-c value -----

    static ValueType valueTypeFromJsonType(json_type type) {
        switch (type) {
            case json_type_null:    return ValueType::Null;
            case json_type_boolean: return ValueType::Boolean;
            case json_type_int:     return ValueType::Int;
            case json_type_double:  return ValueType::Double;
            case json_type_string:  return ValueType::String;
            case json_type_object:  return ValueType::Object;
            case json_type_array:   return ValueType::Array;
        }
        throw JsonError("json-c reported a type unknown to jsonw");
    }

    // A JSON null is a NULL pointer in a child or an element, which is the same
    // thing json-c reports as json_type_null for a value of its own.
    static ValueType typeOfValue(json_object* value) {
        if (value == NULL) {
            return ValueType::Null;
        }
        return valueTypeFromJsonType(json_object_get_type(value));
    }

    // ----- checks on a child or element (a JSON null is a NULL pointer here) -----

    static std::string describeKey(const std::string& key) {
        return "key '" + key + "'";
    }

    static std::string describeElement(size_t index) {
        return "array element " + std::to_string(index);
    }

    static void requireType(const std::string& whatIsChecked, json_object* value,
                            json_type expectedType) {
        if (!json_object_is_type(value, expectedType)) {
            throw JsonError(whatIsChecked + " is " +
                            describeValueType(typeOfValue(value)) + ", but " +
                            describeValueType(valueTypeFromJsonType(expectedType)) +
                            " was expected");
        }
    }

    static void requireIsNumber(const std::string& whatIsChecked,
                                json_object* value) {
        if (!json_object_is_type(value, json_type_int) &&
            !json_object_is_type(value, json_type_double)) {
            throw JsonError(whatIsChecked + " is " +
                            describeValueType(typeOfValue(value)) +
                            ", but a number was expected");
        }
    }

    // ----- reading integers with a range check (value must be of type int) -----

    static int readIntInRange(const std::string& whatIsChecked, json_object* value) {
        const std::int64_t number = json_object_get_int64(value);
        if (number < std::numeric_limits<int>::min() ||
            number > std::numeric_limits<int>::max()) {
            throw JsonError(whatIsChecked + " does not fit into an int");
        }
        return static_cast<int>(number);
    }

    static std::uint32_t readUnsignedInt32InRange(const std::string& whatIsChecked,
                                                  json_object* value) {
        const std::int64_t number = json_object_get_int64(value);
        if (number < 0 || number > std::numeric_limits<std::uint32_t>::max()) {
            throw JsonError(whatIsChecked +
                            " does not fit into an unsigned 32-bit integer");
        }
        return static_cast<std::uint32_t>(number);
    }

    // ----- finding children of an object -----

    // Returns true when the key exists. *child is NULL when the value is JSON null.
    bool tryFindChild(const std::string& key, json_object** child) const {
        requireThisIsObject(key);
        return json_object_object_get_ex(object_.get(), key.c_str(), child) != 0;
    }

    // Throws if the key is missing. Returns NULL when the value is JSON null.
    json_object* findExistingChild(const std::string& key) const {
        json_object* child = NULL;
        if (!tryFindChild(key, &child)) {
            throw JsonError("key '" + key + "' does not exist");
        }
        return child;
    }

    // Throws if the key is missing or has a different type.
    json_object* findChildOfType(const std::string& key,
                                 json_type expectedType) const {
        json_object* child = findExistingChild(key);
        requireType(describeKey(key), child, expectedType);
        return child;
    }

    JsonValue getChildAsNewValue(const std::string& key,
                                 json_type expectedType) const {
        json_object* child = findChildOfType(key, expectedType);
        json_object_get(child);  // we take our own reference to the child
        return JsonValue(child);
    }

    void insertChild(const std::string& key, const JsonValue& childToInsert) {
        requireThisIsObject(key);
        // json_object_object_add takes over one reference, so we give it its own.
        json_object_get(childToInsert.object_.get());
        json_object_object_add(object_.get(), key.c_str(),
                               childToInsert.object_.get());
    }

    // ----- finding elements of an array -----

    // Throws if this is not an array or the index is too big.
    // Returns NULL when the element is JSON null.
    json_object* findExistingElement(size_t index) const {
        const size_t size = arraySize();
        if (index >= size) {
            throw JsonError("array index " + std::to_string(index) +
                            " is out of range, array size is " +
                            std::to_string(size));
        }
        return json_object_array_get_idx(object_.get(), index);
    }

    // Throws if the index is too big or the element has a different type.
    json_object* findElementOfType(size_t index, json_type expectedType) const {
        json_object* element = findExistingElement(index);
        requireType(describeElement(index), element, expectedType);
        return element;
    }

    std::shared_ptr<json_object> object_;
};

}  // namespace jsonw

#endif  // JSONW_JSON_VALUE_HPP
