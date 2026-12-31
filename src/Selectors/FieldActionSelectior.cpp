#include "FieldActionSelector.h"
#include <Services/UsbService.h>
#ifdef K132_BLE_PREVIEW
#include <Services/BleOutput.h>
#endif

namespace {
uint32_t outputEpoch() {
#ifdef K132_BLE_PREVIEW
    if (BleOutput::selected()) return BleOutput::epoch();
#endif
    return UsbService::epoch();
}
}

FieldActionSelector::FieldActionSelector(IView& display, IInput& input, InactivityManager& inactivityManager)
    : display(display), input(input), inactivityManager(inactivityManager) {}

ActionEnum FieldActionSelector::select(const std::string& label, const std::string& value) {
    if (GlobalState::getInstance().getVaultIsLocked()) return ActionEnum::None;
    char key = KEY_NONE;
    inactivityManager.reset();

    display.topBar(label + " " + GlobalState::getInstance().getSelectedKeyboardLayout(), true, false);
    const auto& mode = GlobalState::getInstance().getPasswordMask();
    const bool timed = label == "Pass" && mode.hideSaved();
    bool visible = false;
    uint32_t shownAt = 0;
    const auto hide = [&] {
        visible = false;
        display.value(label, "v to show (" + std::to_string(mode.seconds) + "s)");
    };
    if (timed) hide();
    else display.value(label, value);

    while (true) {        
        inactivityManager.update();

        if (inactivityManager.getVaultIsLocked()) {
            return ActionEnum::None;
        }

        if (visible && (inactivityManager.screenOff() ||
            static_cast<uint32_t>(millis() - shownAt) >= mode.seconds * 1000u)) hide();
        key = input.handler();

        if (key == KEY_NONE || inactivityManager.consumeWake(input)) continue;
        inactivityManager.reset();

        if (timed && (key == 'v' || key == 'V')) {
            if (visible) hide();
            else {
                visible = true;
                shownAt = millis();
                display.value(label, value);
            }
            continue;
        }
        // Cover the value before editing, leaving or dispatching a USB request.
        if (visible) hide();
        switch (key) {
            case KEY_BACKTICK:
            case KEY_ESC_CUSTOM:
            case KEY_ARROW_LEFT:
                return ActionEnum::None;
            case KEY_OK: {
                if (label != "User" && label != "Pass") return ActionEnum::SendToUsb;
                // Resolve once on release. Keep scanning during the hold for
                // disconnects, cancellation and normal session expiry.
                const auto generation = outputEpoch();
                const uint32_t pressed = millis();
                if (!input.okHeld()) return ActionEnum::SendToUsb;
                while (true) {
                    inactivityManager.update();
                    if (inactivityManager.getVaultIsLocked()) return ActionEnum::None;
                    if (inactivityManager.screenOff() || input.handler() != KEY_NONE ||
                        generation != outputEpoch()) {
                        input.suppressUntilRelease();
                        break;
                    }
                    if (!input.okHeld()) {
                        return uint32_t(millis() - pressed) >= 700
                            ? ActionEnum::SendWithEnter : ActionEnum::SendToUsb;
                    }
                }
                break;
            }
            case 'm':
                return ActionEnum::UpdateField;
        }
    }
}
