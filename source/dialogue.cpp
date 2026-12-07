#include "game.hpp"
#include "nvse.hpp"
#include "perk_icons.hpp"
#include "result_scripts.hpp"

#include <Windows.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>

namespace {
using game::DialogMenu;
using game::MenuTopic;
using game::Tile;
using game::TopicInfo;
using icons::Category;

constexpr char pluginName[] = "DialogueIcons";
constexpr char iconTemplate[] = "DialogueIcons_Icon";
constexpr char fragmentPath[] = "Data\\menus\\prefabs\\DialogueIcons\\icon.xml";
constexpr std::uintptr_t loadCall = 0x76385E;
constexpr std::uintptr_t setTextCall = 0x7644E5;
constexpr int defaultOffsetY = 2;

struct Settings {
    bool enabled = true;
    bool debugLog = false;
    bool useRecordIcons = false;
    float size = 18.0f;
    float gap = 6.0f;
    float offsetX = 0.0f;
    float offsetY = defaultOffsetY;
    std::array<bool, icons::categoryCount> show = [] {
        std::array<bool, icons::categoryCount> defaults;
        defaults.fill(true);
        return defaults;
    }();
};

Settings settings;
std::wstring logPath;

void Log(const char* message)
{
    if (settings.debugLog) {
        FILE* out = nullptr;
        if (_wfopen_s(&out, logPath.c_str(), L"a") == 0) {
            std::fputs(message, out);
            std::fputc('\n', out);
            std::fclose(out);
        }
    }
}

void ReadSettings()
{
    wchar_t executable[MAX_PATH]{};
    const auto length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    if (!length || length >= MAX_PATH)
        return;
    std::wstring root(executable, length);
    root.resize(root.find_last_of(L"\\/") + 1);
    logPath = root + L"DialogueIcons.log";
    const auto ini = root + L"Data\\NVSE\\Plugins\\DialogueIcons.ini";
    const auto read = [&ini](const wchar_t* section, const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(section, key, fallback, ini.c_str()));
    };
    settings.enabled = read(L"General", L"Enabled", 1) != 0;
    settings.debugLog = read(L"General", L"DebugLog", 0) != 0;
    settings.useRecordIcons = read(L"General", L"UseRecordIcons", 0) != 0;
    settings.size = static_cast<float>(std::clamp(read(L"Layout", L"Size", 18), 8, 40));
    settings.gap = static_cast<float>(std::clamp(read(L"Layout", L"Gap", 6), 0, 24));
    settings.offsetX = static_cast<float>(std::clamp(read(L"Layout", L"OffsetX", 0), -32, 32));
    settings.offsetY = static_cast<float>(std::clamp(read(L"Layout", L"OffsetY", defaultOffsetY), -32, 32));
    for (std::size_t i = 0; i < settings.show.size(); ++i)
        settings.show[i] = read(L"Icons", icons::categoryKeys[i], 1) != 0;
}

struct Build {
    DialogMenu* menu;
    game::ResultScriptReader reader;
    bool checkedTemplate = false;
    bool haveTemplate = false;
    bool mux = false;
    bool unsupported = false;
    const void* goodbyeTopic = nullptr;
    int leftTrait = 0;
    int topTrait = 0;
    int muxEnabledTrait = 0;
    int muxDrawHeightTrait = 0;
    int iconMuxTrait = 0;
    int iconDrawHeightTrait = 0;
    unsigned decorated = 0;
    unsigned scriptAnalyses = 0;
    unsigned recordReads = 0;
    unsigned cacheHits = 0;
    unsigned unreadable = 0;
};

// Both call sites run synchronously on the interface thread.
thread_local Build* activeBuild;
std::unordered_map<std::uint32_t, Category> serviceCache;
std::unordered_map<std::uint32_t, std::string> perkTextureCache;

bool Enabled(Category category)
{
    return settings.show[icons::Index(category)];
}

bool HasIconTemplate(DialogMenu* menu)
{
    for (auto* node = reinterpret_cast<const game::ListNode*>(
             reinterpret_cast<const std::byte*>(menu) + 0x08);
         node; node = node->next) {
        const auto* name = node->item ? game::Field<const char*>(node->item, 0) : nullptr;
        if (name && std::strcmp(name, iconTemplate) == 0)
            return true;
    }
    return false;
}

bool PrepareTemplate(Build& build, Tile* root)
{
    if (!build.checkedTemplate) {
        build.checkedTemplate = true;
        build.haveTemplate = HasIconTemplate(build.menu);
        if (!build.haveTemplate &&
            GetFileAttributesA(fragmentPath) != INVALID_FILE_ATTRIBUTES) {
            game::Method<0xA01B00, Tile*>(root, fragmentPath);
            build.haveTemplate = HasIconTemplate(build.menu);
        }
        if (build.haveTemplate) {
            build.leftTrait = game::Call<0xA01860, int>("_DI_left");
            build.topTrait = game::Call<0xA01860, int>("_DI_top");
            build.haveTemplate = build.leftTrait > 0 && build.topTrait > 0;
            if (build.mux) {
                build.muxEnabledTrait = game::Call<0xA01860, int>("_MUXD_Enabled");
                build.muxDrawHeightTrait = game::Call<0xA01860, int>("_MUXD_ListDrawH");
                build.iconMuxTrait = game::Call<0xA01860, int>("_DI_muxEnabled");
                build.iconDrawHeightTrait = game::Call<0xA01860, int>("_DI_muxDrawHeight");
            }
        }
        if (!build.haveTemplate)
            Log("Icon XML is unavailable.");
    }
    return build.haveTemplate;
}

std::uint8_t FormType(const void* form)
{
    return game::Field<std::uint8_t>(form, 0x04);
}

const char* DDSPath(const char* path)
{
    if (!path || !*path)
        return nullptr;
    if (_strnicmp(path, "Data\\Textures\\", 14) == 0)
        path += 14;
    else if (_strnicmp(path, "Textures\\", 9) == 0)
        path += 9;
    const auto size = strnlen_s(path, MAX_PATH - 14);
    if (size < 5 || size >= MAX_PATH - 14 || *path == '\\' || *path == '/' ||
        std::strchr(path, ':') || _stricmp(path + size - 4, ".dds") != 0)
        return nullptr;
    return path;
}

bool TextureExists(std::string_view path)
{
    constexpr std::string_view textureDirectory = "Data\\Textures\\";
    constexpr int skipPathsAndCurrentDirectory = 6;
    constexpr unsigned allArchiveTypes = 0xFFFFFFFFu;
    const auto* finder = *reinterpret_cast<void* const*>(0x11F81DC);
    if (!finder || path.size() >= MAX_PATH - textureDirectory.size())
        return false;
    std::string filename(textureDirectory);
    filename.append(path);
    return game::Method<0xAFE0D0, BOOL>(finder, filename.data(), static_cast<char*>(nullptr),
                                       skipPathsAndCurrentDirectory, allArchiveTypes) != FALSE;
}

const char* PerkTexture(const void* perk)
{
    const auto formId = game::Field<std::uint32_t>(perk, 0x0C);
    const auto [entry, inserted] = perkTextureCache.try_emplace(formId);
    auto& texture = entry->second;
    if (inserted) {
        const auto* recordTexture = settings.useRecordIcons
            ? DDSPath(game::Field<const char*>(perk, 0x30)) : nullptr;
        texture = icons::FindPerkTexture(game::OriginPlugin(formId), formId, recordTexture, TextureExists);
    }
    return texture.empty() ? nullptr : texture.c_str();
}

Category GetService(Build& build, const TopicInfo* info)
{
    const auto offset = game::Field<std::uint32_t>(info, 0x4C);
    const auto formId = game::Field<std::uint32_t>(info, 0x0C);
    if (!offset || !formId || (formId >> 24) == 0xFF)
        return Category::normal;

    const auto [entry, inserted] = serviceCache.try_emplace(formId, Category::normal);
    if (!inserted) {
        ++build.cacheHits;
        return entry->second;
    }
    auto& cached = entry->second;
    ++build.scriptAnalyses;
    const auto result = build.reader.Service(info, offset, formId, build.recordReads);
    if (!result.valid)
        ++build.unreadable;
    cached = result.category;
    return result.category;
}

icons::Choice Classify(Build& build, const MenuTopic* topic)
{
    constexpr std::uint8_t perkType = 86;
    constexpr std::uint8_t actorValueType = 89;
    constexpr std::uint8_t reputationType = 104;
    constexpr std::uint8_t speechFlag = 0x80;
    constexpr std::uint8_t goodbyeFlag = 0x01;
    const auto* info = game::Field<TopicInfo*>(topic, 0x18);
    const auto* dial = game::Field<void*>(topic, 0x28);
    const bool goodbye = dial && dial == build.goodbyeTopic;
    if (!info)
        return {goodbye ? Category::goodbye : Category::normal};

    const auto flags = game::Field<std::uint8_t>(info, 0x25);
    if (flags & speechFlag) {
        constexpr int speechActorValue = 43;
        constexpr std::uint32_t speechFormId = 1211;
        const auto* texture = settings.useRecordIcons
            ? DDSPath(game::Call<0x66E9F0, const char*>(speechActorValue)) : nullptr;
        return {Category::skill, texture ? texture : icons::StockCheckTexture(Category::skill, speechFormId)};
    }
    if (const auto* check = game::Field<void*>(info, 0x40)) {
        if (FormType(check) == perkType)
            return {Category::perk, Enabled(Category::perk) ? PerkTexture(check) : nullptr};
        if (FormType(check) == actorValueType) {
            const auto type = game::Field<std::uint32_t>(check, 0x48);
            if (type == 0 || type == 2) {
                const auto category = type == 0 ? Category::special : Category::skill;
                const auto* texture = settings.useRecordIcons
                    ? DDSPath(game::Field<const char*>(check, 0x30)) : nullptr;
                const auto formId = game::Field<std::uint32_t>(check, 0x0C);
                return {category, texture ? texture : icons::StockCheckTexture(category, formId)};
            }
        }
    }
    const bool isGoodbye = goodbye || (flags & goodbyeFlag);
    const bool hasResultScript = (game::Field<std::uint32_t>(info, 0x08) & 0x2000) != 0;
    const auto topicId = dial ? game::Field<std::uint32_t>(dial, 0x0C) : 0;
    const auto infoId = game::Field<std::uint32_t>(info, 0x0C);
    if (icons::IsMedicalDialogue(topicId, infoId, hasResultScript, game::OriginPlugin))
        return {Category::medical};

    // Reputation can gate a service or adjust its price. Prefer the actual action.
    if (hasResultScript && (Enabled(Category::barter) || Enabled(Category::repair) ||
        Enabled(Category::caravan) || Enabled(Category::gambling) ||
        Enabled(Category::crafting) || Enabled(Category::appearance) ||
        Enabled(Category::reputation) || (isGoodbye && Enabled(Category::goodbye)))) {
        const auto service = GetService(build, info);
        if (service != Category::normal)
            return {service};
    }
    for (auto* node = reinterpret_cast<const game::ListNode*>(
             reinterpret_cast<const std::byte*>(info) + 0x18);
         node && node->item; node = node->next) {
        if (icons::IsReputationCondition(game::Field<std::uint16_t>(node->item, 0x08))) {
            const auto* rep = game::Field<void*>(node->item, 0x0C);
            if (rep && FormType(rep) == reputationType)
                return {Category::reputation, settings.useRecordIcons
                    ? DDSPath(game::Field<const char*>(rep, 0x28)) : nullptr};
        }
    }
    return {isGoodbye ? Category::goodbye : Category::normal};
}

void __cdecl DecorateRow(Tile* row, MenuTopic* topic)
{
    if (!activeBuild || !row || !topic)
        return;
    try {
        auto& build = *activeBuild;
        auto* root = game::Field<Tile*>(build.menu, 0x04);
        auto* list = game::Field<Tile*>(build.menu, 0x4C);
        if (build.unsupported || !root || !list || game::Field<Tile*>(row, 0x28) != list)
            return;

        auto* label = game::Child(row, "ListItemText");
        if (!label || game::Field<Tile*>(label, 0x28) != row)
            return;
        auto* x = game::Value(label, game::x);
        auto* wrap = game::Value(label, game::wrapWidth);
        const float advance = settings.size + settings.gap + std::max(0.0f, settings.offsetX);
        if (!x || !wrap)
            return;
        const auto* width = build.mux ? nullptr : game::Value(row, game::width);
        const auto layout = game::DialogueWrapLayout(*x, *wrap, width, advance, build.mux);
        if (layout == game::WrapLayout::unsupported)
            return;

        const auto* texture = icons::DisplayTexture(Classify(build, topic), settings.show);
        if (!texture || !PrepareTemplate(build, root))
            return;

        auto* icon = game::Method<0xA1DDB0, Tile*>(build.menu, row, iconTemplate,
                                                  static_cast<Tile*>(nullptr));
        if (!icon)
            return;

        const game::TileLock lock;
        game::Set(icon, game::width, settings.size);
        game::Set(icon, game::height, settings.size);
        game::Set(icon, build.leftTrait, settings.offsetX - advance);
        game::Set(icon, build.topTrait, settings.offsetY);
        if (build.mux && build.muxEnabledTrait > 0 && build.muxDrawHeightTrait > 0 &&
            build.iconMuxTrait > 0 && build.iconDrawHeightTrait > 0) {
            game::React(icon, build.iconDrawHeightTrait, root, build.muxDrawHeightTrait);
            game::React(icon, build.iconMuxTrait, root, build.muxEnabledTrait);
        }
        for (const int trait : {game::systemColor, game::brightness, game::red, game::green, game::blue})
            game::React(icon, trait, label, trait);
        game::Adjust(label, x, game::add, advance);
        if (layout == game::WrapLayout::independent)
            game::Adjust(label, wrap, game::subtract, advance);
        game::Set(icon, game::filename, texture);
        ++build.decorated;
    } catch (...) {
        Log("An option could not be decorated.");
    }
}

// EBP is the ListBox::AddItem frame. Its saved EBP is LoadTopicsList's frame.
// Leave ECX and the three original stack arguments intact for Tile::Set.
__declspec(naked) void SetTextHook()
{
    __asm {
        cmp dword ptr [ebp + 4], 763DEDh
        jne original
        mov eax, [ebp]
        push ecx
        push dword ptr [eax - 224h]
        push ecx
        call DecorateRow
        add esp, 8
        pop ecx
    original:
        mov eax, 0A01350h
        jmp eax
    }
}

void* __fastcall LoadTopicsHook(DialogMenu* menu, void*)
{
    // xNVSE itself can load on an injection thread. TESMain owns the UI thread.
    const auto* tes = *reinterpret_cast<void* const*>(0x11DEA0C);
    if (!tes || GetCurrentThreadId() != game::Method<0x44EDB0, DWORD>(tes))
        return game::Method<0x7638B0, void*>(menu);

    Build build{};
    build.menu = menu;
    build.goodbyeTopic = game::Call<0x61A2D0, const void*>(1, 2);
    if (auto* root = game::Field<Tile*>(menu, 0x04)) {
        const auto trait = game::Call<0xA01860, int>("_MUXD_Version");
        const auto* version = trait > 0 ? game::Value(root, trait) : nullptr;
        build.mux = version && version->number == 4.0f;
        build.unsupported = version && !build.mux;
    }
    LARGE_INTEGER start{};
    if (settings.debugLog)
        QueryPerformanceCounter(&start);
    auto* previous = activeBuild;
    activeBuild = &build;
    auto* result = game::Method<0x7638B0, void*>(menu);
    activeBuild = previous;
    build.reader.Close();
    if (settings.debugLog) {
        LARGE_INTEGER stop{}, frequency{};
        QueryPerformanceCounter(&stop);
        QueryPerformanceFrequency(&frequency);
        const auto milliseconds = 1000.0 * static_cast<double>(stop.QuadPart - start.QuadPart) /
            static_cast<double>(frequency.QuadPart);
        char message[220]{};
        std::snprintf(message, sizeof(message),
                      "List: %u icons, %u script analyses, %u INFO reads, %u cache hits, %u unreadable, %.3f ms total",
                      build.decorated, build.scriptAnalyses, build.recordReads, build.cacheHits,
                      build.unreadable, milliseconds);
        Log(message);
    }
    return result;
}

template<std::size_t Size>
bool Matches(std::uintptr_t address, const std::array<unsigned char, Size>& bytes)
{
    return std::memcmp(reinterpret_cast<const void*>(address), bytes.data(), Size) == 0;
}

void WriteCall(std::uintptr_t address, std::uintptr_t target)
{
    const auto relative = static_cast<std::uint32_t>(target - (address + 5));
    std::memcpy(reinterpret_cast<void*>(address + 1), &relative, sizeof(relative));
}

bool Install()
{
    constexpr auto listFrame = std::to_array<unsigned char>({0x55, 0x8B, 0xEC});
    constexpr auto loadBytes = std::to_array<unsigned char>({0xE8, 0x4D, 0, 0, 0});
    constexpr auto textBytes = std::to_array<unsigned char>({0xE8, 0x66, 0xCE, 0x29, 0});
    constexpr auto topicSlot = std::to_array<unsigned char>({0x89, 0x85, 0xDC, 0xFD, 0xFF, 0xFF});
    constexpr auto addItem = std::to_array<unsigned char>({0xE8, 0x43, 0x06, 0, 0});
    if (reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)) != 0x400000 ||
        !Matches(loadCall, loadBytes) || !Matches(setTextCall, textBytes) ||
        !Matches(0x7638B0, listFrame) || !Matches(0x764430, listFrame) ||
        !Matches(0x763927, topicSlot) || !Matches(0x763DE8, addItem))
        return false;

    auto* load = reinterpret_cast<void*>(loadCall);
    auto* set = reinterpret_cast<void*>(setTextCall);
    DWORD loadProtection{}, setProtection{}, discard{};
    if (!VirtualProtect(load, 5, PAGE_EXECUTE_READWRITE, &loadProtection))
        return false;
    if (!VirtualProtect(set, 5, PAGE_EXECUTE_READWRITE, &setProtection)) {
        VirtualProtect(load, 5, loadProtection, &discard);
        return false;
    }
    WriteCall(setTextCall, reinterpret_cast<std::uintptr_t>(&SetTextHook));
    WriteCall(loadCall, reinterpret_cast<std::uintptr_t>(&LoadTopicsHook));
    FlushInstructionCache(GetCurrentProcess(), set, 5);
    FlushInstructionCache(GetCurrentProcess(), load, 5);
    VirtualProtect(set, 5, setProtection, &discard);
    VirtualProtect(load, 5, loadProtection, &discard);
    return true;
}

}

extern "C" bool __cdecl NVSEPlugin_Query(const nvse::Interface* nvse, nvse::PluginInfo* info)
{
    *info = {1, pluginName, 3};
    return !nvse->isEditor && nvse->runtimeVersion == nvse::runtime525;
}

extern "C" bool __cdecl NVSEPlugin_Load(const nvse::Interface*)
{
    try {
        ReadSettings();
        if (!settings.enabled || std::none_of(settings.show.begin(), settings.show.end(), [](bool show) { return show; }))
            return true;
        if (!Install()) {
            OutputDebugStringA("DialogueIcons: incompatible dialogue hook sites.");
            Log("Dialogue hooks were skipped because their original instructions were unavailable.");
            return false;
        }
        Log("Dialogue Icons is active.");
        return true;
    } catch (...) {
        return false;
    }
}
