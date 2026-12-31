#ifndef DEPENDENCY_PROVIDER_H
#define DEPENDENCY_PROVIDER_H

#include "Views/IView.h"
#include "Inputs/IInput.h"
#include "Services/CryptoService.h"
#include "Services/EntryService.h"
#include "Services/CategoryService.h"
#include "Services/SdService.h"
#include "Services/NvsService.h"
#include "Services/UsbService.h"
#include "Services/LedService.h"
#include "Transformers/JsonTransformer.h"
#include "Transformers/TimeTransformer.h"
#include "Selectors/VerticalSelector.h"
#include "Selectors/HorizontalSelector.h"
#include "Selectors/StringPromptSelector.h"
#include "Selectors/ConfirmationSelector.h"
#include "Selectors/FieldActionSelector.h"
#include "Repositories/EntryRepository.h"
#include "Repositories/CategoryRepository.h"
#include "Controllers/VaultController.h"
#include "Controllers/EntryController.h"
#include "Controllers/UtilityController.h"
#include "Managers/InactivityManager.h"

class DependencyProvider {
public:
    DependencyProvider(IView& view, IInput& input);
    void setup();

    // Accessors for core components
    IView& getView();
    IInput& getInput();

    // Services
    EntryService& getEntryService();
    CategoryService& getCategoryService();
    UsbService& getUsbService();

    // Controllers
    VaultController& getVaultController();
    EntryController& getEntryController();
    UtilityController& getUtilityController();

private:
    IView& view;
    IInput& input;

    // Repositories
    EntryRepository entryRepository;
    CategoryRepository categoryRepository;

    // Services
    CryptoService cryptoService;
    EntryService entryService;
    CategoryService categoryService;
    SdService sdService;
    NvsService nvsService;
    UsbService usbService;
    LedService ledService;

    // Transformers
    JsonTransformer jsonTransformer;
    TimeTransformer timeTransformer;

    // Construct the manager before the selectors that reference it.
    InactivityManager inactivityManager;
    VerticalSelector verticalSelector;
    HorizontalSelector horizontalSelector;
    FieldActionSelector fieldActionSelector;
    StringPromptSelector stringPromptSelector;
    ConfirmationSelector confirmationSelector;

    // Controllers
    VaultController vaultController;
    EntryController entryController;
    UtilityController utilityController;


};

#endif // DEPENDENCY_PROVIDER_H
