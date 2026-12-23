#pragma once
// Authenticated vault storage for a single unlocked session.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mbedtls/platform_util.h>

namespace vault2 {
using Byte = unsigned char;
struct View { const Byte* data; size_t size; };
using Random = bool (*)(Byte*, size_t);

// One-shot, byte-counted input. No automatic copies or input truncation.
class Password {
    Byte bytes_[128]{};
    size_t used_ = 0;
public:
    Password() = default;
    Password(const Password&) = delete;
    Password& operator=(const Password&) = delete;
    ~Password() { clear(); }
    void clear() { mbedtls_platform_zeroize(bytes_, sizeof bytes_); used_=0; }
    bool set(View text) {
        clear();
        if(!text.data || !text.size || text.size>sizeof bytes_) return false;
        std::memcpy(bytes_,text.data,text.size);
        used_=text.size;
        return true;
    }
    View input() const { return {bytes_, used_}; }
};

enum class Commit { Saved, SavedWithPrevious, Failed, Review };
enum class Status { Ok, Locked, Invalid, Unavailable, Authentication, Changed, Failed, Review, SavedWithPrevious };

// Synchronous single-writer boundary. Copy the ciphertext during the call.
// Do not retain views, reenter the session, or store secrets in this adapter.
struct Sink {
    virtual Commit write(View encrypted, bool replace) = 0;
protected:
    ~Sink() = default;
};

class Session {
public:
    static constexpr size_t MaxData=32768, Overhead=120;
    static constexpr unsigned Iterations=600000;
    explicit Session(Random source) : random_(source) {}
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    ~Session() { lock(); }
    void lock();
    void discardPlaintext() { mbedtls_platform_zeroize(scratch_,sizeof scratch_); plaintextSize_=0; }
    bool active() const { return used_!=0; }
    View contents() const { return {plaintextSize_?scratch_:nullptr,plaintextSize_}; }
    // All password arguments consumed, even for malformed input.
    Status create(Password&, View initial, Sink&);
    Status unlock(Password&, View encrypted);
    // current is the complete latest record freshly read by the single writer.
    Status save(View current, View edit, Sink&);
private:
    Random random_;
    size_t used_=0, plaintextSize_=0;
    bool haveIV_=false;
    Byte committedIV_[12]{};
    Byte key_[32]{}, revision_[32]{};
    Byte scratch_[MaxData+Overhead]{}; // Unlock plaintext or write buffer, never both.
    bool derive(Password&, const Byte* salt, Byte* out);
    Status persist(View data, bool replace, Sink&);
};
} // namespace vault2
