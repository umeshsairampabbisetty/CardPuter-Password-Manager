#ifndef ICON_ENUM_H
#define ICON_ENUM_H

#include <string>
#include <vector>

enum class IconEnum {
    None,
    CreateVault,
    LoadVault,
    SdCard,
    Settings,
    AddEntry,
    SelectEntry,
    DeleteEntry,
};

class IconEnumMapper {
public:
    static std::string toString(IconEnum icon) {
        switch (icon) {
            case IconEnum::None: return "None";
            case IconEnum::CreateVault: return "Create Vault";
            case IconEnum::LoadVault: return "Load Vault";
            case IconEnum::SdCard: return "Load File";
            case IconEnum::Settings: return "Settings";
            case IconEnum::AddEntry: return "New Password";
            case IconEnum::SelectEntry: return "My Passwords";
            case IconEnum::DeleteEntry: return "Del Password";
        }
        return "Unknown Icon";
    }

    static std::vector<std::string> getIconNames(const std::vector<IconEnum>& icons) {
        std::vector<std::string> iconNames;
        iconNames.reserve(icons.size());
        for (const auto& icon : icons) {
            iconNames.push_back(toString(icon));
        }
        return iconNames;
    }
};

#endif // ICON_ENUM_H
