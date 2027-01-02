# SaveBridge Wii

**Back up, clone and migrate game saves and Miis on Wii and Dolphin Emulator.**

SaveBridge Wii backs up and restores supported game saves and the Mii database. Use a FAT32 SD card or USB drive on an original Wii. In **[Dolphin Emulator](#using-savebridge-in-dolphin-emulator)**, use an emulated SD card. It can create missing save directories for eligible, already-registered disc titles without first launching the game.

> **Beta — real NAND writes.** Make a verified, full NAND backup of the destination Wii and establish a working recovery method before restoring anything. SaveBridge snapshots are not full NAND backups. Keep the original snapshot somewhere separate. Never interrupt power or remove storage during a restore.

## v0.4.6 Beta • Test build

- The new rounded interface uses Nunito ExtraBold (see LICENSE.Nunito). Press Up on the top dashboard row to open Settings with A. Animation, screen format (System, 4:3 or 16:9), artwork, vibration and view preferences are saved on the selected device.
- **Game Save Manager** mirrors Mii Manager. **Back up all games** copies every initialized save. **Restore all games** reviews every eligible game in one chosen backup. Both leave Miis alone, even with a combined backup. Use the selected options for a subset, or View installed games and View backup games to browse. Both the game and Mii selection grids have **Select page** and **Clear page** for the visible cards only. Continue counts all pages. Press A on individual cards to adjust your selection, then choose **Continue** to review. Selecting games alone leaves Miis out.
- **Mii Manager → Back up selected Miis** saves only checked local Miis in a numbered backup. Press A to select one or more portraits, choose Continue and review the names and slots. Use **Restore selected Miis** to merge the records back. Existing Miis keep their slots and edits.
- **Backups** run a second scan after writing. Review the automatic verification result and open the detailed report for individual archives, Mii checksums and sidecars. Missing optional metadata can still produce warnings.
- **Restore** compares installed and archived saves side by side. Matching sizes alone do not determine equality. Review every page before the separate NAND confirmation.
- **Game grid** shows Wii blocks for the highlighted save and checks installed games against their latest local backups. Restore comparisons show blocks and KiB. Each file rounds up to a 16 KiB NAND cluster, then eight clusters make one display block.
- **USB Loader GX** custom 2D and 3D cover directories are detected on the selected volume.
- **Game artwork** uses local covers first, falling back to the first native save icon from `banner.bin`. Switch the priority in Settings. Missing or invalid artwork does not prevent selection.
- **Mii Manager** shows the highlighted Mii’s identity status. Press A while browsing for a larger portrait, slot and Create ID. A duplicate or conflicting ID requires review. No automatic deletion occurs.
- **Tools & Diagnostics → Settings** remembers artwork priority, grid or list and remote vibration on the selected device in `savebridge/sbw-ui.cfg`.

### Storage checks

Backup and restore paths check free space on the selected SD or USB volume. Restore planning also checks NAND clusters and file entries, staging, rollback copies and a safety margin. The estimates are conservative and can reject a batch that might fit. Split a large selection or free space and rerun preflight. Unknown capacity blocks the affected operation. Changes after the check, filesystem limits, device errors and power loss can still interrupt a write. Keep a verified full NAND backup and a recovery method. Physical Wii testing of this version is pending.

[Previous release · v0.4.5 Beta](https://github.com/doglog18/SaveBridge-Wii/releases/tag/v0.4.5-beta) · [Mii previews and gender icons](#mii-previews-and-gender-icons) · [Changelog](CHANGELOG.md)

**Moving saves linked to Miis?** Choose **Match backup slots** to preserve backup positions while keeping all local Miis. To repair an earlier merge, choose **Mii Manager → Restore all Miis → select the original backup → Match backup slots**. Review any moves first. A local game may rely on the current slot of a Mii.

![SaveBridge Wii v0.4.5 Beta dashboard with SD status, free space and eight menu tiles](docs/screenshots/home.jpg)

*All screenshots show SaveBridge Wii v0.4.5 Beta running in isolated Dolphin profiles. Select any image to enlarge it.*

## Back up, clone or migrate your Wii saves

Whether you're protecting years of game progress, setting up a second Wii, or replacing an aging console, SaveBridge Wii gives you a single place to manage your saves and Miis.

| What do you want to do? | How SaveBridge Wii helps |
|---|---|
| **Back up your Wii saves** | Save individual games, selected games or all supported saves and your Mii database to SD or USB. Keep multiple numbered snapshots and verify their integrity. |
| **Clone your saves to another Wii** | Copy supported save data and original Mii identities to a second console while leaving the source intact. Restore the entire Mii database or merge Miis with those already on the destination. |
| **Migrate to a replacement Wii** | Transfer a snapshot of supported game progress and Miis to your replacement console. For eligible, already-registered disc titles, create missing save directories without first starting each game just to make a save. |
| **Recover lost or changed saves** | Restore a previously saved snapshot or use verified rollback copies to recover supported data after an unwanted change. |

**Back up once, restore to another Wii, and keep the original backup.** Review the preflight and final report to see which items succeeded, failed or were skipped. See [Migrating a Wii](#migrating-a-wii) for the step-by-step process.

Here, cloning means copying supported game saves and Mii data, not duplicating the entire console or NAND. Games, installed channels and console-specific credentials are not cloned. Some titles or game-specific Mii associations may require additional steps or may not transfer.

## Why choose SaveBridge Wii over SaveGame Manager GX?

SaveGame Manager GX is a useful, established save and Mii management tool. SaveBridge Wii is designed specifically to make moving from one original Wii to another easier, with less manual setup and greater control over what happens to your existing data.

- **No need to launch every game first.** SaveGame Manager GX's [documented restore workflow](https://www.wiibrew.org/wiki/SaveGame_Manager_GX#How_to_use) requires an existing save on the destination Wii. SaveBridge can create missing saves directly for eligible, already-registered disc titles with validated source ownership metadata, avoiding the extra step of starting each game solely to create a blank save.
- **Preserve original Mii identities and data.** Replace mode restores the complete source Mii database byte for byte, including original IDs and slot positions. Merge mode retains existing destination Miis and their IDs, imports missing identities without deliberately overwriting occupied slots, and preserves destination Parade/hidden data. Selective merge lets you choose which Miis to bring over. This is intended to help retain Mii-linked game progress, although individual games' associations are not guaranteed.
- **Migrate Miis and game saves together.** Use a single backup or restore workflow, or select individual games and Miis as needed.
- **Know exactly what happened.** Readable game names, optional cover artwork, preflight checks, independent backup verification, detailed success/failure/skip counts, and verified rollback copies make larger migrations easier to manage.

**Important:** Neither tool is a substitute for a verified full NAND backup. SaveBridge does not install games or register missing titles; unsupported titles and some disc listings may still require a first launch. SaveGame Manager GX also supports Mii transfers, and this comparison does not imply that it cannot preserve any Mii data. SaveBridge's emphasis is preserving original identities and giving users explicit replace/merge choices for console-to-console migration.

## Features

- Graphical dashboard, Wii Remote pointing and button navigation, live progress bars, clear result cards, and selected-volume free space.
- Manage backups by date, size, game/Mii count, and individual archive details; independently verify archive and metadata integrity.
- Back up or restore multiple selected games as one batch; selectively merge individual Miis without changing destination-only Miis.
- Dedicated rollback manager to verify saved rollback archives and restore an existing game or the Mii database, with separate confirmation.
- Default eight-game (4×2) cover grid using optional locally supplied PNG artwork; list view available; no covers bundled or downloaded.
- Back up or restore Miis and all supported game saves in one workflow, with a preflight review.
- Back up, restore or browse individual game saves and Miis.
- Game names from installed/archived save banners, with an offline title database and ID fallback. Individual game lists are sorted alphabetically; original title IDs stay visible.
- Paged completion reports with successful, failed, skipped and not-attempted totals; separate Mii, save, metadata and listing outcomes.
- Offline [Mii previews and gender icons](#mii-previews-and-gender-icons) for installed Miis, snapshots and individual selection.
- Mii restore modes: **Replace** (exact source database), **Merge** (keep occupied local slots), or **Match backup slots** (keep local Miis and reproduce backup positions).
- Create missing save data for eligible titles using verified source ownership metadata and the destination title UID.
- Copy original disc listing metadata when eligible, so a restored save may appear in Wii Data Management before first launch.
- Skip byte-identical saves; verify actual replacements and retain rollback copies.
- FAT32 SD/USB support, progress and result screens, read-only backup preflight, diagnostic logs, and per-restore journals.

## Download and install

Download the current beta Homebrew ZIP from the repository's Releases page, or build the current source using the instructions below. Extract it to the root of a FAT32 SD card or USB drive. Start **SaveBridge Wii** from the Homebrew Channel.

The executable should be at `apps/savebridge_wii/boot.dol`. Existing installations can be upgraded by replacing only the app files; do not remove `savebridge/` or any backup/rollback folders. The app expects IOS58 and AHB access. It does not require installation of a custom IOS or channel.

### Using SaveBridge in Dolphin Emulator

**Tested with Dolphin 2612 and emulated SD storage.** Wii Sports Bowling loaded both tested player records after a Mii slot repair. USB detection failed in Dolphin during testing, so use the emulated SD card for snapshots and covers.

1. Close Dolphin and back up your Dolphin user folder before restoring. Use a separate profile for testing. SaveBridge works with the active profile’s emulated Wii NAND.
2. Enable the emulated Wii SD card. To restore an existing snapshot, copy its entire numbered folder to the virtual card under `savebridge/backups/`, keeping all metadata files together.
3. Open the extracted `apps/savebridge_wii/boot.dol` in Dolphin. Confirm **sd: Ready** on the dashboard.
4. Choose **Back Up All Miis & Game Saves** to create a snapshot. Before restoring, run **Verify Backups** and **Tools & Diagnostics → Check backup (preflight)**. Review every confirmation page before allowing writes.

## Migrating a Wii

1. On the source Wii, choose **Back Up All Miis & Game Saves** and confirm. Wait for the completed report.
2. Keep the entire numbered directory under `savebridge/backups/`, including the Mii database, archives and ownership/listing sidecars. Copy it to your computer as a second backup.
3. Make a full NAND backup of the destination Wii and verify your recovery method. Ensure its Mii Channel has a valid initialized database. Do not delete the existing Miis.
4. On the destination, choose **Tools & Diagnostics → Check backup (preflight)** to review eligibility without NAND changes.
5. Start with one game or a Mii restore. Read all confirmation pages and the result. Check Wii Data Management and in-game progress.
6. When satisfied, choose **Restore All Miis & Game Saves**, select the source snapshot and Mii mode, review the preflight, and confirm with PLUS (GameCube R). B cancels.
7. Check the report, games and Miis. Preserve all rollback files.

| Confirm the source backup | Check the results |
| --- | --- |
| ![Read-only backup confirmation for saves, Miis and metadata](docs/screenshots/backup.jpg) | ![Two game archives backed up successfully with zero failures](docs/screenshots/results.jpg) |

### Game names and reports

Choose **Game Save Manager → Back up selected games / Restore selected games / Browse installed saves** or **Manage Backups → Browse snapshots → Browse game saves** on the dashboard. SaveBridge reads the name field of each existing Wii save's `banner.bin` (including inside old `.sbw` archives), then uses a curated built-in database of common disc games if the banner is missing, generic or unsupported by the Wii console font. Unknown titles remain selectable by their ID. Only the display changes: title IDs, archive names, metadata and the SBW1 format are unchanged. You do not need to re-back up an existing archive.

| Choose one or more games | Work with Miis separately |
| --- | --- |
| ![Game Save Manager with Back up selected games highlighted](docs/screenshots/manager.jpg) | ![Mii Manager options for backing up, restoring and viewing Miis](docs/screenshots/miis.jpg) |

An optional offline `savebridge/titles.txt` can extend the title database. Use ASCII lines such as `RMCE01 = Mario Kart Wii` (a four-character ID also works). The first four characters identify the save; the first matching entry wins. Up to 5,000 entries, 4 MiB total, and 80 printable ASCII characters per name are supported. GameTDB-style exports can be used after filtering unsupported characters. The built-in list covers common games, not the full Wii catalog. No network access is needed. Custom games and region variants without a readable banner or matching database row fall back to the original ID.

Browsing is a read-only preview, not CRC validation. Select a backup game to see its full original title ID, filename and name source. Always run preflight before restores. The displayed name never supplies a NAND path, UID or authorization.

Final result cards stay on screen. Use Left/Right to switch outcome groups (games, Miis, ownership and disc listings); A opens the detailed report, D-pad changes its pages, and B returns. The top counts distinguish verified successes (including unchanged identical restores), failed items, known unsupported skips and items not attempted after a stop. Mii database results count the database as one item; individual Mii merge statistics are in the existing plan details. Optional disc-listing and ownership metadata outcomes are separate from the game-save outcome. An unexpected restore failure still stops the batch. A completed scan can contain warnings/skips; completion is not a claim that every item was restored. Complete text reports and named per-item details are saved under `savebridge/reports/` when storage remains writable. The listing-recovery journal's machine-readable records still use the original title IDs.

### Backup manager

- **Manage Backups → Browse snapshots**: select a backup or import and see game/Mii counts and total top-level file size. Snapshot details show the latest file modification time and number of files. Individual archive details show its name, ID, byte size and modified time. The dates are filesystem timestamps from the original or copied storage, not guaranteed creation times. Old archives require no migration.
- **Verify Backups**: scan a snapshot independently of destination NAND eligibility. SaveBridge validates each SBW1 archive's complete CRC, structure, safe paths and filename identity, and present ownership/disc sidecars against the matching verified archive. Missing optional metadata is a skip; invalid or orphan sidecars and unfinished .part files fail. For Miis, the main database CRC is checked; the full-file CRC in the original .validation.txt backup report is also checked when present. Without that report, a main-CRC-only warning is shown. CRC is not cryptographic authentication; this scan cannot detect a whole archive that has disappeared from a folder with no manifest. Text reports are written only to SD/USB, never NAND. Use the separate restore preflight before writing.
- **Game Save Manager → Back up selected games / Restore selected games**: A toggles an individual item, Select page/Clear page is optional, Continue proceeds to review. No Mii or unselected save is included. The existing batch engine rechecks the selected title states and archives and stops on unexpected failures.
- **Selection files** use `selected.sbm` (SBM1). Each record contains its original slot and 74 bytes of Mii data, including the Create ID. A CRC32 covers the header and records. A one-Mii file is 84 bytes. No other Miis, Parade data or game saves are included. Keep the file in its own folder. Use this beta or later with selection support to browse, verify or restore it. For a complete database backup use **Back up all Miis**.
- **Mii Manager → Restore selected Miis**: choose by portrait, name and original slot. Only selected records are eligible to merge, existing occupied slots and IDs stay unchanged, and duplicate/conflicting IDs retain destination data. Unselected source Miis and Parade data are not imported. Confirmed source and installed database bytes are rechecked before the normal verified NAND transaction.
- **Manage Backups → Rollback Manager**: browse numbered rollback snapshots, verify them, and explicitly restore one existing initialized game or the full Mii database. This creates another verified rollback backup before replacement. A Mii rollback requires the original full-file CRC report. This is not a full NAND undo, title installer or listing reversal; it does not remove newly created titles or restore missing content. A verified full NAND backup and recovery method are required before confirming. Never use ordinary rollback if a NAND staging/recovery path is active.
- **Manage Backups → Storage information**: selected storage capacity, free and used space, when the mounted filesystem exposes those values. The dashboard also shows the free-space summary and usage bar.

Open **Manage Backups → Browse snapshots** to see icons, counts, sizes in details and dates. New snapshots carry their creation time in `created.txt`. Older snapshots show their modification time. Keep the entire folder together. SaveBridge leaves existing numbered folders in place and reserves their numbers. Rollbacks have their own sequence.

Restore pickers show compatible content only. A selected Mii backup supports merging through **Restore selected Miis**. It cannot replace a whole Mii database. Browse and Verify still show all snapshots. Counts describe the available files. Verify a backup before restoring it.

| Browse snapshots | Choose a source |
| --- | --- |
| ![Manage Backups menu with rollback and storage options](docs/screenshots/manage.jpg) | ![Backup 0006 listed first, above five older backups and the import folder](docs/screenshots/snapshots.jpg) |

| Run Verify backup | Review each result group |
| --- | --- |
| ![Snapshot summary showing two games and 39 Miis with Verify backup highlighted](docs/screenshots/actions.png) | ![Both game archives passed the integrity check](docs/screenshots/verified.jpg) |

### Backup status

Open the installed game grid. **Saved** means the save matches its latest completed .sbw file, including archived attributes. **Changed** means it differs. **No backup** means there is no matching archive in numbered backups on this device. **Check** means a read or validation failed. Use Verify Backup before restoring. Status does not verify other games, sidecars or Miis.

SaveBridge compares one visible page at a time. Large saves can take longer. It uses the newest file modification time for each title, breaking ties by higher slot number. Copying files or changing the clock can affect this order. Import and rollback folders are excluded.

### Local cover artwork

SaveBridge can reuse PNG covers you already have for **USB Loader GX**. It matches local files to saves by game code. USB Loader GX does not need to be installed or running. SaveBridge reads local artwork paths from GXGlobal.cfg. It never edits GX settings, scans the game library, launches games or downloads artwork. Covers are optional and supplied by you.

#### Using USB Loader GX covers

1. Check the device shown at the top of the SaveBridge dashboard. SaveBridge looks for covers on that partition only.
2. If your covers are already in a folder listed below, leave them there. For example, `sd:/apps/usbloader_gx/images/2D/RSPE01.png` matches the **Wii Sports** save labeled `RSPE` when SD is selected.
3. If GX stores covers on another drive or the configured path is unavailable, copy the PNGs into `savebridge/covers/` on the selected device. To override just one cover, use the four-character code shown in SaveBridge, such as `usb:/savebridge/covers/RSPE.png` when using USB.
4. Open **Game Save Manager → Back up selected games** for installed saves. To browse a snapshot as shown below, choose **Restore selected games** and select the snapshot. Highlight a game to see its name and code above the grid. Press **A** to check it, then choose **List** to see the same selection by name.

| Eight covers from USB Loader GX | The same selection in List |
| --- | --- |
| ![All eight restore slots filled with USB Loader GX covers, with DKC Returns checked and Kirby highlighted](docs/screenshots/covers.jpg) | ![Page one of the list with DKC Returns checked and Kirby highlighted](docs/screenshots/list.jpg) |

The green check marks a selected save. The blue outline shows where the next button press will act. **Continue (1)** means one save is selected. You can press **B** to cancel. Restores still require separate confirmation.

#### Where SaveBridge looks

The first usable match wins. SaveBridge checks these folders in order from the root of the selected partition, without searching subfolders beyond those listed.

| Order | Folders, from left to right |
| --- | --- |
| 1 | `savebridge/covers/` |
| 2 | Configured `covers2d_path`, then `covers_path` in each GX config |
| 3–6 | `images/`, `images/2D/`, `images/3D/`, `covers/` |
| 7–8 | `config/images/`, `config/images/2D/` |
| 9–11 | `apps/usbloader_gx/images/`, `apps/usbloader_gx/images/2D/`, `apps/usbloader_gx/covers/` |

SaveBridge checks for `GXGlobal.cfg` in `apps/usbloader_gx/`, `config/` and `apps/usbloader_gx/config/`, in that order. For example, `covers2d_path = usb1:/My Covers/2D/` works with the first mounted USB volume. Absolute paths beginning with / use the selected volume. Paths to other devices and parent directories are ignored.

**Seeing a placeholder?** Check the region letter and filename first. Within each folder, SaveBridge prefers an exact four-character name like `RSPE.png`. It also accepts a single six-character match like `RSPE01.png`. The save ID lacks the two publisher characters, so if several files start with `RSPE`, put your preferred image in `savebridge/covers/RSPE.png`. Filename matching ignores case.

Use a valid PNG up to 2 MiB, with neither dimension above 1,024 pixels and at most 614,400 pixels total. SaveBridge skips folders with more than 20,000 entries and caches thumbnails for one page at a time. When no PNG works, SaveBridge tries the first 48×48 icon from the installed or archived Wii save banner. If that fails too, the placeholder has no effect on backup or restore.

#### Navigating the grid

Game backup, restore, browsing and rollback selection open a four-column, two-row grid. Use the pointer or D-pad to move, **A** to select or toggle, and **+ / −** or **Prev / Next** to change pages. Press **Down** from the last row, then **Left / Right** to reach **List** or **Continue**. Use **List** for **Select all pages** or **Clear all pages**, then **Cover grid** to return. **HOME** exits. The text-only interface uses lists.

### Mii previews and gender icons

Open **Mii Manager → View installed Miis** to browse the current console or Dolphin profile. Choose **View backup Miis** and pick a snapshot to see who was in that backup.

| Installed Miis | Backed-up Miis |
| --- | --- |
| ![Installed Miis on page 1 of 5, showing slots 1–5 and 7–9](docs/screenshots/mii-installed.png) | ![Backed-up Miis on page 1 of 5, showing the same eight Miis in their original slots](docs/screenshots/mii-backup.png) |

Each card shows a name, the original database slot and a blue ♂ or pink ♀ from the saved gender flag. SaveBridge draws the 2D portraits offline from each record. No artwork folder or internet connection is required. Hair, facial features and glasses are approximations, so check the slot and ID when two Miis look alike.

- Use the Wii Remote pointer or D-pad to highlight a card. Press **+** or **−** to change pages.
- While browsing, press **A** for the highlighted Mii’s name, slot and ID. Choose **List** to scan names and IDs, then **Portrait grid** to return.
- Under **Back up selected Miis** and **Restore selected Miis**, **A** checks or unchecks a Mii. Selections persist between pages and views. Choose **Continue** to review the merge or **B** to cancel.

![Individual Mii selection with slots 9 and 14 checked and Continue showing two selections](docs/screenshots/mii-selected.jpg)

Here, slots 9 and 14 are checked. The blue outline marks the current focus. The green checkmarks show which Miis will be included in the review.

### Mii restore modes

| Behavior | Replace | Merge | Match backup slots |
|---|---|---|---|
| Source database copied byte for byte | Yes | No | No |
| Local Miis retained | No | Yes | Yes |
| Source positions | Exact | Preferred when empty | Exact |
| Local positions | Replaced | Unchanged | May move |
| Matching identities | Source | Local edits retained | Local edits retained |
| Parade and hidden data | Source | Destination | Destination |

Match backup slots is the initial choice for combined restores. It reserves all source positions first, keeps other local records in place where possible, and moves displaced local records into free slots. A different raw ID with conflicting flags stops the operation. Review the relocation count before confirming. A game may depend on both the identity and slot of a player. Restoring a backup position can affect other games on the destination. Preserve a separate backup of both databases and game saves.

Before confirming, check the snapshot path, how many local Miis will move and how many saves will change. Read every page. Press **B** to cancel if the counts are unexpected.

| Choose a Mii restore mode | Review the proposed changes |
| --- | --- |
| ![Match backup slots selected for a combined restore](docs/screenshots/modes.jpg) | ![Restore preview showing 39 Miis retained and two existing saves](docs/screenshots/preview.png) |

Merge never deliberately changes an occupied destination slot or rewrites a Mii ID. It blocks ambiguous/invalid databases or insufficient space rather than partially importing. The normal database has up to 100 local Mii slots. A differing record with a matching or potentially conflicting CreateID keeps the destination version. Miis with the same name but different identities can coexist. All three modes require compatible, valid initialized source and destination databases. Game-specific associations are not guaranteed.

### Save creation and disc listings

Creation requires a registered destination title UID and validated source ownership metadata. SaveBridge will not fabricate or copy a UID registry. Titles requiring installation or unsupported ownership are skipped. A game save can still contain console-bound data.

Original disc TMD metadata can be captured on the source Wii with **Tools & Diagnostics → Capture source metadata** when live saves match the source archives. A validated, exact original TMD may be copied to an absent TMD-only content directory. Existing content is preserved. No signatures are forged, no TMDs are downloaded, and checksums and structural validation are **not** cryptographic signature verification. An original TMD may have an empty signature field.

A missing or unsupported listing may still require the game's first launch. On one real Wii, a bulk restore led to a Data Management freeze; corrected original listing metadata and relaunching affected games restored functionality. This beta must not be treated as universally safe. Do not run recovery tools or repeat a failed restore without reviewing the journal and preserving rollback copies.

Open **Tools & Diagnostics** for the read-only preflight. **Repair a game listing** is a separate operation.

![Tools menu with Check backup, Capture source metadata, Repair a game listing and Diagnostics](docs/screenshots/tools.jpg)

### Storage and controls

| Location | Purpose |
|---|---|
| `savebridge/backups/Game_Backup_NNNN/`, `Mii_Backup_NNNN/`, `Full_Backup_NNNN/` | Games, Miis, or both. Legacy `NNNN` folders still work |
| `savebridge/import/` | Explicit import source |
| `savebridge/rollback/Rollback_NNNN/` | Verified original data before replacements |
| `savebridge/reports/NNNN/` | Preflight and operation reports; restore journal |
| `savebridge/diagnostics_v0404.txt` | Session diagnostics |

Point the Wii Remote at dashboard tiles and list rows, then press **A** to select (a brief rumble confirms selection). The D-pad also works without a sensor bar: Up/Down moves through rows, Left/Right switches pages; PLUS/MINUS can also change list pages. **B** goes back/cancels; **HOME** exits from menus. A GameCube controller in port 1 supports D-pad, A, B, R (PLUS), and START (HOME). Pointer input is never sufficient to approve NAND writes: read every confirmation page and press PLUS (GameCube R) on the final page. Long operations must finish normally.

The graphical UI uses a safe-area 640×480 layout scaled to the active video mode. Ordinary low-level messages stay on the diagnostic console and existing detailed logs instead of scrolling over the progress screen. Manage Backups shows the selected snapshot's game archive count, number of named Miis in a valid database, top-level file sizes, and modification dates. Counts and names are previews, not integrity verification.

If a display or pointing problem occurs, use the D-pad or the legacy text interface: add `<arguments><arg>--text-ui</arg></arguments>` inside the app's `<app>` element in `meta.xml`, then relaunch. The app automatically falls back to the console if graphical framebuffer allocation fails.

## Hardware validation

**Physical Wii.** The developer reported that v0.4.4 Beta worked on a physical Wii. Hardware coverage is limited. Compatibility can vary by game, console and IOS configuration.

**v0.4.5 Beta.** In an isolated Dolphin 2612 profile with emulated SD storage, the grid showed 40 installed Miis and 39 in backup 0002. All 40 installed gender icons matched the stored flags. The selection test stopped before writing a restore. All 15 host test suites passed. Physical Wii testing of v0.4.5 is pending.

**v0.4.4 Beta in Dolphin 2612.** A fresh merge and a repair of an earlier merge each retained 40 Miis and matched all 39 backup positions. Wii Sports Bowling loaded the two tested records without the player removal warning. The tests used emulated SD storage. USB detection failed in Dolphin. All 14 automated host test suites passed.

## Build from source

Install the devkitPro Wii development toolchain (devkitPPC, libogc, libfat, Wii tools, ppc-libpng and ppc-zlib). Set `DEVKITPRO` to the installation directory, then:

```sh
export DEVKITPRO=/opt/devkitpro
make -j2
```

The result is `apps/savebridge_wii/boot.dol`. Optional recovery utilities can be compiled separately with `make listing-recovery` or `make inspector`. These are specialized developer diagnostics; read the relevant documentation before use. Console-specific development-only recovery diagnostics are excluded from the public distribution.

### Host tests

On Linux or WSL with Python 3, a C++17 compiler, pkg-config and libpng-dev (16 public synthetic suites, including portrait, backup manager and cover tests):

```sh
bash tests/run_host_tests.sh
```

Tests use a mocked ISFS implementation and synthetic fixture data. Never attempt to restore those fixtures to a console. No private Wii snapshots, databases, original TMDs, or game-save payloads are included.

## Limitations and reports

- Experimental public pre-release. It is not a complete NAND migration utility, title installer, GameCube save manager, or system menu repair tool.
- Only supported title categories and destination states are eligible.
- The restore batch is not a single atomic operation: earlier verified restores remain after a later failure.
- Free-space checks cannot reserve storage or guarantee recovery after power loss.
- Keep original data, rollback copies and recovery folders intact.
- Report bugs via GitHub Issues. Share version, Wii model/region, IOS, operation, exact error and redacted logs; never upload actual Miis, saves, NAND dumps, keys, tickets, or TMD files publicly.

## License and credits

Original project code: MIT, see [LICENSE](LICENSE). Preserve the third-party notices in [LICENSE.libpatcher](LICENSE.libpatcher), [LICENSE.libogc](LICENSE.libogc), [LICENSE.libpng](LICENSE.libpng) and [LICENSE.zlib](LICENSE.zlib). Thanks to Wii homebrew developers, the devkitPro/libogc contributors, WiiLink24 Developers for libpatcher, and contributors documenting Wii title metadata and IOS behavior. See [CREDITS.md](CREDITS.md).

This project is independently developed and is not affiliated with Nintendo or the SaveMii project.
