# jsonw

[![ci](https://github.com/elampros/jsonw/actions/workflows/ci.yml/badge.svg)](https://github.com/elampros/jsonw/actions/workflows/ci.yml)
![C++11](https://img.shields.io/badge/C%2B%2B-11-blue)
![header-only](https://img.shields.io/badge/header--only-yes-blue)
![json-c](https://img.shields.io/badge/json--c-0.11%2B-blue)

**A header-only C++11 wrapper around [json-c](https://github.com/json-c/json-c).**

One header, no build step, no extra dependencies. You never write
`json_object_put()` and never touch a `json_object*`; memory is handled by RAII,
and a missing key, a wrong type or an out-of-range number raises an exception
instead of returning a silent zero.

Built for **json-c 0.11 on CentOS 7** (gcc 4.8.5, C++11) and tested against
modern json-c as well.

```cpp
#include "jsonw/json_value.hpp"

using jsonw::JsonValue;
using jsonw::JsonError;

JsonValue root = JsonValue::parseFromText(text);

std::string name = root.getObject("device").getString("name");
int port         = root.getObject("device").getInt("port");
int timeout      = root.getObject("device").getIntOrDefault("timeout", 30);

JsonValue device = JsonValue::createEmptyObject();
device.setString("name", "thermostat-1");
device.setInt("port", 161);
device.writeToFile("/etc/myapp/device.json");
```

## Requirements

| | |
|---|---|
| C++ | C++11 (gcc 4.8.5 and newer) |
| json-c | 0.11 and newer |
| CMake | 3.5 and newer (on CentOS 7 use the `cmake3` package; the stock `cmake` is 2.8.12 and too old) |

Install json-c's development files:

```sh
sudo apt install libjson-c-dev     # Debian, Ubuntu
sudo yum install json-c-devel      # CentOS, RHEL
```

## Using it

The library is only headers, so you can simply copy `include/jsonw/` into your
project. With CMake:

```cmake
add_subdirectory(jsonw)
target_link_libraries(my_app PRIVATE jsonw)
```

Or by hand:

```sh
g++ -std=c++11 -Wall -Wextra -pedantic -Iinclude my_app.cpp -o my_app -ljson-c
```

One name is used for all of it — the repository, the `jsonw` namespace, the
include directory, the CMake target and the include guards — so there is never a
question of what to call which part.

The name deliberately says nothing about json-c, even though json-c is what it
wraps today. The namespace appears at every call site in every program that uses
the library, so it should not have to change if the implementation underneath it
ever does.

## Error handling

Every strict accessor throws `jsonw::JsonError` (a `std::runtime_error`) when the
key is missing, the type is wrong, or a number does not fit the requested type.
Each one has an `...OrDefault` twin that returns the fallback **only when the key
is absent**; a key that is present but null, or of the wrong type, still throws.

```cpp
int port    = config.getInt("port");                  // throws if missing or not an int
int timeout = config.getIntOrDefault("timeout", 30);  // 30 only if "timeout" is absent
```

Every message names what was checked, what it found and what it wanted, so it can
be shown to whoever wrote the file:

```
key 'port' is a string, but an integer was expected
key 'location' is null, but a string was expected
array element 0 is an object, but a string was expected
key 'port' does not exist
```

## Asking for the type

When a value may legitimately be one of several types, ask instead of catching:

```cpp
if (root.valueTypeOf("port") == jsonw::ValueType::Int) {
    port = root.getInt("port");
}

std::cout << jsonw::describeValueType(root.valueTypeOf("port"));  // "an integer"
```

| | |
|---|---|
| `valueType()` | the type of this value |
| `valueTypeOf(key)` | the type of a key's value; throws if the key is missing |
| `valueTypeAt(index)` | the type of an array element; throws if out of range |
| `describeValueType(type)` | a name for a message: `"an integer"`, `"a string"`, `"null"` |

`ValueType` is `Null`, `Boolean`, `Int`, `Double`, `String`, `Object` or `Array`.
It is jsonw's own enum, not json-c's, so it does not change when what is
underneath does. `Int` covers `getInt`, `getInt64` and `getUnsignedInt32` alike:
json-c keeps every integer as a signed 64-bit number.

## The keys of an object

When the keys are not known in advance - a section of thresholds, a table keyed
by name - ask the object what it holds:

```cpp
JsonValue thresholds = config.getObject("thresholds");

std::vector<std::string> keys = thresholds.keys();   // in document order
for (size_t index = 0; index < keys.size(); ++index) {
    if (thresholds.valueTypeOf(keys[index]) == jsonw::ValueType::Int) {
        std::cout << keys[index] << " = " << thresholds.getInt(keys[index]);
    }
}
```

`keys()` lists every key once, in the order it appears in the document, a key
whose value is `null` included. `keyCount()` answers the same question without
building the list. Only this object's own keys are listed; nested objects are not
walked into.

The other use is the opposite one: telling someone that a key in their config
file is not a key the program knows, instead of ignoring it silently.

## Number limits

json-c stores every integer as a signed 64-bit value, and 0.11 has no unsigned
type at all. The ranges below are what the wrapper can actually guarantee.

| Accessor | Range |
|---|---|
| `getInt` / `setInt` | `INT_MIN` … `INT_MAX`, checked |
| `getInt64` / `setInt64` | full `int64_t` |
| `getUnsignedInt32` / `setUnsignedInt32` | `0` … `4294967295`, checked |

There is deliberately **no `getUnsignedInt64`**. A JSON number above `INT64_MAX`
is saturated to `INT64_MAX` by json-c *while parsing*, and json-c reports success,
so by the time the wrapper sees the value there is nothing left to detect and no
error it could honestly raise. For values above `INT64_MAX`, carry them as JSON
strings — the same approach taken by APIs that have to survive JavaScript's
53-bit number limit.

## Copies share their data

A `JsonValue` is a handle on a node, not a copy of it. Two handles on the same
node see each other's changes:

```cpp
JsonValue device = JsonValue::createEmptyObject();
device.setInt("port", 161);

JsonValue root = JsonValue::createEmptyObject();
root.setObject("device", device);   // not a copy

device.setInt("port", 999);         // root sees 999 too
```

This is intentional: it matches json-c, and it keeps inserting a subtree cheap.

## Building and testing

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The suite reports `PASS`/`FAIL` per check and ends with `RESULT: OK` or
`RESULT: NOT OK`. Checks for bugs that are not fixed yet print `KNOWN` and do not
break the build; when such a check starts passing it prints `FIXED` and *does*
break the build, so a fix cannot be left undocumented.

### Checking json-c 0.11 compatibility without CentOS 7

```sh
scripts/check-api-compat.sh
```

This fetches the json-c 0.11 headers once (into `.compat-cache/`) and compiles
everything against them, then against the installed json-c. It catches a function,
macro or signature that only exists in a newer json-c — for instance
`json_object_object_add` returns `void` in 0.11 but `int` from 0.13 on, and the
array index is an `int` in 0.11 but a `size_t` from 0.15 on.

It compiles only; the old library is never built or linked, so **runtime**
behaviour differences are not covered by it. Those are listed below.

## Known issues

These are reproduced by the test suite and are the subject of the next round of
work. Each id matches a `TT_KNOWN_*` tag in `tests/test_json_value.cpp`.

| id | problem |
|---|---|
| BUG-1 | Inserting a value into itself is silently dropped and leaks a reference, instead of being reported. |
| BUG-2 | An indirect cycle (`a` → `b` → `a`) crashes the serialiser with a stack overflow. |
| BUG-3 | Strings are truncated at the first embedded NUL, both when written and when read. |
| BUG-4 | `setDouble` accepts NaN and infinity and writes them out as invalid JSON. |
| BUG-5 | Anything after the end of a document is ignored, so `{"a":1} garbage` parses without complaint. |
| BUG-7 | On json-c 0.11 only, doubles pass through `snprintf("%f")`, so `1e-10` is written as `0.000000`. Fixable with a custom serialiser, which 0.11 supports. |

Missing on purpose for now, to be added: reading and building nested arrays
(`getArrayAt`, `appendArray`), and removing a key.

While BUG-1 is open, the test that documents it leaks on purpose, so run
sanitizer builds with `ASAN_OPTIONS=detect_leaks=0`.
