#ifndef ENTRY_CONTROLLER_H
#define ENTRY_CONTROLLER_H

#include <Selectors/VerticalSelector.h>
#include <Selectors/FieldActionSelector.h>
#include <Selectors/StringPromptSelector.h>
#include <Selectors/ConfirmationSelector.h>
#include <Services/EntryService.h>
#include <Services/CryptoService.h>
#include <Enums/ActionEnum.h>
#include <Models/Entry.h>
#include <Models/Field.h>
#include <States/GlobalState.h>
#include <vector>
#include <string>

class EntryController {
public:
    EntryController(IView& display,
                    VerticalSelector& verticalSelector,
                    FieldActionSelector& fieldActionSelector,
                    ConfirmationSelector& confirmationSelector,
                    StringPromptSelector& stringPromptSelector,
                    EntryService& entryService,
                    CryptoService& cryptoService);

    ActionEnum actionFieldSelected(const Field& field);

    Entry handleEntrySelection(size_t& row);
    Field handleFieldSelection(Entry& selectedEntry);

    bool handleEntryCreation();
    bool handleEntryUpdate(size_t row, Entry& entry, Field& field);
    bool handleEntryDeletion();

private:
    IView& display;
    VerticalSelector& verticalSelector;
    FieldActionSelector& fieldActionSelector;
    ConfirmationSelector& confirmationSelector;
    StringPromptSelector& stringPromptSelector;
    EntryService& entryService;
    CryptoService& cryptoService;

    GlobalState& globalState = GlobalState::getInstance();
};

#endif // ENTRY_CONTROLLER_H
