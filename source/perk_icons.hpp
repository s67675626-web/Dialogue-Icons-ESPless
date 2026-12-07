#pragma once

#include "classification.hpp"

#include <cstdio>
#include <string>
#include <string_view>

namespace icons {
template<class Exists>
std::string FindPerkTexture(std::string_view plugin, std::uint32_t formId,
                            const char* recordTexture, Exists exists)
{
    if ((formId >> 24) != 0xFF && !plugin.empty() && plugin != "." && plugin != ".." &&
        plugin.find_first_of("\\/:*?\"<>|") == std::string_view::npos) {
        char name[12]{};
        std::snprintf(name, sizeof(name), "%06X.dds", static_cast<unsigned>(LocalFormId(formId)));
        std::string path = "interface\\DialogueIcons\\perks\\";
        path.append(plugin);
        path += '\\';
        path += name;
        if (exists(path))
            return path;
    }
    if (recordTexture && exists(recordTexture))
        return recordTexture;
    return {};
}
}
