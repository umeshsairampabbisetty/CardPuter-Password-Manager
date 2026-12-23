# CardPuter Password Manager

Manage vaults on microSD and type a selected field over USB with the **original M5Stack Cardputer (K132)**.

**[Download 1.1.0 for M5Launcher](https://github.com/umeshsairampabbisetty/CardPuter-Password-Manager/releases/tag/1.1.0)** · [Source code](https://github.com/umeshsairampabbisetty/CardPuter-Password-Manager/tree/1.1.0) · [Security notes](SECURITY.md)

Choose `CardPuter-Password-Manager-1.1.0-K132-app-only.bin` for an existing compatible M5Launcher setup. It has no bootloader or partition table. **Do not use it for a standalone flash.**

Use **dummy credentials only** while security review is pending. Account passwords are visible during editing.

## What's improved

- Enter uppercase B, Z, C and M and the `%` symbol correctly.
- Hold **Fn** and press **Left** or **Right** to move the cursor.
- Set the reveal timer under **Settings → Pass mask**. Press **V** to show or hide a saved password.
- Match your computer's keyboard layout and try **Settings → USB test** in a blank document.

On the field screen, **OK** types the selected value into the active window, even when masked. If your Mac misses the keyboard after a battery start, connect the USB data cable with the Cardputer switch **OFF**.

## Development build

1.2.0-rc2 opens the SD browser directly. Choose **V2** (recommended, `.vaultv2`) or **Original** (faster, less secure, `.vault`). After unlocking an original vault, choose **Upgrade** to make a separate V2 copy or **Continue** to edit the original. RC1 `.vlt2` files still open. See [migration limits](SECURITY.md#120-rc2-storage) and [device checks](docs/TESTING.md) before testing.

## Build from source

With PlatformIO Core 6.1.18 installed, run `pio run -e m5stack-stamps3` from the project root. The app is in `.pio/build/m5stack-stamps3/firmware.bin`.

## Credits

Thanks to [geo-tp](https://github.com/geo-tp/Password-Manager) for the original project and to the [contributors and testers](https://github.com/umeshsairampabbisetty/CardPuter-Password-Manager/blob/1.1.0/README.md#thank-you) who helped improve it.

[Testing](docs/TESTING.md) · [MIT license](LICENSE) · [Third-party notices](docs/NOTICES.md)
