#pragma once


// U2 trial for the original K132 toolchain only. Use complete SHA-256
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
