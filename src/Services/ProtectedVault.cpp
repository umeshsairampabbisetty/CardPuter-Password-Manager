#include "ProtectedVault.h"
#include <mbedtls/gcm.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/sha256.h>

#if defined(ARDUINO_ARCH_ESP32) && defined(CONFIG_IDF_TARGET_ESP32S3) || defined(HOST_ROM_TEST)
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
#include "K132UnlockSha.h"
#else
// V2 unlock only. RFC 2104 section 4 permits reusing the two keyed
// SHA-256 prefixes within one PBKDF2 operation. Treat them like keys.
struct UnlockState {
    mbedtls_sha256_context inner, outer, work;
    Byte pad[64]{}, digest[32]{};
    UnlockState() {
        mbedtls_sha256_init(&inner);
        mbedtls_sha256_init(&outer);
        mbedtls_sha256_init(&work);
    }
    UnlockState(const UnlockState&) = delete;
    UnlockState& operator=(const UnlockState&) = delete;
    ~UnlockState() {
        mbedtls_sha256_free(&work);
        mbedtls_sha256_free(&outer);
        mbedtls_sha256_free(&inner);
        mbedtls_platform_zeroize(pad,sizeof pad);
        mbedtls_platform_zeroize(digest,sizeof digest);
    }
    bool prepare(View password) {
        if (password.size > sizeof pad) {
            if (mbedtls_sha256_ret(password.data,password.size,pad,0)) return false;
        } else {
            std::memcpy(pad,password.data,password.size);
        }
        for (auto& b : pad) b ^= 0x36;
        if (mbedtls_sha256_starts_ret(&inner,0) ||
            mbedtls_sha256_update_ret(&inner,pad,sizeof pad)) return false;
        for (auto& b : pad) b ^= 0x36 ^ 0x5c;
        return !mbedtls_sha256_starts_ret(&outer,0) &&
               !mbedtls_sha256_update_ret(&outer,pad,sizeof pad);
    }
    bool hmac(View data) {
        mbedtls_sha256_clone(&work,&inner);
        if (mbedtls_sha256_update_ret(&work,data.data,data.size) ||
            mbedtls_sha256_finish_ret(&work,digest)) return false;
        mbedtls_sha256_clone(&work,&outer);
        return !mbedtls_sha256_update_ret(&work,digest,sizeof digest) &&
               !mbedtls_sha256_finish_ret(&work,digest);
    }
};

#endif

// RFC 8018 section 5.2. CPV2 always needs exactly one 32-byte block.
// Creation keeps the SDK PBKDF2 implementation as the independent writer.
bool unlockKey(Password& password, const Byte* saltBytes, Temp& key) {
    UnlockState state;
    const bool ready = state.prepare(password.input());
    password.clear();
    if (!ready) return false;
    Byte first[20]{};
    std::memcpy(first,saltBytes,16);
    first[19] = 1;
    if (!state.hmac({first,sizeof first})) return false;
    std::memcpy(key.bytes,state.digest,sizeof key.bytes);
    for (unsigned i=1; i<Session::Iterations; ++i) {
        if (!state.hmac({state.digest,sizeof state.digest})) return false;
        for (size_t j=0; j<sizeof key.bytes; ++j) key.bytes[j] ^= state.digest[j];
    }
    return true;
}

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
        if(!unlockKey(p,in+salt,kek)) return Status::Unavailable;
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
