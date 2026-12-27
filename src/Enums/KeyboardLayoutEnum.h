#ifndef KEYBOARD_LAYOUT_ENUM_H
#define KEYBOARD_LAYOUT_ENUM_H

#include <utility>
#include <string>
#include <iterator>
#include <vector>
#include <Services/UsbService.h>

enum class KeyboardLayoutEnum {
    EnglishUS,
    EnglishUK,
    FrenchFR,
    GermanDE,
    SpanishES,
    ItalianIT,
    PortuguesePT,
    PortugueseBR,
    SwedishSE,
    DanishDK,
    HungarianHU,
    None 
};

class KeyboardLayoutMapper {
public:
    // Keep the existing alphabetical menu order without a heap-allocated tree.
    inline static constexpr std::pair<const char*, const uint8_t*> layoutMap[] = {
        {"Danish (DK)", KeyboardLayout_da_DK},
        {"English (UK)", KeyboardLayout_en_UK},
        {"English (US)", KeyboardLayout_en_US},
        {"French (FR)", KeyboardLayout_fr_FR},
        {"German (DE)", KeyboardLayout_de_DE},
        {"Hungarian (HU)", KeyboardLayout_hu_HU},
        {"Italian (IT)", KeyboardLayout_it_IT},
        {"Portuguese (BR)", KeyboardLayout_pt_BR},
        {"Portuguese (PT)", KeyboardLayout_pt_PT},
        {"Spanish (ES)", KeyboardLayout_es_ES},
        {"Swedish (SE)", KeyboardLayout_sv_SE},
    };

    static const uint8_t* findLayout(const std::string& name) {
        for (const auto& item : layoutMap)
            if (name == item.first) return item.second;
        return nullptr;
    }

    static bool isKnown(const std::string& name) { return findLayout(name) != nullptr; }

    static const uint8_t* toLayout(const std::string& name) {
        const auto* layout = findLayout(name);
        return layout ? layout : KeyboardLayout_en_US;
    }

    static std::vector<std::string> getAllLayoutNames() {
        std::vector<std::string> names;
        names.reserve(std::size(layoutMap));
        for (const auto& pair : layoutMap) {
            names.emplace_back(pair.first);
        }
        return names;
    }
};

#endif // KEYBOARD_LAYOUT_ENUM_H
