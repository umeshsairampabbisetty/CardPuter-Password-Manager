# Testing on the original Cardputer K132

Use disposable data and a spare microSD. Keep the previous working image and a private backup. Never post vaults, passwords, recovery files or device identifiers.

## Check USB typing

1. Set the same keyboard layout on the host and Cardputer. For the fixed sample use English (US) with host Caps Lock off.
2. Open a blank document or download the [offline checker](../tools/USB-Check.html) and open it locally. Focus the sample field. Choose **Settings → USB test** and press **OK** once.
3. Expect `BbZzCcMm%5@#"?` exactly once, without Enter. Check that cancel, unplugging and reconnecting never type on their own.
4. Compare connecting with the switch off, connecting after starting on battery and reconnecting while powered. Report the [sample result](../.github/ISSUE_TEMPLATE/usb-test.md) for each separately.

## Check 1.4.1 field gestures and vault choices

- Use a blank local document with dummy data. On both USB and Bluetooth, tap OK on User and Pass. Expect one copy of the value without Enter. Hold OK for at least 700 ms and release. Expect one copy followed by one Enter. Try a masked password too. A held Note or sample test should never append Enter.
- On Bluetooth, verify the prompt explicitly mentions Enter for the long press. Cancel once and check for no output. Interrupt a long dummy field mid-send. Check for no trailing Enter and no automatic replay after reconnect.
- With the screen off, hold OK to wake and release. Expect no typing. Check that Recommended stays above v2 as you change selection. v2 shows Very secure in green above 9 second unlock in orange. Original shows Less secure in red above 1 second unlock in green. Both times are estimates. The legacy Upgrade and Continue explanations should remain neutral.

## Check Bluetooth on 1.3.1

1. Start in USB mode. Choose English (US), select Bluetooth under Output and approve the intended host. Run BLE test using the same blank document and sample as above.
2. Cancel a dummy field send. Confirm a second request and check for exactly one copy. Disconnect while a confirmation is open. Reconnect within 90 seconds and check that the old confirmation cannot type.
3. Verify that disconnecting during typing stops further input, with no replay or USB fallback. Check timeout, return to USB, then cancel and confirm forgetting a test host separately.
4. Check all LED levels, restart with Off selected, and verify that the screen brightness remains independent.

## Check list navigation on 1.3.1

- Search a disposable vault with duplicate names and more than four matches. Wrap to the last page and confirm that opening, editing and deleting affect only the selected row. Clear the search and reopen the vault to check the saved result.
- Browse several SD folders, then return to a previous folder. The browser reads its contents again to keep memory use bounded.

## Check the editor and vault

- Open **Settings → Editor test**. From the end of `Cardpter`, press **Fn + Left** three times. Release Fn, insert `u` and press **OK**.
- Create two disposable vaults. Edit one of two identical entries, save, reopen and check that only the intended entry changed. Check that switching vaults clears the previous selection.
- Verify the password reveal timer and vault lock after a restart. Let an edit time out, then check that unlocking requires the master password and the unfinished edit is gone. See [visibility settings](../SECURITY.md).

## 1.2.0 acceptance

- Back up the launcher and use a spare card with a disposable 1.1.0 file. Choose Continue and check that opening alone leaves the file unchanged. Verify an edit reopens in the original format. Cancel conversion and check that the card is unchanged. Confirm conversion, choose a different dummy master and compare the old file byte for byte. Confirm a second conversion cannot replace the copy.
- Restart. Open the .vaultv2 copy, edit one duplicate and reopen. Record the time for create, unlock and save. Check larger dummy vaults and a nearly full spare card. Preserve all files if an error occurs.
- Verify physical recovery on a separate test setup before distributing a standalone package. Validate the exact image, installer write range and same-device restoration separately.

## Check session safeguards

- Set Screen off shorter than Vault lock. In a saved dummy field, wait for the screen to darken. The first OK should only wake it. A second deliberate OK should type once. Repeat at a confirmation prompt and check that waking accepts nothing.
- Try each Off mode. Start opening or creating a vault, cancel the warning and check that no password appears. Restore the five-second mask afterwards. Lock while editing and confirm the unsaved edit disappears.
- Use the host tests for changed files and failed preference writes. Never remove a card during a write.

## If a save fails

Stop editing and preserve all versions privately. A `.vaultv2.next` file may contain a staged save. A `.vaultv2.prev` file may contain the prior version. Keep the original as well. Do not delete or overwrite any of them. Test recovery only on copies.

## Run the automated checks

After [building the application](../README.md#build-from-source), use Python 3.12, Node.js and a C++17 compiler with AddressSanitizer and UndefinedBehaviorSanitizer.

```sh
python tools/check-build.py
node tests/host/usb-check.test.cjs
CXX=clang++ sh tests/host/run.sh
```

The [CI workflow](../.github/workflows/checks.yml) includes the host Mbed TLS round trip and the USB probe build. Host checks cannot confirm device behavior.

## Internal validation for 1.3.1 on 29 December 2026

Source tree `54746ff4dcadc3280739fe40701a9ba4c7f451c9`. The local K132 BLE application matched the release app byte for byte (1,325,040 bytes, SHA-256 `53231aa0f293af76ba54e4e5db006411a439d717cbfa952b7783fdb78d3d19d9`). This check covers the application only.

### S1 — Threat model

| Boundary and risk | Expected protection | Remaining exposure |
| --- | --- | --- |
| Removed SD card or substituted save | V2 authenticates records and checks for changes during a session | An older valid copy can reopen after locking. Upgrade retains the less protected legacy file. Keep backups private. |
| Interrupted save or full card | Verify staged writes and preserve recovery copies | Simulated storage cannot establish physical power-loss behavior. |
| Unattended keyboard or visible display | Wake consumes the first key and lock clears session state | Mask settings can change before unlock. Editing shows passwords. RAM erasure remains unverified. |
| USB or paired Bluetooth host | Deliberate send, fresh BLE confirmation and no automatic replay | Masked fields still type. Verify focus. Locking leaves BLE bonds and the link intact. |
| Device, launcher and host software | Check the intended application against the release digest | Trusted software and physical custody are assumed. A matching digest cannot establish either. |

### S2 — Host results

Apple Clang 21.0.0 with AddressSanitizer and UndefinedBehaviorSanitizer reported no failures in these suites. Counts overlap.

| Suite | Passing groups | Coverage |
| --- | ---: | --- |
| Default | 26 | Input, timeouts, parsing, simulated USB and storage faults including 769 write cutoffs |
| BLE enabled | 29 | Shared cases plus confirmation, disconnect, reconnect and replay handling |
| Vault | 9 | Mbed TLS round trips, rejected inputs, legacy copy and reopen, Node/OpenSSL interoperability |

The offline checker, BLE sample and key mapping, reconnect timer, LED levels and five standalone packaging tests also passed. Packaging tests used the default configuration. No hardware was attached.

Clang static analysis of controllers, selectors and UsbService raised one likely false positive in VaultController.cpp at line 414. Legacy JSON must be nonempty and the compared lengths must match. ProtectedVault.cpp also requires a record larger than its overhead before successful unlock, so contents() returns non-null data there. Recheck if those contracts change.

Additional commands after the default host run, with the BLE build available and MBEDTLS_ROOT pointing to a built host Mbed TLS checkout (tested at `2fc8413bfcb51354c8e679141b17b3f1a5942561`).

```sh
python tools/check-build.py --env k132-ble-preview
BLE_PREVIEW=1 CXX=clang++ sh tests/host/run.sh
CXX=clang++ sh tests/host/vault-roundtrip.sh
python tests/host/ble-sample.py
python tests/host/test_standalone.py
```

### S3 — Original K132, macOS, 31 December 2026

The tester reported passes for all eight 1.3.1 groups (persistence, visibility, lock, USB output safety, Bluetooth, migration, backup recovery and regression), with no skips. No crash result or image digest was supplied. These observations apply to the tested configuration only.

- USB worked when connected with the switch off. Battery-first attachment and powered reconnect failed. The cause is unconfirmed.
- Waking sometimes changed screens, including during vault creation. Determine whether this happens before the lock deadline. Screen-off alone should keep the prompt. Lock must discard unsaved input.
- Wrong master passwords were rejected without clear feedback. Uppercase S and digit 8 were hard to distinguish.
- V2 create, unlock and save each reportedly took over a minute. Measure an ordinary save within an unlocked session separately from reopening.

The tester reported that the S3 follow-up passed short master input, S/8 readability, wake at 35 seconds, lock at 70 seconds and V2 create, unlock and save. No numerical timings were supplied, so the earlier latency report remains unverified. Creation includes the initial write, unlock measures processing after master submission, and save measures serialization through SD close.

The tester confirmed that the S3b notice fixed the three-second error timeout. The tester also reported success with S3c, which added hold-to-Enter and color-coded format choices. These are maintainer reports, with no separate per-transport timing logs. The 1.4.0 release changes the S3c firmware version label only. The release binary has its own digest and has not been separately tested on hardware.

Use the checklists above with disposable data. Record the image digest, host OS, connection order and pass or fail for each case. Include a restart and restore from a private test backup, verify the original file after migration, and test stale confirmations after BLE reconnect. Record battery-first USB detection separately. Keep real credentials out of logs. These internal results do not constitute an independent audit.

### 1.4.1 RC1 on original K132

The U2 trial reported approximately 8.5 seconds for unlock. The RC1 estimate is based on that trial. The startup benchmark is removed. The V2 file format and 600,000 iterations are unchanged.

On host, the 1.4.0 and simulated RC1 writers produced identical synthetic records using the same deterministic test randomness and 3, 63, 64, 65 and 128 byte master inputs. Both readers reopened those records. The simulated ROM path also passed the migration and Node/OpenSSL check. Simulation cannot verify actual chip timings.

On device, time a 1.4.0 V2 unlock, reject a wrong master, create and edit a test vault, restart and reopen it, then upgrade a copy of an Original vault. Check both files afterwards. Record migration separately because it also reopens the new file.

### 1.4.1 release

The maintainer reported success with RC1 on the original K132. RC2 changed the vault picker and version label. The final source differs from RC2 in the lowercase v2 label and notice, the firmware version string and documentation. The final binary has no separate device timing measurement.
