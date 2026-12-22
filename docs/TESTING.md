# Testing on the original Cardputer K132

Use disposable data and a spare microSD. Keep the previous working image and a private backup. Never post vaults, passwords, recovery files or device identifiers.

## Check USB typing

1. Set the same keyboard layout on the host and Cardputer. For the fixed sample use English (US) with host Caps Lock off.
2. Open a blank document or download the [offline checker](../tools/USB-Check.html) and open it locally. Focus the sample field. Choose **Settings → USB test** and press **OK** once.
3. Expect `BbZzCcMm%5@#"?` exactly once, without Enter. Check that cancel, unplugging and reconnecting never type on their own.
4. Compare connecting with the switch off, connecting after starting on battery and reconnecting while powered. Report the [sample result](../.github/ISSUE_TEMPLATE/usb-test.md) for each separately.

## Check the editor and vault

- Open **Settings → Editor test**. From the end of `Cardpter`, press **Fn + Left** three times. Release Fn, insert `u` and press **OK**.
- Create two disposable vaults. Edit one of two identical entries, save, reopen and check that only the intended entry changed. Check that switching vaults clears the previous selection.
- Verify the password reveal timer and vault lock after a restart. Let an edit time out, then check that unlocking requires the master password and the unfinished edit is gone. See [visibility settings](../SECURITY.md).

## If a save fails

Stop editing and preserve all versions privately. A `.vault.next` file may contain a staged save. A `.vault.prev` file may contain the prior version. Keep the original as well. Do not delete or overwrite any of them. Test recovery only on copies.

## Run the automated checks

After [building the application](../README.md#build-from-source), use Python 3.12, Node.js and a C++17 compiler with AddressSanitizer and UndefinedBehaviorSanitizer.

```sh
python tools/check-build.py
node tests/host/usb-check.test.cjs
CXX=clang++ sh tests/host/run.sh
```

The [CI workflow](../.github/workflows/checks.yml) includes the host Mbed TLS round trip and the USB probe build. Host checks cannot confirm device behavior.
