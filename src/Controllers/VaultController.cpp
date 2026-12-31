#include "VaultController.h"
#include <Diagnostics/U2Fixture.h>
#include <utility>
#include <Services/ProtectedVault.h>
#include <mbedtls/sha256.h>

namespace {
using Bytes = std::vector<uint8_t>;
using namespace vault2;

Session vaultKey(CryptoService::randomBytes);
View bytes(const Bytes& data) { return {data.data(), data.size()}; }
View bytes(const std::string& data) {
    return {reinterpret_cast<const Byte*>(data.data()), data.size()};
}
struct Clear {
    std::string& text;
    ~Clear() { if (!text.empty()) mbedtls_platform_zeroize(text.data(), text.size()); }
};
// Only original .vault files use this session. Never write V2 data as legacy.
struct OriginalSession {
    Bytes key, salt;
    Byte revision[32]{};
    void lock() {
        if (!key.empty()) mbedtls_platform_zeroize(key.data(), key.size());
        key.clear();
        salt.clear();
        mbedtls_platform_zeroize(revision, sizeof revision);
    }
    bool start(CryptoService& crypto, const std::string& secret, const Bytes& fileSalt) {
        lock();
        if (fileSalt.size()!=16) return false;
        salt=fileSalt;
        key=crypto.deriveKeyFromPassphrase(secret, std::string(salt.begin(),salt.end()),16);
        return key.size()==16;
    }
    bool remember(const Bytes& file) {
        return !file.empty() && !mbedtls_sha256_ret(file.data(),file.size(),revision,0);
    }
    bool matches(const Bytes& file) const {
        Byte digest[32];
        return !file.empty() && !mbedtls_sha256_ret(file.data(),file.size(),digest,0)
            && !std::memcmp(digest,revision,sizeof revision);
    }
} original;

void lockBoth() { vaultKey.lock(); original.lock(); }

struct CloseOnFailure {
    bool accepted = false;
    ~CloseOnFailure() { if (!accepted) lockBoth(); }
};
bool newPassword(StringPromptSelector& prompt, IView& display, Password& password) {
    auto first = prompt.secret("New master", "15+ recommended");
    Clear clearFirst{first};
    if (first.empty()) return false;
    auto second = prompt.secret("Confirm master", "Repeat password");
    Clear clearSecond{second};
    if (second.empty()) return false;
    if (first != second) {
        display.subMessage("Do not match", 2000);
        return false;
    }
    return password.set(bytes(first));
}

// Recheck the source immediately before committing. Never replace on create.
struct Writer final : Sink {
    SdService& sd;
    const std::string& path;
    const Bytes* expected;
    vault_storage::Result result = vault_storage::Result::Failed;
    Writer(SdService& sd, const std::string& path, const Bytes* old = nullptr)
        : sd(sd), path(path), expected(old) {}
    Commit write(View data, bool replace) override {
        using vault_storage::Result;
        if (replace != (expected != nullptr)) return Commit::Failed;
        if (replace ? sd.readBinaryFile(path) != *expected : sd.isFile(path)) return Commit::Failed;
        const Bytes record(data.data, data.data + data.size);
        result = sd.saveVault(path, record, replace);
        if (result == Result::Failed) return Commit::Failed;
        if (result == Result::NeedsReview) {
            result = Result::NeedsReview;
            return Commit::Review;
        }
        return result == Result::Saved ? Commit::Saved : Commit::SavedWithPrevious;
    }
};
bool saveOriginal(CryptoService& crypto, const std::string& json, Writer& writer) {
    if (original.key.size()!=16 || json.empty() || json.size()>Session::MaxData) return false;
    VaultFile record(writer.path,{});
    const auto checksum = crypto.generateChecksum(json,32);
    const auto encrypted = crypto.encryptLegacyPayload(json,original.key);
    if (checksum.size()!=32 || encrypted.empty()) return false;
    record.setSalt(original.salt);
    record.setChecksum(checksum);
    record.setEncryptedData(encrypted);
    if (!original.remember(record.getData())) return false;
    auto outcome = writer.write(bytes(record.getData()),writer.expected!=nullptr);
    return outcome==Commit::Saved || outcome==Commit::SavedWithPrevious;
}

bool success(Status status) {
    return status == Status::Ok || status == Status::SavedWithPrevious;
}
} // namespace

VaultController::VaultController(IView& display, 
                                 IInput& input, 
                                 HorizontalSelector& horizontalSelector, 
                                 VerticalSelector& verticalSelector,
                                 ConfirmationSelector& confirmationSelector,
                                 StringPromptSelector& stringPromptSelector,
                                 SdService& sdService, 
                                 NvsService& nvsService, 
                                 CategoryService& categoryService, 
                                 EntryService& entryService,
                                 CryptoService& cryptoService,
                                 JsonTransformer& jsonTransformer,
                                 ModelTransformer& modelTransformer)
    : display(display), 
      input(input), 
      horizontalSelector(horizontalSelector), 
      verticalSelector(verticalSelector),
      confirmationSelector(confirmationSelector),
      stringPromptSelector(stringPromptSelector),
      sdService(sdService), 
      nvsService(nvsService), 
      categoryService(categoryService), 
      entryService(entryService),
      cryptoService(cryptoService),
      jsonTransformer(jsonTransformer),
      modelTransformer(modelTransformer) {
    globalState.onVaultLock(lockBoth);
}

bool VaultController::testUnlock() {
    display.topBar("U2 / K132",false,false);
    display.subMessage("Testing V2 unlock...",0);
    const uint32_t start = millis();
    const bool ok = checkUnlockFixture(vaultKey);
    const uint32_t elapsed = millis() - start;
    display.topBar(ok ? "U2 PASS - Press a key" : "U2 STOP - Restart",false,false);
    display.subMessage("V2 " + std::to_string(elapsed) + " ms",0);
    return ok;
}

ActionEnum VaultController::actionNoVault() {
    std::vector<ActionEnum> availableActions = {ActionEnum::OpenVault, ActionEnum::CreateVault, ActionEnum::UpdateSettings};
    auto actionIcons = {IconEnum::LoadVault, IconEnum::CreateVault, IconEnum::Settings};
    auto labels = ActionEnumMapper::getActionNames(availableActions);
    auto  iconNames = IconEnumMapper::getIconNames(actionIcons);
    auto selectedIndex = horizontalSelector.select("", labels, "", "", iconNames);

    if (selectedIndex != -1) {
        return availableActions[selectedIndex];
    }

    return ActionEnum::None;
}

ActionEnum VaultController::actionVaultSelected() {
    std::vector<ActionEnum> availableActions = {ActionEnum::SelectEntry, ActionEnum::CreateEntry, ActionEnum::DeleteEntry};
    auto actionIcons = {IconEnum::SelectEntry, IconEnum::AddEntry, IconEnum::DeleteEntry};
    auto labels = ActionEnumMapper::getActionNames(availableActions);
    auto iconNames = IconEnumMapper::getIconNames(actionIcons);

    auto confirmation = false;
    while (!confirmation && !globalState.getVaultIsLocked()) {
        auto selectedIndex = horizontalSelector.select("", labels, "", "", iconNames);
        if (selectedIndex != -1) {
            return availableActions[selectedIndex];
        }

        if (globalState.getVaultIsLocked()) {
            confirmation = true;
        } else  {
            confirmation = confirmationSelector.select("Back to the Menu", "Close the vault ?");
        }
    }

    return ActionEnum::None;
}


// The device preference can change outside a session. Let the person
// opening the vault decide whether to proceed before any secret is shown.
bool VaultController::confirmVisibility() {
    if (globalState.getVaultIsLocked()) return false;
    const auto& mode = globalState.getPasswordMask();
    return mode.hideSaved() || confirmationSelector.select(
        mode.hideMaster ? "Off (saved)" : "Off (all)",
        mode.hideMaster ? "Show saved passwords?" : "Show master and saved?");
}

bool VaultController::handleVaultCreation() {
    if (!confirmVisibility()) return false;
    const int format = horizontalSelector.select("Create vault", {"V2", "Original"},
        "Very slow unlock\nSafer storage", "Faster unlock\nLess secure", {}, true, true);
    if (format < 0) return false;
    lockBoth();
    CloseOnFailure guard;
    // Check SD card
    display.topBar("Create a new vault", false, false);
    display.subMessage("Loading...", 500);
    if (!sdService.begin()) {
        display.subMessage("SD card not found", 2000);
        return false;
    }

    // Get a vault name
    auto vaultName = stringPromptSelector.select("Create a new vault", "Enter the vault name", "", true, false, true);
    if (vaultName.empty()) {
        sdService.close();
        return false; // back button hits
    }

    const auto path = globalState.getDefaultVaultPath() + "/" + vaultName + (format == 0 ? ".vaultv2" : ".vault");
    if (sdService.isFile(path)) {
        display.subMessage("Name already used", 1800);
        sdService.close();
        return false;
    }
    Password password;
    if (!newPassword(stringPromptSelector, display, password) ||
        !sdService.ensureDirectory(globalState.getDefaultVaultPath())) {
        sdService.close();
        return false;
    }
    display.subMessage("Creating... wait", 0);
    const uint32_t started = millis();
    Writer writer(sdService, path);
    const auto empty = jsonTransformer.emptyJsonStructure();
    if (format == 1) {
        const auto input = password.input();
        std::string secret(reinterpret_cast<const char*>(input.data), input.size);
        Clear wipe{secret};
        password.clear();
        if (!original.start(cryptoService,secret,cryptoService.generateSalt(16)) ||
            !saveOriginal(cryptoService,empty,writer)) return finishSave(writer.result);
    } else if (!success(vaultKey.create(password, bytes(empty), writer))) {
        return finishSave(writer.result);
    }
    guard.accepted = true;
    finishSave(writer.result, started, "Created");
    entryService.setContainerName(vaultName);
    globalState.setLoadedVaultPath(path);
    return true;
}

bool VaultController::handleVaultSave() {
    const auto path = globalState.getLoadedVaultPath();
    const bool legacy = path.size()>6 && path.compare(path.size()-6,6,".vault")==0;
    if (globalState.getVaultIsLocked() || path.empty() ||
        (legacy ? original.key.empty() : !vaultKey.active())) return false;
    display.subMessage("Saving...", 0);
    const uint32_t started = millis();
    auto json = jsonTransformer.mergeEntriesAndCategoriesToJson(
        entryService.getAllEntries(), categoryService.getAllCategories());
    Clear clear{json};
    if (json.empty() || json.size() > Session::MaxData) {
        display.subMessage("Invalid or too large", 2000);
        return false;
    }
    if (!sdService.begin()) {
        display.subMessage("SD card not found", 2000);
        return false;
    }
    const auto current = sdService.readBinaryFile(path);
    Writer writer(sdService, path, &current);
    if (legacy) {
        if (!original.matches(current) || !saveOriginal(cryptoService,json,writer)) original.lock();
        return finishSave(writer.result);
    }
    const auto status = vaultKey.save(bytes(current), bytes(json), writer);
    if (!success(status)) return finishSave(writer.result);
    finishSave(writer.result, started, "Saved");
    globalState.setLoadedVaultPath(path);
    return true;
}

bool VaultController::finishSave(vault_storage::Result result, uint32_t started, const char* operation) {
    sdService.close();
    using vault_storage::Result;
    switch (result) {
        case Result::Saved:
            display.subMessage(operation ? std::string(operation) + " in " + std::to_string(millis() - started) + " ms" : "Saved", 1500);
            return true;
        case Result::SavedWithPrevious:
            display.subMessage("Saved. Check .prev", 3000);
            return true;
        case Result::NeedsReview:
            display.subMessage("Check .next / .prev", 3000);
            return false;
        default:
            display.subMessage("Save failed", 2000);
            return false;
    }
}

bool VaultController::handleVaultLoading() {
    if (!confirmVisibility()) return false;
    return loadSdVault();
}

bool VaultController::loadSdVault() {
    display.topBar("Load the SD card", false, false);
    display.subMessage("Loading...", 500);
    if (!sdService.begin()) {
        display.subMessage("SD card not found", 2000);
        return false;
    }

    // Check path
    std::string currentPath = nvsService.getString(globalState.getNvsLastUsedVaultPath());
    currentPath = sdService.isDirectory(currentPath) ? currentPath : "";
    if (currentPath.empty()) {
        auto defaultPath = globalState.getDefaultVaultPath();
        currentPath = sdService.ensureDirectory(defaultPath) ? defaultPath : "/";
    }
    
    // Explore folder to find a .vault file
    do {
        // Current path is a file
        if (sdService.isFile(currentPath)) {
            if (sdService.validateVaultFile(currentPath)) {
                std::string message;
                bool authFailed = false;
                if (loadDataFromEncryptedFile(currentPath, message, authFailed)) {
                    sdService.close();
                    display.subMessage(message, vaultKey.active() ? 800 : 2000);
                    return true;
                } else {
                    if (globalState.getVaultIsLocked()) {
                        sdService.close();
                        return false;
                    }
                    if (authFailed) {
                        // The loader has already cleared its secrets. Both buttons dismiss only.
                        input.suppressUntilRelease();
                        confirmationSelector.select("Incorrect password", "or damaged vault file");
                        if (globalState.getVaultIsLocked()) {
                            sdService.close();
                            return false;
                        }
                    } else {
                        display.topBar("Unlock failed", false, false);
                        display.subMessage("Cannot open vault", 3000);
                    }
                }
            } else {
                display.subMessage("Invalid File", 2000);
            }
            
            // Not a valid file, revert to directory
            currentPath = sdService.getParentDirectory(currentPath);
            currentPath = currentPath.empty() ? "/" : currentPath;
        }
        
        // Load Elements
        display.subMessage("Loading...", 0);
        const auto elementNames = sdService.listElements(currentPath);
        if (elementNames.empty()) {
            display.subMessage("No elements found", 2000);
            if (currentPath == "/") {
                sdService.close();
                return false;
            }
            currentPath = sdService.getParentDirectory(currentPath);
            continue;
        }

        // Select Element
        uint16_t selectedIndex = verticalSelector.select(currentPath, elementNames, true, true, {} ,{}, false, false);
        if (selectedIndex >= elementNames.size()) {
            if (currentPath == "/") {
                sdService.close(); // return was made at root level
                return false;
            }
            currentPath = sdService.getParentDirectory(currentPath);
            continue;
        } else if (!currentPath.empty() && currentPath.back() != '/') {
            currentPath += "/";
        }

        currentPath += elementNames[selectedIndex];
    } while (true);
}

bool VaultController::loadDataFromEncryptedFile(std::string path, std::string& message, bool& authFailed) {
    authFailed = false;
    CloseOnFailure guard;
    lockBoth();
    auto raw = sdService.readBinaryFile(path);
    if (raw.empty() || raw.size() > Session::MaxData + Session::Overhead) return false;
    const bool legacy = path.size() > 6 && path.compare(path.size()-6, 6, ".vault") == 0;
    auto target = legacy ? path.substr(0, path.size()-6) + ".vaultv2" : path;
    if (legacy) {
        if (raw.size() < 64 || raw.size() % 16 || !std::memcmp(raw.data(), "CPV2", 4)) return false;
    }
    auto password = stringPromptSelector.secret("Open vault", "Master password");
    Clear clearPass{password};
    if (password.empty() || globalState.getVaultIsLocked()) return false;
    display.subMessage("Unlocking... wait", 0);
    const uint32_t started = millis();
    std::string json;
    Clear clearJson{json};
    std::vector<Entry> entries;
    std::vector<Category> categories;
    if (legacy) {
        VaultFile source(path, std::move(raw));
        json = cryptoService.decryptWithPassphrase(source.getEncryptedData(), password, source.getSalt());
        if (json.empty() || json.size() > Session::MaxData ||
            cryptoService.generateChecksum(json, 32) != source.getChecksum() ||
            !jsonTransformer.parseVault(json, entries, categories)) {
            authFailed = true;
            return false;
        }
        const auto choice = horizontalSelector.select("Legacy: less secure", {"Upgrade","Continue"},
            "Recommended\nKeep original", "Use as is\nNo upgrade", {}, true, true);
        if (choice < 0) return false;
        if (choice == 1) {
            if (!original.start(cryptoService,password,source.getSalt()) ||
                !original.remember(source.getData())) return false;
            target = path;
        } else {
            mbedtls_platform_zeroize(password.data(), password.size());
            if (sdService.isFile(target)) {
                display.subMessage("V2 already exists", 1800);
                return false;
            }
            Password key, verify;
            if (!newPassword(stringPromptSelector, display, key) || !verify.set(key.input())) return false;
            display.subMessage("Copying... wait", 0);
            if (sdService.readBinaryFile(path) != source.getData()) return false;
            Writer writer(sdService, target);
            if (!success(vaultKey.create(key, bytes(json), writer))) return false;
            display.subMessage("Verifying copy...", 0);
            vaultKey.lock();
            if (sdService.readBinaryFile(path) != source.getData()) return false;
            const auto copy = sdService.readBinaryFile(target);
            if (vaultKey.unlock(verify, bytes(copy)) != Status::Ok ||
                vaultKey.contents().size != json.size() ||
                std::memcmp(vaultKey.contents().data, json.data(), json.size())) return false;
        }
    } else {
        Password key;
        if (!key.set(bytes(password))) return false;
        mbedtls_platform_zeroize(password.data(), password.size());
        const auto status = vaultKey.unlock(key, bytes(raw));
        if (status != Status::Ok) {
            if (status == Status::Authentication) authFailed = true;
            return false;
        }
        Bytes{}.swap(raw);
        const auto content = vaultKey.contents();
        json.assign(reinterpret_cast<const char*>(content.data), content.size);
        if (!jsonTransformer.parseVault(json, entries, categories)) return false;
    }
    message = legacy ? "Loaded successfully" : "Unlocked in " + std::to_string(millis() - started) + " ms";
    vaultKey.discardPlaintext();
    auto name = sdService.getFileName(target);
    entryService.setEntries(std::move(entries));
    entryService.setContainerName(name);
    categoryService.setCategories(std::move(categories));
    globalState.setLoadedVaultPath(target);
    nvsService.saveString(globalState.getNvsLastUsedVaultPath(), sdService.getParentDirectory(target));
    guard.accepted = true;
    return true;
}
