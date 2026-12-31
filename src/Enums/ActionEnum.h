#ifndef ACTION_ENUM_H
#define ACTION_ENUM_H
#include <vector>
#include <string>

enum class ActionEnum {
    None = -1,

    // File-related actions
    OpenVault,
    CreateVault,
    CloseVault,
    LoadSdVault,
    LoadNvsVault,

    // Entry-related actions
    SelectEntry,
    CreateEntry,
    DeleteEntry,

    // Field-related actions
    SelectField,
    UpdateField,

    // App-level actions
    SendToUsb,
    SendWithEnter,
    ShowHelp,
    UpdateSettings
};

class ActionEnumMapper {
public:
    static std::string toString(ActionEnum action) {
        switch (action) {
            case ActionEnum::None: return "None";
            case ActionEnum::OpenVault: return "Open SD Vault";
            case ActionEnum::CreateVault: return "Create Vault";
            case ActionEnum::CloseVault: return "Close Vault";
            case ActionEnum::LoadSdVault: return "SD Vault";
            case ActionEnum::LoadNvsVault: return "NVS Vault";
            case ActionEnum::SelectEntry: return "My Passwords";
            case ActionEnum::CreateEntry: return "New Password";
            case ActionEnum::DeleteEntry: return "Del Password";
            case ActionEnum::SelectField: return "Select Field";
            case ActionEnum::UpdateField: return "Update Field";
            case ActionEnum::SendToUsb: return "Send to USB";
            case ActionEnum::SendWithEnter: return "Send + Enter";
            case ActionEnum::ShowHelp: return "Show Help";
            case ActionEnum::UpdateSettings: return "Settings";
        }
        return "Unknown Action";
    }

    static std::vector<std::string> getActionNames(const std::vector<ActionEnum>& actions) {
        std::vector<std::string> actionNames;
        actionNames.reserve(actions.size());
        for (const auto& action : actions) {
            actionNames.push_back(toString(action));
        }
        return actionNames;
    }
};

#endif // ACTION_ENUM_H
