# SaveBridge Wii v0.4.5 Beta for Wii and Dolphin Emulator

Browse installed and backed-up Miis by face, then choose individual Miis to merge. SaveBridge draws eight portraits per page directly from the Mii records. The portraits work offline and approximate the Mii Channel’s appearance.

| Installed Miis | Backed-up Miis |
| --- | --- |
| ![Installed Miis on page 1 of 5, showing slots 1–5 and 7–9](docs/screenshots/mii-installed.png) | ![Backed-up Miis on page 1 of 5, showing the same eight Miis in their original slots](docs/screenshots/mii-backup.png) |

### Find the right Mii

Open **Mii Manager → View installed Miis** or **View backup Miis**. Each card shows the name, original slot and saved gender (blue ♂ or pink ♀). Use **+** and **−** to page through the grid. Press **A** to check the ID when names or faces look alike.

### Choose individual Miis

![Individual Mii selection with slots 9 and 14 checked and Continue showing two selections](docs/screenshots/mii-selected.jpg)

In **Restore selected Miis**, press **A** to toggle a checkmark. Selections stay checked across pages and when switching to **List**. Choose **Continue** to review or **B** to cancel. For games that rely on specific Mii positions, see [Mii restore modes](README.md#mii-restore-modes).

### Install or upgrade

Download **SaveBridge-Wii-v0.4.5-beta.zip** from Assets. Use the Homebrew ZIP rather than GitHub’s source archives.

- **Wii** — Extract to the root of a FAT32 SD card or USB drive and start SaveBridge Wii from the Homebrew Channel.
- **Dolphin Emulator** — Use an [emulated SD card](README.md#using-savebridge-in-dolphin-emulator) for snapshots and launch `apps/savebridge_wii/boot.dol`.

Keep your existing `savebridge/` folder. The snapshot format is unchanged. **Before restoring**, make a verified full backup of the destination NAND and confirm that you can recover it.

### Testing

In an isolated Dolphin 2612 profile with emulated SD storage, the grid showed 40 installed Miis and 39 in backup 0002. All 40 installed gender icons matched the stored flags. The selection test stopped before writing a restore. All 15 host test suites passed. Physical Wii testing of v0.4.5 is pending.

`boot.dol` SHA-256 `1dbada7e1a3624fbd000ea751abad03177570caf9fa6547ecb91bc14c7f80b70`
