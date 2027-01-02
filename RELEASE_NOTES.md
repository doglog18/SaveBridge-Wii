# SaveBridge Wii v0.4.6 Beta

Back up one save, a page of Miis or everything on your Wii. The dashboard now labels the two combined actions **Back Up All Miis & Game Saves** and **Restore All Miis & Game Saves**.

![SaveBridge Wii v0.4.6 Beta in 16:9](docs/screenshots/v046/home-wide.png)

### Install on Wii or Dolphin

Download **SaveBridge-Wii-v0.4.6-beta.zip** under Assets. Extract it to the root of a FAT32 SD card or USB drive for the Homebrew Channel. In Dolphin, enable the emulated SD card and open `apps/savebridge_wii/boot.dol`. When upgrading, replace the app files and keep your `savebridge/` directory.

> **Before restoring**, make a verified full NAND backup and check your recovery method. In Dolphin, back up the user folder. Verify your snapshot and review the preflight before confirming any writes.

### What changed

- **Dashboard and settings.** The rounded buttons, larger Nunito font and animated highlights support 4:3 and 16:9. Save your screen format, animations, artwork priority, default view and Wii Remote vibration on the selected device.
- **Games and Miis.** Back up or restore all supported content together, all games alone or all Miis alone. Use the selected actions for one or more games or Miis. Selected Mii backups preserve IDs and source slots and support merging only.
- **Selection grids.** Select page and Clear page affect the eight visible cards or the remaining cards on the last page. Continue shows the total across pages. Switch to List to select or clear all pages.
- **Backup browser.** Automatic Game_Backup, Mii_Backup, Full_Backup and Rollback names identify the contents. Icons, dates and counts help distinguish snapshots. Restore menus filter out incompatible sources.
- **Verification and recovery.** New backups are checked automatically. Compare installed saves with the backup before confirming. Review separate results for game saves, Miis and metadata, and use Rollback Manager to inspect recovery copies.
- **Storage.** See Wii block counts and KiB, SD or USB capacity and NAND requirements. Restore checks account for staging, rollback space, clusters and file entries. A successful check cannot reserve space.
- **Game artwork and status.** SaveBridge reads custom USB Loader GX cover paths on the selected device and can use native save banner icons. The installed game grid shows Saved, Changed, No backup or Check.
- **Mii portraits.** Open eyes have visible whites, irises and pupils. Inspect a larger portrait, slot, Create ID and identity status when reviewing duplicates or conflicts.

| 4:3 dashboard | Display and control settings |
| --- | --- |
| ![4:3 dashboard](docs/screenshots/v046/home-standard.png) | ![Display and control settings](docs/screenshots/v046/settings.png) |

| Choose by cover | Select individual Miis |
| --- | --- |
| ![Choose by cover](docs/screenshots/v046/covers.png) | ![Select individual Miis](docs/screenshots/v046/miis.png) |

| Browse backups | Review changes before restoring |
| --- | --- |
| ![Browse backups](docs/screenshots/v046/snapshots.png) | ![Review changes before restoring](docs/screenshots/v046/compare.png) |

### Testing

All 16 host test suites passed. The final dashboard was tested at 4:3 and 16:9 in separate Dolphin 2612 profiles. Earlier v0.4.6 builds verified snapshots and restored Wii Sports and Super Mario Galaxy from emulated SD. The restored files matched their reference copies and the Mii database stayed unchanged. Physical Wii and USB tests for this version are pending.

[Illustrated guide](https://github.com/doglog18/SaveBridge-Wii/blob/v0.4.6-beta/README.md) · [Changelog](https://github.com/doglog18/SaveBridge-Wii/blob/v0.4.6-beta/CHANGELOG.md)

**SHA-256 for boot.dol** `8fe56c0d3e64d77523530227c2ba3ee78d965539b0f6d17cd65d7ae7672f5e46`
