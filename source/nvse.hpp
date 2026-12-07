#pragma once

#include <cstdint>

// Prefixes of the xNVSE PluginAPI.h interfaces used here.
namespace nvse {
using UInt = std::uint32_t;
constexpr UInt runtime525 = 0x040020D0;

struct PluginInfo {
    UInt infoVersion;
    const char* name;
    UInt version;
};

struct Interface {
    UInt nvseVersion;
    UInt runtimeVersion;
    UInt editorVersion;
    UInt isEditor;
};
}
