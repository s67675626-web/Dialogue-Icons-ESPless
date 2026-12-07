#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace icons {
enum class Category : unsigned {
    normal, perk, skill, special, reputation, barter, repair, goodbye, caravan, gambling, medical,
    crafting, appearance, count
};

constexpr std::size_t categoryCount = static_cast<std::size_t>(Category::count);

constexpr std::size_t Index(Category category)
{
    return static_cast<std::size_t>(category);
}

constexpr std::array<const wchar_t*, categoryCount> categoryKeys{
    L"Normal", L"Perk", L"Skill", L"SPECIAL", L"Reputation", L"Barter", L"Repair", L"Goodbye",
    L"Caravan", L"Gambling", L"Medical", L"Crafting", L"Appearance"
};

constexpr std::array<const char*, categoryCount> fallbackPaths{
    "interface\\DialogueIcons\\normal.dds",
    "interface\\DialogueIcons\\perk.dds",
    "interface\\DialogueIcons\\skill.dds",
    "interface\\DialogueIcons\\special.dds",
    "interface\\DialogueIcons\\reputation.dds",
    "interface\\DialogueIcons\\barter.dds",
    "interface\\DialogueIcons\\repair.dds",
    "interface\\DialogueIcons\\goodbye.dds",
    "interface\\DialogueIcons\\caravan.dds",
    "interface\\DialogueIcons\\gambling.dds",
    "interface\\DialogueIcons\\medical.dds",
    "interface\\DialogueIcons\\crafting.dds",
    "interface\\DialogueIcons\\appearance.dds"
};

constexpr const char* skillTextures[]{
    "interface\\DialogueIcons\\skills\\barter.dds",
    "interface\\DialogueIcons\\skills\\big_guns.dds",
    "interface\\DialogueIcons\\skills\\energy_weapons.dds",
    "interface\\DialogueIcons\\skills\\explosives.dds",
    "interface\\DialogueIcons\\skills\\lockpick.dds",
    "interface\\DialogueIcons\\skills\\medicine.dds",
    "interface\\DialogueIcons\\skills\\melee_weapons.dds",
    "interface\\DialogueIcons\\skills\\repair.dds",
    "interface\\DialogueIcons\\skills\\science.dds",
    "interface\\DialogueIcons\\skills\\guns.dds",
    "interface\\DialogueIcons\\skills\\sneak.dds",
    "interface\\DialogueIcons\\skills\\speech.dds",
    "interface\\DialogueIcons\\skills\\survival.dds",
    "interface\\DialogueIcons\\skills\\unarmed.dds"
};

constexpr const char* specialTextures[]{
    "interface\\DialogueIcons\\special\\strength.dds",
    "interface\\DialogueIcons\\special\\perception.dds",
    "interface\\DialogueIcons\\special\\endurance.dds",
    "interface\\DialogueIcons\\special\\charisma.dds",
    "interface\\DialogueIcons\\special\\intelligence.dds",
    "interface\\DialogueIcons\\special\\agility.dds",
    "interface\\DialogueIcons\\special\\luck.dds"
};

constexpr const char* StockCheckTexture(Category category, std::uint32_t formId)
{
    // ActorValueInfo::GetActorValueFormID numbers SPECIAL and skills from 1000 and 1200.
    if (category == Category::skill && formId >= 1200 && formId < 1200 + std::size(skillTextures))
        return skillTextures[formId - 1200];
    if (category == Category::special && formId >= 1000 && formId < 1000 + std::size(specialTextures))
        return specialTextures[formId - 1000];
    return nullptr;
}

struct Choice {
    Category category = Category::normal;
    const char* texture = nullptr;
};

inline const char* DisplayTexture(Choice choice, const std::array<bool, categoryCount>& enabled)
{
    if (!enabled[Index(choice.category)])
        choice = {};
    if (!enabled[Index(choice.category)])
        return nullptr;
    return choice.texture ? choice.texture : fallbackPaths[Index(choice.category)];
}

// CTDA stores the function index without the 0x1000 command opcode base.
constexpr bool IsReputationCondition(std::uint16_t function)
{
    return function >= 0x23D && function <= 0x23F;
}

constexpr bool IsMedicalTopic(std::uint32_t topicId, bool hasResultScript)
{
    switch (topicId) {
    case 0x01DCEE: // DoctorMedical
    case 0x0963C4: // DoctorAddiction
    case 0x0BE414: // DoctorRadiation
        return true;
    case 0x02284E: // DoctorMedical33YES
    case 0x02284F: // DoctorMedical66YES
    case 0x022853: // DoctorMedical99YES
    case 0x0963C2: // DoctorAddictionYES
    case 0x0BE413: // DoctorRadiationYES
        // These topics also have scriptless replies for players who cannot pay.
        return hasResultScript;
    default:
        return false;
    }
}

constexpr std::uint32_t LocalFormId(std::uint32_t formId)
{
    return formId & 0x00FFFFFF;
}

constexpr bool PluginNameEquals(std::string_view name, std::string_view expected)
{
    const auto lower = [](char ch) { return ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch; };
    if (name.size() != expected.size())
        return false;
    for (std::size_t i = 0; i < name.size(); ++i)
        if (lower(name[i]) != lower(expected[i]))
            return false;
    return true;
}

template<class PluginName>
bool IsMedicalDialogue(std::uint32_t topicId, std::uint32_t infoId,
                       bool hasResultScript, PluginName pluginName)
{
    if (IsMedicalTopic(topicId, hasResultScript))
        return true;
    if (!hasResultScript)
        return false;

    switch (infoId) {
    case 0x107016: // Argyll, first radiation treatment offer
    case 0x10B96A: // Argyll, alternate radiation treatment offer
    case 0x128FE1: // Alex Richards
    case 0x14CCAD: // Dr. Usanagi
        return true;
    }
    return (LocalFormId(topicId) == 0x0090EC &&
            PluginNameEquals(pluginName(topicId), "TaleOfTwoWastelands.esm")) ||
           (LocalFormId(infoId) == 0x0106DD &&
            PluginNameEquals(pluginName(infoId), "HonestHearts.esm")); // Daniel
}

struct ScriptService {
    Category category;
    bool valid;
};

inline ScriptService ClassifyScript(std::span<const std::uint8_t> code)
{
    constexpr std::uint16_t referenceCommand = 0x001C;
    constexpr std::uint16_t showBarterMenu = 0x1173;
    constexpr std::uint16_t showRepairMenu = 0x117A;
    constexpr std::uint16_t showBarberMenu = 0x11F1;
    constexpr std::uint16_t showPlasticSurgeonMenu = 0x11F2;
    constexpr std::uint16_t showRecipeMenu = 0x1250;
    constexpr std::uint16_t showCaravanMenu = 0x125A;
    constexpr std::uint16_t showSlotMachineMenu = 0x1251;
    constexpr std::uint16_t showRouletteMenuParams = 0x1256;
    const auto read16 = [](std::span<const std::uint8_t> bytes) {
        return static_cast<std::uint16_t>(bytes[0] | (bytes[1] << 8));
    };
    Category first = Category::normal;
    while (!code.empty()) {
        if (code.size() < 4)
            return {Category::normal, false};
        if (read16(code) == referenceCommand) {
            // The prefix and reference index precede a normal command header.
            code = code.subspan(4);
            if (code.size() < 4 || read16(code) == referenceCommand)
                return {Category::normal, false};
        }
        const auto opcode = read16(code);
        const auto length = read16(code.subspan(2));
        code = code.subspan(4);
        if (length > code.size())
            return {Category::normal, false};
        if (first == Category::normal) {
            if (opcode == showBarterMenu)
                first = Category::barter;
            else if (opcode == showRepairMenu)
                first = Category::repair;
            else if (opcode == showCaravanMenu)
                first = Category::caravan;
            else if (opcode == showRecipeMenu)
                first = Category::crafting;
            else if (opcode == showBarberMenu || opcode == showPlasticSurgeonMenu)
                first = Category::appearance;
            // Slots, blackjack, roulette, and their parameterized variants.
            else if (opcode >= showSlotMachineMenu && opcode <= showRouletteMenuParams)
                first = Category::gambling;
        }
        code = code.subspan(length);
    }
    return {first, true};
}
}
