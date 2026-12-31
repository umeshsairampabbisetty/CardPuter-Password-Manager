#ifdef K132_BLE_PREVIEW
#include <Services/BleOutput.h>
#include <Services/OutputLight.h>
#endif
#include "UtilityController.h"
#include <algorithm>

namespace {
const std::vector<std::string> brightnessValues = {"20", "60", "100", "140", "160", "200", "240"};
}

UtilityController::UtilityController(IView& display,
                                     IInput& input,
                                     HorizontalSelector& horizontalSelector,
                                     VerticalSelector& verticalSelector,
                                     FieldEditorSelector& fieldEditorSelector,
                                     StringPromptSelector& stringPromptSelector,
                                     ConfirmationSelector& confirmationSelector,
                                     UsbService& usbService,
                                     LedService& ledService,
                                     NvsService& nvsService,
                                     SdService& sdService,
                                     TimeTransformer& timeTransformer)
    : display(display),
      input(input),
      horizontalSelector(horizontalSelector),
      verticalSelector(verticalSelector),
      fieldEditorSelector(fieldEditorSelector),
      stringPromptSelector(stringPromptSelector),
      confirmationSelector(confirmationSelector),
      usbService(usbService),
      ledService(ledService),
      nvsService(nvsService),
      sdService(sdService),
      timeTransformer(timeTransformer) {}

void UtilityController::handleWelcome() {
    auto brightness = globalState.getSelectedScreenBrightness();
    display.welcome(brightness);
    input.waitPress();
    display.setBrightness(brightness);
}

bool UtilityController::handleUsbTyping(const std::string& text, bool appendEnter) {
    if (globalState.getVaultIsLocked()) return false;
#ifdef K132_BLE_PREVIEW
    if (BleOutput::selected()) {
        const auto generation = BleOutput::epoch();
        if (!BleOutput::online()) {
            display.subMessage("BLE offline - Settings", 1800);
            return false;
        }
        if (globalState.getSelectedKeyboardLayout() != "English (US)") {
            display.subMessage("BLE needs US layout", 1800);
            return false;
        }
        if (!confirmationSelector.select(BleOutput::host(), appendEnter ? "Type + Enter via BLE?" : "Type via BLE now?") ||
            globalState.getVaultIsLocked()) return false;
        if (generation != BleOutput::epoch() || !BleOutput::online()) {
            display.subMessage("Link changed - retry", 1500);
            return false;
        }
        const bool sent = BleOutput::send(text, KeyboardLayout_en_US, appendEnter, generation);
        display.subMessage(sent ? "BLE reports queued" : "Stopped - check host", 1500);
        return sent;
    }
#endif
    if (!usbService.begin()) {
        display.subMessage("USB start failed", 1800);
        return false;
    }
    display.subMessage("Sending over USB", 0);
    const auto result = usbService.sendString(text, appendEnter);
    switch (result) {
        case UsbService::Result::Sent:
            display.subMessage("USB reports sent", 700);
            return true;
        case UsbService::Result::NotReady: {
            display.subMessage("Checking USB", 0);
            // Never carry a send across a host change. Even a successful
            // recovery requires the user to focus the target and send again.
            using Link = UsbService::Link;
            switch (usbService.retryConnection()) {
                case Link::Ready:     display.subMessage("USB ready - retry", 1800); break;
                case Link::Suspended: display.subMessage("USB paused", 1800); break;
                case Link::Busy:      display.subMessage("USB busy - retry", 1800); break;
                case Link::NoHost:    display.subMessage("USB host not ready", 1800); break;
                case Link::Failed:    display.subMessage("USB retry failed", 1800); break;
            }
            break;
        }
        case UsbService::Result::Unsupported:
            display.subMessage("Unsupported character", 1800);
            break;
        case UsbService::Result::Interrupted:
            display.subMessage("Stopped - check field", 2000);
            break;
        case UsbService::Result::Empty:
            display.subMessage("Empty field", 1200);
            break;
    }
    return false;
}

bool UtilityController::saveSetting(const std::string& key, const std::string& value) {
    if (nvsService.saveString(key, value)) return true;
    display.subMessage("Setting not saved", 1600);
    return false;
}

bool UtilityController::chooseKeyboardLayout() {
    auto layouts = KeyboardLayoutMapper::getAllLayoutNames();
    const auto& current = globalState.getSelectedKeyboardLayout();
    const auto first = std::find(layouts.begin(), layouts.end(),
                                 current.empty() ? "English (US)" : current);
    if (first != layouts.end()) std::rotate(layouts.begin(), first, layouts.end());
    const int choice = horizontalSelector.select("USB keyboard", layouts,
                                                  "Match host layout", "OK to select");
    if (choice < 0 || static_cast<size_t>(choice) >= layouts.size()) return false;
    const auto& name = layouts[choice];
    if (!saveSetting(globalState.getNvsKeyboardLayout(), name)) return false;
    usbService.setLayout(KeyboardLayoutMapper::toLayout(name));
    globalState.setSelectedKeyboardLayout(name);
    return true;
}

bool UtilityController::handleKeyboardInitialization() {
    return !globalState.getSelectedKeyboardLayout().empty() || chooseKeyboardLayout();
}

void UtilityController::choosePasswordMask() {
    std::vector<std::string> choices;
    for (const auto& mode : passwordMasks) choices.emplace_back(mode.label);
    const auto& current = globalState.getPasswordMask();
    std::rotate(choices.begin(), std::find(choices.begin(), choices.end(), current.label), choices.end());
    const int index = horizontalSelector.select("Password mask", choices,
        "Saved password reveal", "OK selects, G0 backs");
    if (index <= 0 || static_cast<size_t>(index) >= choices.size()) return;
    for (const auto& mode : passwordMasks) {
        if (choices[index] != mode.label) continue;
        if (!mode.hideSaved() && !confirmationSelector.select(
            mode.hideMaster ? "Saved passwords" : "Includes master!",
            mode.hideMaster ? "Show saved passwords?" : "Show ALL passwords?")) return;
        if (!saveSetting(PasswordMask::key, mode.id)) return;
        globalState.setPasswordMask(mode.id);
        return;
    }
}

void UtilityController::handleLoadNvs() {
#ifdef K132_BLE_PREVIEW
    // Apply the saved mode before the first status update, including Off.
    OutputLight::level = OutputLight::decode(nvsService.getString(OutputLight::key));
    BleOutput::poll();
#endif
    globalState.setPasswordMask(nvsService.getString(PasswordMask::key));
    const auto savedLayout = nvsService.getString(globalState.getNvsKeyboardLayout());
    if (KeyboardLayoutMapper::isKnown(savedLayout)) {
        globalState.setSelectedKeyboardLayout(savedLayout);
        usbService.setLayout(KeyboardLayoutMapper::toLayout(savedLayout));
    } else {
        // The user must choose a host layout before the first send.
        globalState.setSelectedKeyboardLayout("");
        usbService.setLayout(nullptr);
    }

    // Brightness
    std::string savedBrightness = nvsService.getString(globalState.getNvsScreenBrightness());
    if (std::find(brightnessValues.begin(), brightnessValues.end(), savedBrightness) != brightnessValues.end()) {
        uint8_t brightness = std::stoi(savedBrightness);
        globalState.setSelectedScreenBrightness(brightness);
        display.setBrightness(brightness);
    }

    // Screen off
    std::string savedScreenTimeout = nvsService.getString(globalState.getNvsInactivityScreenTimeout());
    if (!savedScreenTimeout.empty()) {
        uint32_t screenTimeout = timeTransformer.toMilliseconds(savedScreenTimeout);
        if (screenTimeout > 0) {
            globalState.setInactivityScreenTimeout(screenTimeout);
        }
    }

    // Vault lock
    std::string savedLockTimeout = nvsService.getString(globalState.getNvsInactivityLockTimeout());
    if (!savedLockTimeout.empty()) {
        uint32_t lockTimeout = timeTransformer.toMilliseconds(savedLockTimeout);
        if (lockTimeout > 0) {
            globalState.setInactivityLockTimeout(lockTimeout);
        }
    }
}

bool UtilityController::handleGeneralSettings() {
    const auto& timeLabels = timeTransformer.getAllTimeLabels();
    const auto& timeValues = timeTransformer.getAllTimeValues();
    std::vector<std::string> settingLabels = {"Keyboard", "USB test", "Editor test", "Brightness", "Screen off", "Vault lock", "Pass mask"};
    auto selectedLayout = globalState.getSelectedKeyboardLayout();
    if (selectedLayout.empty()) selectedLayout = "Choose...";
    auto selectedScreenOffTime = timeTransformer.toLabel(globalState.getInactivityScreenTimeout());
    auto selectedLockCloseTime = timeTransformer.toLabel(globalState.getInactivityLockTimeout());
    std::vector<std::string> settings = {
        selectedLayout,
        "Type sample",
        "Try caret",
        std::to_string(globalState.getSelectedScreenBrightness()),
        selectedScreenOffTime, 
        selectedLockCloseTime,
        globalState.getPasswordMask().label
    };

#ifdef K132_BLE_PREVIEW
    settingLabels.push_back("Output");
    settings.emplace_back();
    settingLabels.push_back("BLE devices");
    settings.emplace_back("View / forget");
    settingLabels.push_back("LED level");
    settings.emplace_back(OutputLight::labels[OutputLight::level]);
#endif
    while (true) {
#ifdef K132_BLE_PREVIEW
        settings[7] = BleOutput::selected() ? "Bluetooth" : "USB";
        settingLabels[1] = BleOutput::selected() ? "BLE test" : "USB test";
#endif
        if (globalState.getVaultIsLocked()) return false;
        auto verticalIndex = verticalSelector.select("Settings", settings, true, false, settingLabels, {});
        int selectedIndex;
        if (verticalIndex == -1) {
            return false;
        }

        auto selectedSetting =  settingLabels[verticalIndex];

        if (selectedSetting == "Keyboard") {
            if (chooseKeyboardLayout()) settings[0] = globalState.getSelectedKeyboardLayout();
#ifdef K132_BLE_PREVIEW
        } else if (selectedSetting == "LED level") {
            std::vector<std::string> levels;
            for (auto label : OutputLight::labels) levels.emplace_back(label);
            std::rotate(levels.begin(), levels.begin()+OutputLight::level, levels.end());
            const int choice = horizontalSelector.select("LED brightness", levels,
                "Status LED only", "OK saves, G0 backs");
            if (choice <= 0 || size_t(choice) >= levels.size()) continue;
            if (!saveSetting(OutputLight::key, levels[choice])) continue;
            OutputLight::level = OutputLight::decode(levels[choice]);
            settings[verticalIndex] = levels[choice];
            BleOutput::poll();
        } else if (selectedSetting == "Output") {
            if (BleOutput::selected()) {
                if (confirmationSelector.select("Output", "Switch to USB?")) BleOutput::useUsb();
            } else if (globalState.getSelectedKeyboardLayout() != "English (US)") {
                display.subMessage("Select English (US)", 1800);
            } else if (confirmationSelector.select("Bluetooth", "Start pairing?")) {
                const bool paired = BleOutput::pair(input);
                display.subMessage(paired ? "BLE selected" : "USB selected", 1300);
            }
        } else if (selectedSetting == "BLE devices") {
            if (BleOutput::selected()) {
                display.subMessage("Select USB first", 1600);
                continue;
            }
            std::vector<std::string> names;
            if (!BleOutput::devices(names)) display.subMessage("BLE unavailable", 1600);
            else if (names.empty()) display.subMessage("No saved hosts", 1400);
            else {
                const int i = verticalSelector.select("Saved BLE hosts", names, true, false, {}, {});
                if (i >= 0 && size_t(i) < names.size() &&
                    confirmationSelector.select(names[i], "Forget this host?")) {
                    display.subMessage(BleOutput::forget(names[i]) ? "Host forgotten" : "Forget failed", 1600);
                }
            }
        } else if (selectedSetting == "BLE test") {
            handleUsbTyping("BbZzCcMm%5@#\"?");
#endif
        } else if (selectedSetting == "USB test") {
            if (!handleKeyboardInitialization()) continue;
            settings[0] = globalState.getSelectedKeyboardLayout();
            const std::string sample = "BbZzCcMm%5@#\"?";
            if (confirmationSelector.select(settings[0], "OK types " + sample)) {
                handleUsbTyping(sample);
            }
        } else if (selectedSetting == "Editor test") {
            // A disposable exercise. It never uses a vault or the USB service.
            const auto sample = stringPromptSelector.select(
                "Editor test", "Fn + Left x3, type u", "Cardpter", true, true, false, 0);
            if (!globalState.getVaultIsLocked() && !sample.empty()) {
                display.subMessage(sample == "Cardputer" ? "Correct!" : "Try again", 1500);
            }
        } else if (selectedSetting == "Pass mask") {
            choosePasswordMask();
            settings[verticalIndex] = globalState.getPasswordMask().label;
        } else if (selectedSetting == "Brightness") {
            selectedIndex = horizontalSelector.select("Screen Brightness", brightnessValues, "Choose brightness", "OK selects, G0 backs");
            if (selectedIndex < 0 || static_cast<size_t>(selectedIndex) >= brightnessValues.size()) continue;
            uint8_t brightness = std::stoi(brightnessValues[selectedIndex]);
            if (!saveSetting(globalState.getNvsScreenBrightness(), brightnessValues[selectedIndex])) continue;
            globalState.setSelectedScreenBrightness(brightness);
            display.setBrightness(brightness);
            settings[verticalIndex] = brightnessValues[selectedIndex];

        } else if (selectedSetting == "Screen off")  {
            selectedIndex = horizontalSelector.select("Screen Off", timeLabels, "Turn off inactivity", "OK selects, G0 backs");
            if (selectedIndex < 0 || static_cast<size_t>(selectedIndex) >= timeValues.size()) continue;
            if (!saveSetting(globalState.getNvsInactivityScreenTimeout(), timeLabels[selectedIndex])) continue;
            globalState.setInactivityScreenTimeout(timeValues[selectedIndex]);
            settings[verticalIndex] = timeLabels[selectedIndex];

        } else if (selectedSetting == "Vault lock") {
            selectedIndex = horizontalSelector.select("Vault Lock", timeLabels, "Lock vault inactivity", "OK selects, G0 backs");
            if (selectedIndex < 0 || static_cast<size_t>(selectedIndex) >= timeValues.size()) continue;
            if (!saveSetting(globalState.getNvsInactivityLockTimeout(), timeLabels[selectedIndex])) continue;
            globalState.setInactivityLockTimeout(timeValues[selectedIndex]);
            settings[verticalIndex] = timeLabels[selectedIndex];
        }
    }
}

void UtilityController::handleInactivity(bool wasOpen) {
    // Replace the last screen before waiting for a wake gesture.
    display.topBar("Inactivity", false, false);
    display.subMessage(wasOpen ? "Vault locked" : "Press any key", 0);
#ifdef K132_BLE_PREVIEW
    // Preserve the output indicator while waiting for wake.
    input.waitPress();
#else
    ledService.showLed();
    input.waitPress();
    ledService.clearLed();
#endif
    display.setBrightness(globalState.getSelectedScreenBrightness());
    display.subMessage(wasOpen ? "Vault locked" : "Idle timeout: menu", 1200);
    globalState.setVaultIsLocked(false);
}
