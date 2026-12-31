#ifndef UNIT_TEST

#include <M5Cardputer.h>
#include <Views/CardputerView.h>
#include <Inputs/CardputerInput.h>
#include <Providers/DependencyProvider.h>
#include <Dispatchers/ActionDispatcher.h>

SET_LOOP_TASK_STACK_SIZE(16384)

using namespace views;
using namespace inputs;

void setup() {
    const bool ready = CryptoService::startRandom();
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);

    CardputerView display;
    if (!ready) {
        display.initialize();
        display.subMessage("RNG error. Restart", 0);
        while (true) delay(1000);
    }
    CardputerInput input;

    DependencyProvider provider(display, input);
    provider.setup();
    if (!provider.getVaultController().testUnlock()) {
        while (true) delay(1000);
    }
    input.waitPress();
    display.initialize();

    ActionDispatcher dispatcher(provider);
    dispatcher.setup();
    dispatcher.run();
}

void loop() {
    // Empty as all logic is handled in dispatcher
}

#endif
