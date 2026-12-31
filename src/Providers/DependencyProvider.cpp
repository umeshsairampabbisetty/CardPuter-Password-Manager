#include "DependencyProvider.h"

DependencyProvider::DependencyProvider(IView& view, IInput& input)
    : view(view),
      input(input),
      entryService(entryRepository),
      categoryService(categoryRepository),
      inactivityManager(view),
      verticalSelector(view, input, inactivityManager),
      horizontalSelector(view, input, inactivityManager),
      fieldActionSelector(view, input, inactivityManager),
      stringPromptSelector(view, input),
      confirmationSelector(view, input),
      vaultController(view, input, horizontalSelector, verticalSelector,
                      confirmationSelector, stringPromptSelector, sdService,
                      nvsService, categoryService, entryService, cryptoService,
                      jsonTransformer),
      entryController(view, verticalSelector, fieldActionSelector,
                      confirmationSelector, stringPromptSelector, entryService, cryptoService),
      utilityController(view, input, horizontalSelector, verticalSelector,
                        stringPromptSelector, confirmationSelector, usbService, ledService, nvsService,
                        timeTransformer)
      {}

void DependencyProvider::setup() {
    view.initialize();
}

// Accessors for core components
IView& DependencyProvider::getView() { return view; }
IInput& DependencyProvider::getInput() { return input; }

// Accessors for services
EntryService& DependencyProvider::getEntryService() { return entryService; }
CategoryService& DependencyProvider::getCategoryService() { return categoryService; }
UsbService& DependencyProvider::getUsbService() { return usbService; }

// Accessors for controllers
VaultController& DependencyProvider::getVaultController() { return vaultController; }
EntryController& DependencyProvider::getEntryController() { return entryController; }
UtilityController& DependencyProvider::getUtilityController() { return utilityController; }
