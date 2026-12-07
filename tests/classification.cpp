#include "../source/classification.hpp"
#include "../source/game.hpp"
#include "../source/perk_icons.hpp"

#include <cassert>
#include <cstring>

int main()
{
    using icons::Category;
    using icons::ClassifyScript;

    // SCDA from TTW Moira's barter and repair options.
    constexpr std::uint8_t barter[]{0x73, 0x11, 7, 0, 1, 0, 0x6E, 0x1E, 0, 0, 0};
    constexpr std::uint8_t repair[]{0x7A, 0x11, 0, 0};
    constexpr std::uint8_t referenceRepair[]{0x1C, 0, 1, 0, 0x7A, 0x11, 0, 0};
    constexpr std::uint8_t embeddedBytes[]{0x15, 0, 4, 0, 0x73, 0x11, 0x7A, 0x11};
    constexpr std::uint8_t twoCommands[]{0x7A, 0x11, 0, 0, 0x73, 0x11, 0, 0};
    constexpr std::uint8_t truncatedReference[]{0x1C, 0, 1, 0, 0x7A};
    constexpr std::uint8_t truncatedPayload[]{0x73, 0x11, 4, 0, 0};
    // The active TTW base records for Trudy's reputation-gated trade and Ringo's opening hand.
    constexpr std::uint8_t trudy[]{0x73, 0x11, 7, 0, 1, 0, 0x6E, 75, 0, 0, 0};
    constexpr std::uint8_t ringo[]{0x5A, 0x12, 0x13, 0, 3, 0, 0x72, 1, 0, 0x6E, 0, 0,
                                  0, 0, 0x7A, 0, 0, 0, 0, 0, 0, 0xD0, 0x3F};
    // Veronica's workbench and Jericho's campfire have the same command layout.
    constexpr std::uint8_t recipe[]{0x1C, 0, 1, 0, 0x50, 0x12, 5, 0, 1, 0, 0x72, 2, 0};
    constexpr std::uint8_t sergio[]{0xF1, 0x11, 0, 0};
    constexpr std::uint8_t pinkerton[]{0xF2, 0x11, 0, 0};
    assert(ClassifyScript(barter).valid && ClassifyScript(barter).category == Category::barter);
    assert(ClassifyScript(repair).valid && ClassifyScript(repair).category == Category::repair);
    assert(ClassifyScript(referenceRepair).valid && ClassifyScript(referenceRepair).category == Category::repair);
    assert(ClassifyScript(embeddedBytes).valid && ClassifyScript(embeddedBytes).category == Category::normal);
    assert(ClassifyScript(twoCommands).valid && ClassifyScript(twoCommands).category == Category::repair);
    assert(ClassifyScript(trudy).category == Category::barter);
    assert(ClassifyScript(ringo).category == Category::caravan);
    assert(ClassifyScript(recipe).category == Category::crafting);
    assert(ClassifyScript(sergio).category == Category::appearance);
    assert(ClassifyScript(pinkerton).category == Category::appearance);
    for (std::uint8_t opcode = 0x51; opcode <= 0x56; ++opcode) {
        const std::uint8_t command[]{opcode, 0x12, 0, 0};
        assert(ClassifyScript(command).category == Category::gambling);
    }
    assert(!ClassifyScript(truncatedReference).valid);
    assert(!ClassifyScript(truncatedPayload).valid);
    assert(!ClassifyScript(std::span(repair).first(3)).valid);
    assert(ClassifyScript({}).valid && ClassifyScript({}).category == Category::normal);

    static_assert(icons::IsReputationCondition(0x23D));
    static_assert(icons::IsReputationCondition(0x23E));
    static_assert(icons::IsReputationCondition(0x23F));
    static_assert(!icons::IsReputationCondition(71)); // GetInFaction
    static_assert(icons::IsMedicalTopic(0x01DCEE, false)); // Doc Mitchell's request has no SCDA.
    static_assert(icons::IsMedicalTopic(0x0963C4, false));
    static_assert(icons::IsMedicalTopic(0x0BE414, false));
    static_assert(icons::IsMedicalTopic(0x02284E, true));
    static_assert(!icons::IsMedicalTopic(0x02284E, false));
    static_assert(!icons::IsMedicalTopic(0x0104C30, true)); // Trudy's shop
    const auto noExtraMaster = [](std::uint32_t) { return ""; };
    assert(icons::IsMedicalDialogue(0x01DCEE, 0x1560F0, false, noExtraMaster)); // Doc Mitchell
    assert(icons::IsMedicalDialogue(0x01DCEE, 0x0603C070, false, noExtraMaster)); // Capital Wasteland INFO, shared topic
    assert(!icons::IsMedicalDialogue(0x02284E, 0x0377FE, false, noExtraMaster)); // Cannot pay
    assert(icons::IsMedicalDialogue(0x14CC9F, 0x14CCAD, true, noExtraMaster)); // Dr. Usanagi
    const auto modNames = [](std::uint32_t formId) {
        if ((formId >> 24) == 0x2A)
            return "taleoftwowastelands.esm";
        if ((formId >> 24) == 0x11)
            return "HonestHearts.esm";
        return "Other.esp";
    };
    assert(icons::IsMedicalDialogue(0x2A0090EC, 0x2A0090ED, true, modNames));
    assert(!icons::IsMedicalDialogue(0x190090EC, 0x190090ED, true, modNames));
    assert(!icons::IsMedicalDialogue(0x2A0090EC, 0x2A0090ED, false, modNames));
    assert(!icons::IsMedicalDialogue(0x2A0090EC, 0x2A0090ED, true, noExtraMaster));
    assert(icons::IsMedicalDialogue(0x110106BD, 0x110106DD, true, modNames)); // Daniel
    assert(!icons::IsMedicalDialogue(0x2A0106BD, 0x2A0106DD, true, modNames));
    const auto swappedModNames = [](std::uint32_t formId) {
        if ((formId >> 24) == 0x11)
            return "TaleOfTwoWastelands.esm";
        if ((formId >> 24) == 0x2A)
            return "honesthearts.esm";
        return "Other.esp";
    };
    assert(icons::IsMedicalDialogue(0x110090EC, 0x110090ED, true, swappedModNames));
    assert(icons::IsMedicalDialogue(0x2A0106BD, 0x2A0106DD, true, swappedModNames));
    assert(!icons::IsMedicalDialogue(0x2A0090EC, 0x2A0090ED, true, swappedModNames));
    assert(!icons::IsMedicalDialogue(0x110106BD, 0x110106DD, true, swappedModNames));
    assert(std::strstr(icons::StockCheckTexture(Category::skill, 1211), "speech.dds"));
    assert(std::strstr(icons::StockCheckTexture(Category::skill, 1200), "skills\\barter.dds"));
    assert(std::strstr(icons::StockCheckTexture(Category::special, 1006), "luck.dds"));
    assert(!icons::StockCheckTexture(Category::skill, 1214));
    assert(!icons::StockCheckTexture(Category::special, 999));

    std::array<bool, icons::categoryCount> enabled;
    enabled.fill(true);
    const icons::Choice choice{Category::perk, "perk.dds"};
    assert(std::strcmp(icons::DisplayTexture(choice, enabled), "perk.dds") == 0);
    enabled[icons::Index(Category::perk)] = false;
    assert(std::strstr(icons::DisplayTexture(choice, enabled), "normal.dds"));
    enabled[icons::Index(Category::normal)] = false;
    assert(!icons::DisplayTexture(choice, enabled));

    const std::string_view ladyKiller = "interface\\DialogueIcons\\perks\\FalloutNV.esm\\094EB9.dds";
    const std::string_view blackWidow = "interface\\DialogueIcons\\perks\\FalloutNV.esm\\094EB8.dds";
    const std::string_view dlcPerk = "interface\\DialogueIcons\\perks\\HonestHearts.esm\\00F67B.dds";
    const char recordArt[] = "interface\\icons\\perk_lady_killer.dds";
    const auto exists = [&](std::string_view path) {
        return path == ladyKiller || path == blackWidow || path == recordArt;
    };
    assert(icons::FindPerkTexture("FalloutNV.esm", 0x00094EB9, recordArt, exists) == ladyKiller);
    assert(icons::FindPerkTexture("FalloutNV.esm", 0x00094EB8, nullptr, exists) == blackWidow);
    assert(icons::FindPerkTexture("FalloutNV.esm", 0x2A094EB9, nullptr, exists) == ladyKiller);
    assert(icons::FindPerkTexture("Other.esp", 0x2A094EB9, recordArt, exists) == recordArt);
    assert(icons::FindPerkTexture("Other.esp", 0x2A094EB9, "missing.dds", exists).empty());
    assert(icons::FindPerkTexture("FalloutNV.esm", 0xFF094EB9, nullptr, exists).empty());
    const auto hasDlcTexture = [&](std::string_view path) { return path == dlcPerk; };
    assert(icons::FindPerkTexture("HonestHearts.esm", 0x0200F67B, nullptr, hasDlcTexture) == dlcPerk);
    assert(icons::FindPerkTexture("HonestHearts.esm", 0x2A00F67B, nullptr, hasDlcTexture) == dlcPerk);
    assert(icons::FindPerkTexture("TaleOfTwoWastelands.esm", 0x2A00F67B, nullptr, hasDlcTexture).empty());
    enabled.fill(true);
    assert(std::strcmp(icons::DisplayTexture({Category::perk}, enabled),
                       "interface\\DialogueIcons\\perk.dds") == 0);

    using game::DialogueWrapLayout;
    using game::TileValue;
    using game::WrapLayout;
    const TileValue rowWidth{game::width, nullptr, 680.0f, nullptr, nullptr};
    const TileValue stockX{game::x, nullptr, 25.0f, nullptr, nullptr};
    const TileValue stockWrap{game::wrapWidth, nullptr, 640.0f, nullptr, nullptr};
    assert(DialogueWrapLayout(stockX, stockWrap, &rowWidth, 24.0f, false) == WrapLayout::independent);
    for (const float x : {7.0f, 37.0f}) { // VUI+ and VUIE with numbering off and on
        const TileValue labelX{game::x, nullptr, x, nullptr, nullptr};
        const game::TileRefAction subtractX{{game::refActionVtable, game::subtract, nullptr}, &labelX};
        const TileValue wrap{game::wrapWidth, nullptr, 680.0f - x - 17.0f, nullptr, &subtractX.action};
        assert(DialogueWrapLayout(labelX, wrap, &rowWidth, 24.0f, false) == WrapLayout::followsX);
        assert(DialogueWrapLayout(stockX, wrap, &rowWidth, 24.0f, false) == WrapLayout::unsupported);
    }
    const TileValue narrowWrap{game::wrapWidth, nullptr, 60.0f, nullptr, nullptr};
    assert(DialogueWrapLayout(stockX, narrowWrap, &rowWidth, 24.0f, false) == WrapLayout::unsupported);
    assert(DialogueWrapLayout(stockX, stockWrap, nullptr, 24.0f, true) == WrapLayout::followsX);
}
