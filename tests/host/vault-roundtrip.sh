#!/bin/sh
set -eu
CXX=${CXX:-c++}
MBEDTLS_ROOT=${MBEDTLS_ROOT:-}
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -f "$tmp/vault" "$tmp/example"; rmdir "$tmp"' EXIT
if [ -n "$MBEDTLS_ROOT" ]; then
    set -- "-I$MBEDTLS_ROOT/include" "$MBEDTLS_ROOT/library/libmbedcrypto.a"
else
    set -- -lmbedcrypto
fi
# Production services come first. Only the board interfaces and storage are host doubles.
"$CXX" -std=c++17 -funsigned-char -O0 -g0 -DHOST_VAULT_TEST \
    -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
    -Isrc -Itests/host/fakes -Itest -I.pio/libdeps/m5stack-stamps3/ArduinoJson/src \
    tests/host/vault-roundtrip.cpp src/Controllers/VaultController.cpp \
    src/Selectors/ConfirmationSelector.cpp src/Selectors/HorizontalSelector.cpp \
    src/Selectors/StringPromptSelector.cpp src/Selectors/VerticalSelector.cpp \
    src/Services/ProtectedVault.cpp src/Services/CryptoService.cpp src/Services/NvsService.cpp \
    src/Services/EntryService.cpp src/Services/CategoryService.cpp src/Repositories/*.cpp \
    src/Transformers/JsonTransformer.cpp src/Transformers/ModelTransformer.cpp \
    "$@" -o "$tmp/vault"
"$tmp/vault" "$tmp/example"
node tests/host/vault-interop.cjs "$tmp/example"
