#include "CryptoService.h"
#include <mbedtls/sha256.h>
#include <mbedtls/platform_util.h>
#include <cstring>
#include <algorithm>
#include <esp_random.h>
#include "bootloader_random.h"

namespace {
// Wipe only the temporary buffers we own. The caller owns its strings.
void wipe(std::vector<uint8_t>& bytes) {
    if (!bytes.empty()) mbedtls_platform_zeroize(bytes.data(), bytes.size());
}
}

CryptoService::CryptoService() {}

namespace {
mbedtls_ctr_drbg_context generator;
bool ready = false;
bool seeding = false;
int entropy(void*, unsigned char* dest, size_t size) {
    // Do not touch the SAR ADC after peripherals start, even on reseed.
    if (!seeding) return MBEDTLS_ERR_CTR_DRBG_ENTROPY_SOURCE_FAILED;
    esp_fill_random(dest, size);
    return 0;
}
}

bool CryptoService::startRandom() {
    if (ready) return true;
    mbedtls_ctr_drbg_init(&generator);
    bootloader_random_enable();
    seeding = true;
    ready = mbedtls_ctr_drbg_seed(&generator, entropy, nullptr, nullptr, 0) == 0;
    seeding = false;
    bootloader_random_disable();
    if (!ready) mbedtls_ctr_drbg_free(&generator);
    return ready;
}

bool CryptoService::randomBytes(uint8_t* output, size_t size) {
    return ready && output && size && mbedtls_ctr_drbg_random(&generator, output, size) == 0;
}

std::vector<uint8_t> CryptoService::generateHardwareRandom(size_t size) {
    std::vector<uint8_t> data(size);
    if (!randomBytes(data.data(), size)) return {};
    return data;
}

std::string CryptoService::generateRandomString(size_t length) {
    const std::string PRINTABLE_CHARACTERS =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789"
        "!@#$&*-_=+";

    std::string result;
    result.reserve(length);
    const auto cutoff = 256 - 256 % PRINTABLE_CHARACTERS.size();
    while (result.size() < length) {
        uint8_t batch[32];
        if (!randomBytes(batch, sizeof batch)) return {};
        for (auto b : batch) {
            if (b < cutoff) result += PRINTABLE_CHARACTERS[b % PRINTABLE_CHARACTERS.size()];
            if (result.size() == length) break;
        }
        mbedtls_platform_zeroize(batch, sizeof batch);
    }
    return result;
}

std::vector<uint8_t> CryptoService::deriveKeyFromPassphrase(const std::string& passphrase, const std::string& salt, size_t keySize) {
    if (keySize == 0 || keySize > UINT32_MAX) return {};
    std::vector<uint8_t> key(keySize);

    mbedtls_md_context_t mdContext;
    mbedtls_md_init(&mdContext);
    const mbedtls_md_info_t* mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);

    if (!mdInfo || mbedtls_md_setup(&mdContext, mdInfo, 1) != 0) {
        mbedtls_md_free(&mdContext);
        return {};
    }

    int ret = mbedtls_pkcs5_pbkdf2_hmac(
        &mdContext,
        reinterpret_cast<const unsigned char*>(passphrase.data()), passphrase.size(),
        reinterpret_cast<const unsigned char*>(salt.data()), salt.size(),
        10000, // Number of iterations
        keySize,
        key.data()
    );

    mbedtls_md_free(&mdContext);

    if (ret != 0) {
        wipe(key);
        return {};
    }

    return key;
}

std::vector<uint8_t> CryptoService::encryptAES(const std::vector<uint8_t>& data, const std::vector<uint8_t>& key) {
    if (data.empty() || data.size() % 16 != 0 || key.size() != 16) return {};
    std::vector<uint8_t> encrypted(data.size());
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    int status = mbedtls_aes_setkey_enc(&aes, key.data(), 128);
    for (size_t i = 0; status == 0 && i < data.size(); i += 16) {
        status = mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_ENCRYPT, data.data() + i, encrypted.data() + i);
    }
    mbedtls_aes_free(&aes);
    if (status != 0) return {};
    return encrypted;
}

std::vector<uint8_t> CryptoService::decryptAES(const std::vector<uint8_t>& encrypted, const std::vector<uint8_t>& key) {
    if (encrypted.empty() || encrypted.size() % 16 != 0 || key.size() != 16) return {};
    std::vector<uint8_t> decrypted(encrypted.size());
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    int status = mbedtls_aes_setkey_dec(&aes, key.data(), 128);
    for (size_t i = 0; status == 0 && i < encrypted.size(); i += 16) {
        status = mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_DECRYPT, encrypted.data() + i, decrypted.data() + i);
    }
    mbedtls_aes_free(&aes);
    if (status != 0) {
        wipe(decrypted);
        return {};
    }
    return decrypted;
}

std::vector<uint8_t> CryptoService::encryptWithPassphrase(const std::string& data, const std::string& passphrase, const std::vector<uint8_t>& salt) {
    std::string saltStr(salt.begin(), salt.end());
    auto key = deriveKeyFromPassphrase(passphrase, saltStr, 16);
    if (key.empty()) return {};

    auto encrypted = encryptLegacyPayload(data, key);
    wipe(key);
    return encrypted;
}

std::vector<uint8_t> CryptoService::encryptLegacyPayload(const std::string& data, const std::vector<uint8_t>& key) {
    std::vector<uint8_t> dataBytes(data.begin(), data.end());

    // Padding for size to be multiple of 16
    size_t padding = 16 - (dataBytes.size() % 16);
    dataBytes.insert(dataBytes.end(), padding, static_cast<uint8_t>(padding));

    auto result = encryptAES(dataBytes, key);
    wipe(dataBytes);
    return result;
}

std::string CryptoService::decryptWithPassphrase(const std::vector<uint8_t>& encryptedData, const std::string& passphrase, const std::vector<uint8_t>& salt) {
    if (encryptedData.empty() || encryptedData.size() % 16 != 0) return {};
    std::string saltStr(salt.begin(), salt.end());
    auto key = deriveKeyFromPassphrase(passphrase, saltStr, 16);
    if (key.empty()) return {};
    auto decrypted = decryptAES(encryptedData, key);
    wipe(key);
    if (decrypted.empty()) return {};

    const auto padding = decrypted.back();
    std::string result;
    if (padding > 0 && padding <= 16 &&
        std::all_of(decrypted.end() - padding, decrypted.end(),
                    [padding](uint8_t byte) { return byte == padding; })) {
        result.assign(decrypted.begin(), decrypted.end() - padding);
    }
    wipe(decrypted);
    return result;
}

std::vector<uint8_t> CryptoService::generateSalt(size_t saltSize) {
    return generateHardwareRandom(saltSize);
}

std::vector<uint8_t> CryptoService::generateChecksum(const std::string& data, size_t size) {
    uint8_t hash[32];
    if (!size || size > sizeof(hash)) return {};
    if (mbedtls_sha256_ret(reinterpret_cast<const uint8_t*>(data.data()), data.size(), hash, 0) != 0)
        return {};
    return std::vector<uint8_t>(hash, hash + size);
}
