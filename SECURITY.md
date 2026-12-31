# Security and support

CardPuter Password Manager stores vaults on microSD and types the selected field over USB or Bluetooth. For new vaults, use **V2** with a long, unique master passphrase. Keep a private backup separate from the Cardputer.

The maintainer [tested the firmware](docs/TESTING.md) on the original K132 with macOS. There has been no independent security audit. Older previews do not receive backports.

## Password visibility

**Account passwords are visible during creation and editing**. By default the master password is masked, and pressing **v** shows a saved password for five seconds. The timer applies only to the saved field. **Settings → Pass mask** is device-wide and accessible before opening a vault. Anyone using the device can change it. **Off (saved)** shows saved passwords automatically. **Off (all)** also shows the master password as you type. Look for the **Master visible** warning before typing. Choose a timed mode to restore masking for saved and master passwords. Length, usernames, notes, file names and service names can still be visible. Closing a vault clears application state. Physical erasure of RAM is unverified.

In USB mode, **OK** on the field screen sends the selected text to the active USB host, even while masked. Use a trusted host and check that the intended field has focus before sending. Keep the device, launcher, card, recovery files and private backups under your control.

Tap **OK** to type only. Holding **OK** for at least 700 ms on User or Pass requests an extra Enter on release. Bluetooth asks for confirmation. This can submit a form. Check the focused window first. The firmware cannot verify the text received by the host.

## Bluetooth output

Pair only with a trusted host. Verify the active field before confirming each Bluetooth send. The displayed address suffix is a reminder and can change. A masked field still types its full value. The firmware requests authenticated pairing and stores bonds on the device. Locking the vault leaves the Bluetooth link and saved bonds in place. Switch Output to USB to disconnect. Use BLE devices to remove a bond and forget the Cardputer on the host as well. The LED indicates output state only. Testing was internal. See the [device results and limitations](docs/TESTING.md).

## Session safeguards

The first key after screen timeout wakes the display. Press OK again to send a field. Both Off modes ask for confirmation before you start opening or creating a vault. Cancel and select a timed mask if the setting is unexpected.

If a file has changed since opening it, saving stops and the session closes. Preserve all copies. The change check only covers the current session and assumes one writer. If a write fails, keep all files, including any .prev and .next copies.

## 1.2.0 storage

V2 is the default for creation and uses `.vaultv2`. Existing RC1 `.vlt2` files keep their name. The CPV2 header selects a fixed layout and 600,000 PBKDF2-HMAC-SHA256 iterations with a 16-byte salt. Mbed TLS AES-256-GCM protects a random data key and the vault contents with separate 12-byte IVs and 16-byte tags. The header is authenticated. Saves reuse the unlocked data key with a fresh IV. Locking clears the session key. A complete older file can still be restored without detection after locking.

The firmware seeds Mbed TLS CTR-DRBG before peripheral initialization. A later reseed request fails closed and requires restarting the device. The hardware configuration, key lifetime and final storage implementation still need independent assessment.

After you unlock an original `.vault`, **Continue** keeps using the legacy format, including for edits. **Upgrade** makes a separate V2 copy. Changes do not sync between copies. Choose a long, unique master passphrase. We recommend at least 15 characters. The editor accepts 3 to 128 printable ASCII characters. Short secrets offer less protection if the card is lost. The app verifies the reopened copy against the original JSON. Keep the original private. Its protections are unchanged and 1.1.0 cannot open the copy. Existing destinations are never overwritten during conversion. The maximum serialized payload is 32 KiB. Larger vaults require a separate migration plan.

## Legacy vaults and backups

Original remains available for 1.1.0 compatibility. Its writer uses AES-ECB and a separate checksum. It does not provide authenticated encryption. See [OWASP storage guidance](https://cheatsheetseries.owasp.org/cheatsheets/Cryptographic_Storage_Cheat_Sheet.html#cipher-modes). Version 1.1.0 keeps the existing format. It performs no automatic conversion.

Before upgrading, back up the original vault. Reopen the V2 copy with its new master passphrase and check your entries. Changes to the V2 copy do not update the original, so refresh your backup after edits.

## Reporting a concern

Use GitHub's **Security → Report a vulnerability** if available. If the button is missing, request a private reporting channel from the maintainer without posting sensitive details. Include the build, board revision, operating system and a minimal description using invented examples. Keep passwords, vault files, recovery files, serial numbers and unredacted screenshots out of reports and logs.
