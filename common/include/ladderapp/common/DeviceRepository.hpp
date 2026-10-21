#pragma once
// Device repository: the device descriptions a project may refer to.
//
// Two layers, same shape:
//   · built-in descriptions compiled into the binary (this product's controller);
//   · installed descriptions read from a directory of `*.lddev` JSON files.
// A project stores only a type id; the label / vendor / version / plc flag come from
// here. Installing or uninstalling a description changes what an *already saved*
// project can be opened with -- which is exactly why a missing type is named at load
// time instead of being silently replaced by the default controller.
//
// Why a directory of JSON files instead of an embedded blob: the repository is meant
// to be filled by someone who is not this program (a vendor ships a `.lddev`), and a
// JSON file can be diffed, inspected and versioned. The format is deliberately small:
//   {"id":"acme.plc.x1","label":"ACME X1","vendor":"ACME","version":"1.0.0.0",
//    "plc":true,"note":"...",
//    "io":{"inputBytes":512,"outputBytes":512},
//    "params":[{"key":"watchdogMs","label":"Watchdog","type":"int",
//               "default":100,"min":10,"max":60000,"unit":"ms"}]}
// Unknown keys are rejected: a typo such as "vendorName" would otherwise install a
// description whose vendor silently stays empty.
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ladderapp {

// One entry of a device description's parameter table. Values live in
// DeviceInstance::params (a JSON object), so this is the *declaration*: what the
// property page renders and what a saved project is checked against.
enum class DeviceParamType { Int, Float, Bool, Text, Choice };

const char* DeviceParamTypeName(DeviceParamType t);   // "int" / "float" / ...
bool DeviceParamTypeFromName(const std::string& name, DeviceParamType& out);

struct DeviceParamDef {
    std::string key;         // key inside DeviceInstance::params (never "host"/"port")
    std::string label;       // property-page row label
    DeviceParamType type = DeviceParamType::Text;
    std::string defaultValue;  // always kept as text; parsed per type
    double min = 0.0;          // Int/Float only; hasMin/hasMax say whether it applies
    double max = 0.0;
    bool hasMin = false;
    bool hasMax = false;
    std::string unit;          // display suffix ("ms", "V", ...)
    std::vector<std::string> options;   // Choice only, non-empty
    std::string note;          // tooltip
};

struct DeviceTypeInfo {
    std::string id;        // on-disk id (never change once published)
    std::string label;     // display name ("LadderApp 控制器")
    std::string vendor;    // vendor string
    std::string version;   // model version (display only)
    bool plc = true;       // carries applications and tasks
    std::string note;      // one-line explanation for the property page
    bool builtin = true;   // compiled in (cannot be uninstalled)
    // Process image the controller supports. 0 = the description does not declare a
    // limit, so replacing a device does not check it (never invent a datasheet).
    int inputBytes = 0;
    int outputBytes = 0;
    // Type-specific parameters (may be empty).
    std::vector<DeviceParamDef> params;
};

// Checks parameter values against a description. Structural problems are errors:
//   · a key the description does not declare (except `host` / `port`) -- this is the
//     `vendorName`-class typo, caught at the value as well as at the file;
//   · a value whose JSON type does not match the declared type.
// Value problems are **clamped** by NormalizeDeviceParams (below) instead of locking
// the project: a tightened description must not make old projects unopenable.
bool ValidateDeviceParams(const DeviceTypeInfo& type, const nlohmann::json& params,
                          std::string& err);

// Clamps out-of-range numbers and unknown choice values to the declared default, and
// appends one warning per clamp to `warnings` (may be null). A missing value is left
// missing: the property page shows the default, and writing it on load would make an
// untouched project change bytes.
void NormalizeDeviceParams(const DeviceTypeInfo& type, nlohmann::json& params,
                           std::vector<std::string>* warnings);

// Compiled-in descriptions. Order is stable; the index is never stored anywhere.
const std::vector<DeviceTypeInfo>& BuiltinDeviceTypes();

// Directory holding installed `*.lddev` files. Overridable with the environment
// variable LADDERAPP_DEVICE_REPO (the tests use it to work in a temp directory);
// otherwise it is per-user: %APPDATA%/LadderApp/DeviceRepository on Windows,
// $XDG_CONFIG_HOME/LadderApp/DeviceRepository (or ~/.config/...) elsewhere.
std::string DeviceRepositoryDir();

// Re-read the installed descriptions. Returns one error per file that could not be
// used (named by file); a bad file never removes the working ones.
std::vector<std::string> RefreshDeviceTypes();

// Built-in descriptions first, then installed ones sorted by id. Loaded lazily; call
// RefreshDeviceTypes() after install/uninstall (those do it themselves).
const std::vector<DeviceTypeInfo>& DeviceTypes();

// Looks up a description by id (case-sensitive: ids are contract). nullptr when the
// description is not installed -- callers name the id, never fall back to a default.
const DeviceTypeInfo* FindDeviceType(const std::string& id);

// Validates one description file's text. Used by install (before copying) and by the
// repository loader, so a file that installs is a file that loads.
bool ParseDeviceDescription(const std::string& text, DeviceTypeInfo& out, std::string& err);

// Installs a `.lddev` file: parses it, refuses an id that is built in or already
// installed, copies it to <DeviceRepositoryDir>/<id>.lddev, then refreshes.
bool InstallDeviceDescription(const std::string& file, std::string& err);

// Removes an installed description. Built-in ids are refused (there is no file to
// remove and the controller must stay available).
bool UninstallDeviceDescription(const std::string& id, std::string& err);

}  // namespace ladderapp
