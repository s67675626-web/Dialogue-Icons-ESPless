#pragma once

#include "classification.hpp"
#include "game.hpp"

#include <vector>

namespace game {
struct TopicInfo;
struct TESFile;

// Only one private reader lives in a list build. The game retains its own
// file cursor, shared result Script objects, and cached current INFO.
class ResultScriptReader {
public:
    ResultScriptReader() = default;
    ResultScriptReader(const ResultScriptReader&) = delete;
    ResultScriptReader& operator=(const ResultScriptReader&) = delete;

    ~ResultScriptReader() { Close(); }

    icons::ScriptService Service(const TopicInfo* info, std::uint32_t offset,
                                 std::uint32_t formId, unsigned& reads)
    {
        const auto* source = Method<0x484E60, TESFile*>(info, -1);
        auto* file = Open(source);
        if (!file)
            return {icons::Category::normal, false};

        ++reads;
        constexpr auto infoType = 70;
        if (!Method<0x4723A0, bool>(file, offset) ||
            Method<0x472660, std::uint8_t>(file) != infoType ||
            (Field<std::uint32_t>(file, 0x24C) & 0x00FFFFFF) != (formId & 0x00FFFFFF))
            return {icons::Category::normal, false};

        return ReadChunks(file);
    }

    void Close()
    {
        if (file_) {
            Method<0x4709F0, void>(file_);
            file_ = nullptr;
        }
        source_ = nullptr;
    }

private:
    TESFile* Open(const TESFile* source)
    {
        if (source == source_)
            return file_;
        Close();
        source_ = source;
        if (!source)
            return nullptr;

        constexpr int readOnly = 0;
        const auto* path = reinterpret_cast<const char*>(source) + 0x124;
        const auto* name = reinterpret_cast<const char*>(source) + 0x20;
        auto* fresh = Method<0x470710, TESFile*>(reinterpret_cast<TESFile*>(storage_),
                                                 path, name, readOnly);
        if (Method<0x470C70, bool>(fresh, readOnly, false)) {
            file_ = fresh;
        } else {
            Method<0x4709F0, void>(fresh);
        }
        return file_;
    }

    icons::ScriptService ReadChunks(TESFile* file)
    {
        constexpr std::uint32_t scda = 0x41444353;
        constexpr std::uint32_t next = 0x5458454E;
        constexpr std::uint32_t maxBytecode = 1u << 20;
        unsigned separators = 0;
        bool valid = true;
        do {
            const auto tag = Method<0x4726B0, std::uint32_t>(file);
            if (!tag || (tag == next && ++separators > 1))
                break;
            if (tag != scda)
                continue;
            const auto size = Method<0x401660, std::uint32_t>(file);
            if (!size)
                continue;
            if (size > maxBytecode)
                return {icons::Category::normal, false};
            bytecode_.resize(size);
            if (!Method<0x472890, bool>(file, bytecode_.data(), size))
                return {icons::Category::normal, false};

            const auto service = icons::ClassifyScript(bytecode_);
            if (service.valid && service.category != icons::Category::normal)
                return service;
            valid = valid && service.valid;
        } while (Method<0x4726F0, std::uint8_t>(file));
        return {icons::Category::normal, valid};
    }

    alignas(4) std::byte storage_[0x42C];
    const TESFile* source_ = nullptr;
    TESFile* file_ = nullptr;
    std::vector<std::uint8_t> bytecode_;
};
}
