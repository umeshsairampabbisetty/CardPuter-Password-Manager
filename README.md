# CardPuter Password Manager

Manage vaults on microSD and type a selected field over USB or Bluetooth with the **original M5Stack Cardputer (K132)**.

**[Download 1.4.0 for M5Launcher](https://github.com/umeshsairampabbisetty/CardPuter-Password-Manager/releases/tag/1.4.0)** · [Source code](https://github.com/umeshsairampabbisetty/CardPuter-Password-Manager/tree/1.4.0) · [Security notes](SECURITY.md)

Choose `CardPuter-Password-Manager-1.4.0-K132-app-only.bin` for an existing compatible M5Launcher setup. It has no bootloader or partition table. **Do not use it for a standalone flash.**

[Internal testing](docs/TESTING.md) covered the original K132 and macOS. No independent audit has been completed. Use disposable credentials only. Account passwords are visible during editing.

## Bluetooth keyboard

USB is selected at startup. For Bluetooth, set both keyboards to **English (US)**, then select **Settings → Output**. Choose **K132 Vault** on your host. Enter the host passkey on the Cardputer if prompted, then approve the host. Try **Settings → BLE test** in a blank local document.

- Press **OK** on a field, check the destination, then confirm. Bluetooth supports up to 128 printable US ASCII characters. A disconnect stops typing. Check for partial text before retrying.
- The approved host has a 90-second reconnect window. To change hosts or retry after timeout, switch **Output** to USB and select Bluetooth again. In USB mode, **BLE devices** lets you forget a saved host.
- **LED level** offers Off, 25% (default), 50%, 75% and 100%. Green means USB selected. Blinking cyan means pairing. Blue means ready and blinks while typing. Blinking amber means reconnecting. Red means stopped.

## Controls

- Tap **OK** to type a field. On **User** or **Pass**, hold **OK** for at least 700 ms and release to type the value followed by **Enter**. This can submit a form. Bluetooth asks for confirmation.
- Hold **Fn** and press **Left** or **Right** to move the cursor.
- Set the reveal timer under **Settings → Pass mask**. Press **V** to show or hide a saved password.
- Match your computer's keyboard layout and try **Settings → USB test** in a blank document.

In USB mode, **OK** types the selected value into the active window, even when masked. If your Mac misses the keyboard after a battery start or reconnect, connect the USB data cable with the Cardputer switch **OFF**.

## Vault formats

Open SD Vault goes directly to the browser. Choose **V2** (recommended, `.vaultv2`) or **Original** (faster, less secure, `.vault`). After unlocking an original vault, choose **Upgrade** to make a separate V2 copy or **Continue** to edit the original. RC1 `.vlt2` files still open. See [migration limits](SECURITY.md#120-storage) and [device checks](docs/TESTING.md) before testing.

## Build from source

With PlatformIO Core 6.1.18 installed, run `pio run -e k132-ble-preview` from the project root. The app is in `.pio/build/k132-ble-preview/firmware.bin`.

The release retains the tested environment name. The default PlatformIO environment builds the USB-only variant.

## Credits

Thanks to [geo-tp](https://github.com/geo-tp/Password-Manager) for the original project and to the [contributors and testers](https://github.com/umeshsairampabbisetty/CardPuter-Password-Manager/blob/1.1.0/README.md#thank-you) who helped improve it.

[Testing](docs/TESTING.md) · [MIT license](LICENSE) · [Third-party notices](docs/NOTICES.md)
