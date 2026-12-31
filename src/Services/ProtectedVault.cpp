#include "ProtectedVault.h"
#include <mbedtls/gcm.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/sha256.h>

#if (defined(ARDUINO_ARCH_ESP32) && defined(CONFIG_IDF_TARGET_ESP32S3)) || defined(HOST_ROM_TEST)
#include <sha/sha_dma.h>
#include <esp32s3/rom/sha.h>
#define K132_UNLOCK_ROM
#endif

namespace vault2 {
namespace {
// All offsets in bytes. CPV2 record, layout version 1.
constexpr Byte id[]={'C','P','V','2',1,1,0,0};
constexpr size_t rounds=8, salt=12, wrapIV=28, wrapped=40, wrapTag=72;
constexpr size_t dataIV=88, lengthField=100, body=104, tagBytes=16;
static_assert(body+tagBytes==Session::Overhead && sizeof id==rounds);
void put32(Byte* p,uint32_t n) {
    for(int i=3;i>=0;--i){p[i]=Byte(n); n>>=8;}
}
uint32_t get32(const Byte* p) {
    uint32_t n=0;
    for(int i=0;i<4;++i) n=(n<<8)|p[i];
    return n;
}
bool supported(View in) {
    return in.data && in.size>Session::Overhead && in.size<=Session::MaxData+Session::Overhead &&
        !std::memcmp(in.data,id,sizeof id) && get32(in.data+rounds)==Session::Iterations &&
        get32(in.data+lengthField)==in.size-Session::Overhead;
}
bool valid(View x){return x.data && x.size && x.size<=Session::MaxData;}
struct Temp {
    Byte bytes[32]{};
    ~Temp(){ mbedtls_platform_zeroize(bytes,sizeof bytes); }
};
struct WipeInput {
    Password& password;
    ~WipeInput(){ password.clear(); }
};
#ifdef K132_UNLOCK_ROM
// Original K132, pinned Arduino-ESP32 SDK. Use complete SHA-256
// messages through Espressif ROM, without raw register or DMA descriptors.
// The driver shares the accelerator with AES. Release between small batches,
// including on errors. No display, storage or other crypto calls while held.
struct UnlockState {
    alignas(4) Byte inner[96]{}, outer[96]{}, digest[32]{};
    SHA_CTX context{};
    unsigned remaining = 0;
    UnlockState() = default;
    UnlockState(const UnlockState&) = delete;
    UnlockState& operator=(const UnlockState&) = delete;
    ~UnlockState() {
        if (remaining) esp_sha_release_hardware();
        mbedtls_platform_zeroize(this,sizeof *this);
    }
    bool prepare(View password) {
        if (password.size > 64) {
            if (mbedtls_sha256_ret(password.data,password.size,inner,0)) return false;
        } else {
            std::memcpy(inner,password.data,password.size);
        }
        for (unsigned i=0; i<64; ++i) {
            outer[i] = inner[i] ^ 0x5c;
            inner[i] ^= 0x36;
        }
        return true;
    }
    bool hash(const Byte* data, size_t size, Byte* result) {
        if (ets_sha_init(&context,SHA2_256) != ETS_OK ||
            ets_sha_starts(&context,0) != ETS_OK) return false;
        ets_sha_update(&context,data,size,false);
        return ets_sha_finish(&context,result) == ETS_OK;
    }
    bool hmac(View data) {
        if (data.size > sizeof digest) return false;
        if (!remaining) {
            esp_sha_acquire_hardware();
            remaining = 128;
        }
        std::memcpy(inner+64,data.data,data.size);
        const bool ok = hash(inner,64+data.size,outer+64) &&
                        hash(outer,sizeof outer,digest);
        if (!--remaining) esp_sha_release_hardware();
        return ok;
    }
};
// RFC 8018 section 5.2. CPV2 always needs exactly one 32-byte block.
bool deriveV2(Password& password, const Byte* saltBytes, Byte* out) {
    UnlockState state;
    const bool ready = state.prepare(password.input());
    password.clear();
    if (!ready) return false;
    Byte first[20]{};
    std::memcpy(first,saltBytes,16);
    first[19] = 1;
    if (!state.hmac({first,sizeof first})) return false;
    std::memcpy(out,state.digest,sizeof state.digest);
    for (unsigned i=1; i<Session::Iterations; ++i) {
        if (!state.hmac({state.digest,sizeof state.digest})) return false;
        for (size_t j=0; j<sizeof state.digest; ++j) out[j] ^= state.digest[j];
    }
    return true;
}

#endif

class Gcm {
    mbedtls_gcm_context ctx;
public:
    Gcm(){mbedtls_gcm_init(&ctx);}
    Gcm(const Gcm&)=delete;
    Gcm& operator=(const Gcm&)=delete;
    ~Gcm(){mbedtls_gcm_free(&ctx);}
    bool seal(const Byte* key,const Byte* iv,View aad,View text,Byte* out) {
        return !mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,key,256) &&
               !mbedtls_gcm_crypt_and_tag(&ctx,MBEDTLS_GCM_ENCRYPT,text.size,iv,12,
                  aad.data,aad.size,text.data,out,tagBytes,out+text.size);
    }
    bool open(const Byte* key,const Byte* iv,View aad,const Byte* in,size_t n,Byte* out) {
        return !mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,key,256) &&
               !mbedtls_gcm_auth_decrypt(&ctx,n,iv,12,aad.data,aad.size,in+n,tagBytes,in,out);
    }
};
} // namespace

void Session::lock(){
    used_=0;
    haveIV_=false;
    mbedtls_platform_zeroize(committedIV_,sizeof committedIV_);
    mbedtls_platform_zeroize(key_,sizeof key_);
    plaintextSize_=0;
    mbedtls_platform_zeroize(revision_,sizeof revision_);
    mbedtls_platform_zeroize(scratch_,sizeof scratch_);
}

bool Session::derive(Password& p,const Byte* s,Byte* out){
#ifdef K132_UNLOCK_ROM
    return deriveV2(p,s,out);
#else
    const View in=p.input();
    if(!in.size) return false;
    mbedtls_md_context_t md;
    mbedtls_md_init(&md);
    auto info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (!info || mbedtls_md_setup(&md, info, 1)) {
        mbedtls_md_free(&md);
        return false;
    }
    const int rc=mbedtls_pkcs5_pbkdf2_hmac(&md,in.data,in.size,
                                              s,16,Iterations,32,out);
    mbedtls_md_free(&md);
    p.clear();
    return rc==0;
#endif
}

Status Session::create(Password& p,View initial,Sink& sink){
    WipeInput guard{p};
    // Do not allow the old session's plaintext view as new input.
    const bool wasOpen=active();
    lock();
    if(wasOpen || !valid(initial) || !p.input().size) return Status::Invalid;
    std::memcpy(scratch_,id,sizeof id);
    put32(scratch_+rounds,Iterations);
    if(!random_ || !random_(scratch_+salt,16) || !random_(scratch_+wrapIV,12) ||
       !random_(key_,sizeof key_)) {
        lock(); return Status::Unavailable;
    }
    {
        Temp kek;
        if(!derive(p,scratch_+salt,kek.bytes) ||
           !Gcm().seal(kek.bytes,scratch_+wrapIV,{scratch_,wrapped},{key_,32},scratch_+wrapped)){
            lock(); return Status::Unavailable;
        }
    }
    const auto state=persist(initial,false,sink);
    if(state!=Status::Ok && state!=Status::SavedWithPrevious) lock();
    return state;
}

Status Session::unlock(Password& p,View record){
    WipeInput guard{p};
    lock();
    if(!supported(record) || !p.input().size) return Status::Invalid;
    const Byte* in=record.data;
    {
        Temp kek;
        if(!derive(p,in+salt,kek.bytes)) return Status::Unavailable;
        if(!Gcm().open(kek.bytes,in+wrapIV,{in,wrapped},in+wrapped,wrapTag-wrapped,key_)){
            lock(); return Status::Authentication;
        }
    }
    const size_t n=record.size-Overhead;
    if(!Gcm().open(key_,in+dataIV,{in,body},in+body,n,scratch_)){
        lock(); return Status::Authentication;
    }
    if(mbedtls_sha256_ret(in,record.size,revision_,0)){
        lock(); return Status::Unavailable;
    }
    plaintextSize_=used_=n;
    return Status::Ok;
}

Status Session::save(View current,View edit,Sink& sink){
    if(!active() || plaintextSize_) return Status::Locked;
    if(!valid(edit)) return Status::Invalid;
    Byte hash[32];
    if(!supported(current) || mbedtls_sha256_ret(current.data,current.size,hash,0) ||
       std::memcmp(hash,revision_,sizeof hash)){
        lock(); return Status::Changed;
    }
    std::memcpy(scratch_,current.data,dataIV);
    // Compare with both the committed IV and the latest attempted IV.
    if(!haveIV_) std::memcpy(scratch_+dataIV,current.data+dataIV,12);
    std::memcpy(committedIV_,current.data+dataIV,12);
    return persist(edit,true,sink);
}

Status Session::persist(View data,bool replace,Sink& sink){
    Byte iv[12];
    if(!random_ || !random_(iv,sizeof iv) ||
       (replace && (!std::memcmp(iv,scratch_+dataIV,sizeof iv) ||
                    !std::memcmp(iv,committedIV_,sizeof iv)))) return Status::Unavailable;
    haveIV_=true;
    std::memcpy(scratch_+dataIV,iv,sizeof iv);
    put32(scratch_+lengthField,uint32_t(data.size));
    if(!Gcm().seal(key_,scratch_+dataIV,{scratch_,body},data,scratch_+body))
        return Status::Unavailable;
    const size_t size=data.size+Overhead;
    Byte hash[32];
    if(mbedtls_sha256_ret(scratch_,size,hash,0)) return Status::Unavailable;
    const Commit result=sink.write({scratch_,size},replace);
    if(result==Commit::Review){ lock(); return Status::Review; }
    if(result==Commit::Failed) return Status::Failed;
    std::memcpy(revision_,hash,sizeof hash);
    used_=data.size;
    return result==Commit::SavedWithPrevious ? Status::SavedWithPrevious : Status::Ok;
}
} // namespace vault2
