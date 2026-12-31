// Synthetic data only. Optionally export the dummy ciphertext for interop. Compile with the production
// vault controller, serializer and CryptoService, using host Mbed TLS.
#include <cassert>
#include "LegacyFixture.h"
#include "V2Fixture.h"
#include <iostream>
#include <fstream>
#include <map>
#include <Controllers/VaultController.h>
#include <Services/ProtectedVault.h>
#include <States/VaultSession.h>
#include <Views/MockView.h>

using Bytes = std::vector<uint8_t>;
static std::map<std::string, Bytes> card;
static bool available = true, full = false;
static bool swapAfterRead = false;
SdService::SdService() = default;
bool SdService::begin() { return sdCardMounted = available; }
void SdService::close() { sdCardMounted = false; }
bool SdService::isFile(const std::string& path) { return card.count(path); }
bool SdService::isDirectory(const std::string& path) { return path == "/vaults"; }
bool SdService::ensureDirectory(const std::string& path) { return isDirectory(path); }
std::string SdService::getFileName(const std::string& path) { return path.substr(8, path.rfind('.')-8); }
std::string SdService::getParentDirectory(const std::string& path) {
    return path == "/vaults" ? "/" : "/vaults";
}
std::vector<std::string> SdService::listElements(const std::string& path, size_t) {
    if (path == "/") return {"vaults"};
    std::vector<std::string> names;
    for (const auto& file : card) names.push_back(file.first.substr(8));
    return names;
}
Bytes SdService::readBinaryFile(const std::string& path) {
    assert(sdCardMounted);
    auto copy = isFile(path) ? card.at(path) : Bytes{};
    if (swapAfterRead) {
        swapAfterRead = false;
        card[path] = card.at("/vaults/Bravo.vaultv2");
    }
    return copy;
}
bool SdService::validateVaultFile(const std::string& path) { return isFile(path); }
vault_storage::Result SdService::saveVault(const std::string& path, const Bytes& data, bool replace) {
    assert(sdCardMounted);
    if (full || replace!=isFile(path)) return vault_storage::Result::Failed;
    card[path] = data;
    return vault_storage::Result::Saved;
}
struct Keys : IInput {
    std::string keys;
    char handler() override {
        assert(!keys.empty());
        auto key = keys.front();
        keys.erase(0,1);
        return key;
    }
    void waitPress() override { std::abort(); }
};

// The V2 writer and reader must agree at the HMAC key
// boundary. Verify the plaintext and password lifetime, not just status.
static void checkV2Unlock() {
    using namespace vault2;
    static_assert(Session::Iterations == 600000, "CPV2 compatibility");
    struct MemorySink final : Sink {
        Bytes file;
        Commit write(View data, bool replace) override {
            assert(!replace);
            file.assign(data.data,data.data+data.size);
            return Commit::Saved;
        }
    } sink;
    Session session(CryptoService::randomBytes);
    assert(checkUnlockFixture(session));
    Password password;
    const Bytes body(16384, 0x53);
    for (size_t n : {3,63,64,65,128}) {
        Bytes value(n);
        for (size_t i=0; i<n; ++i) value[i] = 32 + (i % 95);
        assert(password.set({value.data(),n}));
        assert(session.create(password,{body.data(),body.size()},sink)==Status::Ok);
        session.lock();
        assert(password.set({value.data(),n}));
        assert(session.unlock(password,{sink.file.data(),sink.file.size()})==Status::Ok);
        assert(password.input().size==0 && session.contents().size==body.size());
        assert(std::memcmp(session.contents().data,body.data(),body.size())==0);
        session.lock();
        assert(!session.active() && session.contents().size==0);
    }
    std::cout << "PASS  Independent V2 fixture and round trips with 3, 63, 64, 65 and 128 byte masters\n";
}

int main(int argc, char** argv) {
    struct AuditView : MockView {
        int authErrors = 0;
        void confirmationPrompt(std::string label) override {
            if (lastTitle == "Incorrect password" && label == "or damaged vault file") ++authErrors;
            MockView::confirmationPrompt(label);
        }
    } view;
    Keys keys;
    InactivityManager idle(view);
    HorizontalSelector horizontal(view,keys,idle);
    VerticalSelector vertical(view,keys,idle);
    ConfirmationSelector confirm(view,keys);
    StringPromptSelector prompt(view,keys);
    SdService sd;
    NvsService nvs;
    EntryRepository entriesRepo;
    EntryService entries(entriesRepo);
    CategoryRepository groupsRepo;
    CategoryService groups(groupsRepo);
    CryptoService crypto;
    assert(crypto.generateRandomString(20).empty());
    assert(CryptoService::startRandom());
    checkV2Unlock();
    JsonTransformer json;
    ModelTransformer models;
    VaultController controller(view,keys,horizontal,vertical,confirm,prompt,sd,nvs,
                               groups,entries,crypto,json,models);
    VaultSession session(entries,groups);
    const Bytes fixtureSalt(16, 1);
    assert(crypto.generateChecksum("dummy", 33).empty());
    assert(crypto.generateChecksum("dummy", 32).size() == 32);
    for (size_t size : {0, 1, 15, 17, 31}) {
        assert(crypto.decryptWithPassphrase(Bytes(size), "dummy", fixtureSalt).empty());
    }
    for (size_t size : {1, 15, 16, 17, 31, 32, 128}) {
        const std::string text(size, 'a');
        auto legacy = crypto.encryptWithPassphrase(text, "dummy", fixtureSalt);
        assert(!legacy.empty() && crypto.decryptWithPassphrase(legacy, "dummy", fixtureSalt)==text);
    }
    std::cout << "PASS  legacy API size checks and valid record boundaries\n";
    const auto suggestion = crypto.generateRandomString(20);
    keys.keys = "\n";
    assert(prompt.accountPassword("Create",suggestion,true)==suggestion);
    assert(view.editorFrames.size()==1 && view.editorFrames.front()==suggestion);
    view.editorFrames.clear();
    const std::string master = "Fixture-only-29%";
    const std::string sample = "BbZzCcMm%5@#\"?";
    for (const std::string name : {"Alpha", "Bravo"}) {
        keys.keys = "\n"+name+"\n"+master+"\n"+master+"\n";
        assert(controller.handleVaultCreation() && keys.keys.empty());
        assert(entries.getAllEntries().empty());
        if (name=="Alpha") {
            entries.addEntry(Entry("local","tester",sample,"unchanged"));
            entries.addEntry(Entry("local","tester",sample,"unchanged"));
            groups.addCategory(Category(1,"test"));
            assert(controller.handleVaultSave());
        }
        assert(session.reset());
    }
    assert(card.size()==2);
    const auto original = card;
    keys.keys = "\nAlpha\n";
    assert(!controller.handleVaultCreation() && keys.keys.empty() && card==original);
    keys.keys = "\nCharlie\nshort\nother\n";
    assert(!controller.handleVaultCreation() && keys.keys.empty() && card==original);
    assert(!session.reset());
    for (const std::string choice : {"", "/"}) {
        card.clear();
        const std::string key = "S88";
        keys.keys = choice+"\nCharlie\n"+key+"\n"+key+"\n";
        assert(controller.handleVaultCreation() && keys.keys.empty() && session.reset());
        const auto snapshot = card;
        const int before = view.authErrors;
        // Ignore arbitrary input. OK and back each dismiss without selecting another file.
        keys.keys = choice.empty() ? "\nwrong\nx\n,," : "\nwrong\nx,,,";
        assert(!controller.handleVaultLoading() && view.authErrors == before+1);
        assert(keys.keys.empty() && card == snapshot && !session.reset());
        keys.keys = "\n"+key+"\n"+(choice.empty() ? "" : "/\n");
        assert(controller.handleVaultLoading() && keys.keys.empty() && session.reset());
    }
    card = original;
    std::cout << "PASS  short master confirmation, wrong-password notice and reopen in both formats\n";
    auto& state = GlobalState::getInstance();
    for (const char* mode : {"saved", "all"}) {
        state.setPasswordMask(mode);
        view.editorFrames.clear();
        keys.keys = ",";
        assert(!controller.handleVaultCreation() && keys.keys.empty());
        assert(view.lastTitle==state.getPasswordMask().label && view.editorFrames.empty());
        keys.keys = ",";
        assert(!controller.handleVaultLoading() && keys.keys.empty());
        assert(view.lastTitle==state.getPasswordMask().label && view.editorFrames.empty());
        assert(state.getLoadedVaultPath().empty() && card==original);
        keys.keys = "\n\n"+master+"\n";
        assert(controller.handleVaultLoading() && keys.keys.empty());
        assert(view.editorFrames.back()==(state.getPasswordMask().hideMaster ?
               std::string(master.size(),'*') : master));
        assert(session.reset());
    }
    state.setPasswordMask("5");
    std::cout << "PASS  visibility consent before open and create, cancellation and master display modes\n";
    keys.keys = "\nunrelated-dummy\n\n,,";
    assert(!controller.handleVaultLoading() && keys.keys.empty());
    assert(!session.reset() && entries.getAllEntries().empty() && card==original);

    const auto open = [&](bool second) {
        view.editorFrames.clear();
        keys.keys = std::string(second ? ".\n" : "\n")+master+"\n";
        assert(controller.handleVaultLoading() && keys.keys.empty());
        assert(!view.editorFrames.empty());
        for (const auto& frame : view.editorFrames) assert(frame.find_first_not_of('*')==std::string::npos);
    };
    open(false);
    assert(entries.getAllEntries().size()==2 && groups.getAllCategories().size()==1);
    auto item = entries.getAllEntries().at(1);
    assert(item.getPassword()==sample);
    assert(entries.updateField(1,item,Field("Note","edited")));
    available=false;
    assert(!controller.handleVaultSave() && original==card);
    available=true;
    full=true;
    assert(!controller.handleVaultSave() && original==card);
    full=false;
    assert(session.reset());
    open(false);
    assert(entries.getAllEntries().at(1).getNotes()=="unchanged");
    item = entries.getAllEntries().at(1);
    assert(entries.updateField(1,item,Field("Note","edited")));
    assert(controller.handleVaultSave());
    assert(controller.handleVaultSave()); // refresh after a successful write
    const auto current = card;
    const auto path = state.getLoadedVaultPath();
    card[path] = original.at(path); // another valid version under the same name
    assert(!controller.handleVaultSave() && card==original);
    assert(session.reset() && state.getLoadedVaultPath().empty());
    card = current;
    open(false);
    card[path] = current.at("/vaults/Bravo.vaultv2");
    const auto replaced = card;
    assert(!controller.handleVaultSave() && card==replaced && session.reset());
    card = current;
    std::cout << "PASS  changed and replaced files preserved, revision renewed and cleared\n";
    open(true);
    assert(entries.getAllEntries().empty() && groups.getAllCategories().empty());
    assert(session.reset());
    open(false);
    const auto saved = entries.getAllEntries();
    assert(saved.at(0).getNotes()=="unchanged" && saved.at(1).getNotes()=="edited");
    assert(saved.at(1).getPassword()==sample && session.reset());
    std::cout << "PASS  two disposable vaults, encrypted round trip, rejected incorrect input, "
                 "duplicate edit, unavailable/full storage, session separation and masked reopening\n";

    open(false);
    swapAfterRead = true;
    assert(!controller.handleVaultSave() && !swapAfterRead && card[path]==current.at("/vaults/Bravo.vaultv2"));
    assert(session.reset());
    for (size_t offset : {0,8,16,40,76,88,100,104,135}) {
        card = current;
        card.at(path).at(offset) ^= 1;
        const auto changed = card;
        keys.keys = "\n"+master+"\n"+(offset==0 || offset==8 || offset==100 ? ",," : "\n,,");
        assert(!controller.handleVaultLoading() && keys.keys.empty());
        assert(card==changed && !session.reset() && entries.getAllEntries().empty());
    }
    std::cout << "PASS  concurrent substitution and damaged header, wrapped key and body rejected\n";
    card.clear();
    keys.keys="/\nClassic\n"+master+"\n"+master+"\n";
    assert(controller.handleVaultCreation() && keys.keys.empty());
    entries.addEntry(Entry("sample","tester",sample,"original"));
    assert(controller.handleVaultSave() && session.reset());
    const auto classic = card;
    keys.keys="\n"+master+"\n/\n";
    assert(controller.handleVaultLoading() && keys.keys.empty() && card==classic);
    assert(state.getLoadedVaultPath()=="/vaults/Classic.vault");
    assert(entries.getAllEntries().at(0).getPassword()==sample);
    assert(controller.handleVaultSave() && session.reset());
    VaultFile old("Classic",card.at("/vaults/Classic.vault"));
    assert(crypto.decryptWithPassphrase(old.getEncryptedData(), master, old.getSalt()).find("tester")!=std::string::npos);
    card.clear();
    card["/vaults/Preview.vlt2"]=current.at(path);
    keys.keys="\n"+master+"\n";
    assert(controller.handleVaultLoading() && controller.handleVaultSave() && session.reset());
    card.clear();
    std::cout<<"PASS  original creation, continue, legacy save and preview compatibility\n";
    const Bytes legacy(std::begin(::sample::original), std::end(::sample::original));
    card["/vaults/Old.vault"] = legacy;
    const auto savedLegacy = card;
    keys.keys = "\n"+master+"\n\x1b,,";
    assert(!controller.handleVaultLoading() && keys.keys.empty() && card==savedLegacy);
    const std::string nextMaster = "Example-only-12345";
    const auto upgrade = "\n"+master+"\n\n"+nextMaster+"\n"+nextMaster+"\n";
    full=true;
    keys.keys = upgrade+",,";
    assert(!controller.handleVaultLoading() && keys.keys.empty() && card==savedLegacy);
    full=false;
    keys.keys = upgrade;
    assert(controller.handleVaultLoading() && keys.keys.empty());
    assert(card.at("/vaults/Old.vault")==legacy && card.at("/vaults/Old.vaultv2").size()==593);
    assert(entries.getAllEntries().size()==2 && groups.getAllCategories().size()==1);
    assert(state.getLoadedVaultPath()=="/vaults/Old.vaultv2" && session.reset());
    if (argc == 2) {
        const auto& blob = card.at("/vaults/Old.vaultv2");
        std::ofstream output(argv[1], std::ios::binary);
        output.write(reinterpret_cast<const char*>(blob.data()), blob.size());
        output.close();
        assert(output);
    }
    const auto afterCopy = card;
    keys.keys = "\n"+master+"\n\n,,";
    assert(!controller.handleVaultLoading() && keys.keys.empty() && card==afterCopy);
    keys.keys = ".\n"+nextMaster+"\n";
    assert(controller.handleVaultLoading() && entries.getAllEntries().at(1).getPassword()==sample);
    state.setVaultIsLocked(true);
    state.setVaultIsLocked(false);
    assert(!controller.handleVaultSave() && session.reset() && card==afterCopy);
    std::cout << "PASS  1.1.0 copy upgrade, cancellation, full card, name conflict, reopen and key clear\n";

    // Exercise the real legacy serializer at a size close to the K132 budget.
    card.clear();
    std::vector<Entry> many;
    for (int i=0; i<100; ++i)
        many.emplace_back("item"+std::to_string(i),"user",sample,std::string(85,'x'));
    const auto large = json.mergeEntriesAndCategoriesToJson(many,{Category(1,"group")});
    assert(large.size()>26000 && large.size()<=32768);
    VaultFile largeFile("/vaults/Large.vault",{});
    largeFile.setSalt(fixtureSalt);
    largeFile.setChecksum(crypto.generateChecksum(large,32));
    largeFile.setEncryptedData(crypto.encryptWithPassphrase(large,master,fixtureSalt));
    card[largeFile.getPath()]=largeFile.getData();
    keys.keys=upgrade;
    assert(controller.handleVaultLoading() && keys.keys.empty());
    assert(entries.getAllEntries().size()==100 && entries.getAllEntries().back().getServiceName()=="item99");
    assert(controller.handleVaultSave() && session.reset());
    keys.keys=".\n"+nextMaster+"\n";
    assert(controller.handleVaultLoading() && entries.getAllEntries().size()==100);
    const auto beforeOverflow=card;
    for (auto& row : many) row.setNotes2(std::string(128,'y'));
    entries.setEntries(many);
    assert(json.mergeEntriesAndCategoriesToJson(many,{}).size()>32768);
    assert(!controller.handleVaultSave() && card==beforeOverflow && session.reset());
    assert(card.at(largeFile.getPath())==largeFile.getData());
    std::cout << "PASS  " << large.size() << " byte legacy upgrade, save, reopen and oversized edit refusal\n";
}
