# SaveBridge Wii

**v0.4.4 Beta** adds Match backup slots. Use this mode for a full migration with linked saves, or in Mii Manager to repair a prior merge. It keeps all local records, including edits with matching IDs, and assigns incoming identities to their original positions. Review the move count before confirming. Moving local Miis can disconnect existing local game records. Back up the destination first. Ordinary Merge keeps local positions and warns about mismatches.

**Back up, clone and migrate your Wii game saves and Miis.**

SaveBridge Wii backs up supported Wii saves and the Mii database to FAT32 SD or USB storage, and restores them on another original Wii. It can create missing save directories for eligible, already-registered disc titles without first launching the game.

> **Beta — real NAND writes.** Make a verified, full NAND backup of the destination Wii and establish a working recovery method before restoring anything. SaveBridge snapshots are not full NAND backups. Keep the original snapshot somewhere separate. Never interrupt power or remove storage during a restore.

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
- Mii restore modes: **Replace** (exact source database), **Merge** (keep occupied local slots), or **Match backup slots** (keep local Miis and reproduce backup positions).
- Create missing save data for eligible titles using verified source ownership metadata and the destination title UID.
- Copy original disc listing metadata when eligible, so a restored save may appear in Wii Data Management before first launch.
- Skip byte-identical saves; verify actual replacements and retain rollback copies.
- FAT32 SD/USB support, progress and result screens, read-only backup preflight, diagnostic logs, and per-restore journals.

## Download and install

Download the current beta Homebrew ZIP from the repository's Releases page, or build the current source using the instructions below. Extract it to the root of a FAT32 SD card or USB drive. Start **SaveBridge Wii** from the Homebrew Channel.

The executable should be at `apps/savebridge_wii/boot.dol`. Existing installations can be upgraded by replacing only the app files; do not remove `savebridge/` or any backup/rollback folders. The app expects IOS58 and AHB access. It does not require installation of a custom IOS or channel.

## Migrating a Wii

1. On the source Wii, choose **Back Up Miis & Game Saves** and confirm. Wait for the completed report.
2. Keep the entire numbered directory under `savebridge/backups/`, including the Mii database, archives and ownership/listing sidecars. Copy it to your computer as a second backup.
3. Make a full NAND backup of the destination Wii and verify your recovery method. Ensure its Mii Channel has a valid initialized database. Do not delete the existing Miis.
4. On the destination, choose **Tools & Diagnostics → Check backup (preflight)** to review eligibility without NAND changes.
5. Start with one game or a Mii restore. Read all confirmation pages and the result. Check Wii Data Management and in-game progress.
6. When satisfied, choose **Restore Miis & Game Saves**, select the source snapshot and Mii mode, review the preflight, and confirm with PLUS (GameCube R). B cancels.
7. Check the report, games and Miis. Preserve all rollback files.

### Game names and reports

Choose **Game Save Manager → Back up a game / Restore a game / Browse installed saves** or **Manage Backups → Browse snapshots → Browse game saves** on the dashboard. SaveBridge reads the name field of each existing Wii save's `banner.bin` (including inside old `.sbw` archives), then uses a curated built-in database of common disc games if the banner is missing, generic or unsupported by the Wii console font. Unknown titles remain selectable by their ID. Only the display changes: title IDs, archive names, metadata and the SBW1 format are unchanged. You do not need to re-back up an existing archive.

An optional offline `savebridge/titles.txt` can extend the title database. Use ASCII lines such as `RMCE01 = Mario Kart Wii` (a four-character ID also works). The first four characters identify the save; the first matching entry wins. Up to 5,000 entries, 4 MiB total, and 80 printable ASCII characters per name are supported. GameTDB-style exports can be used after filtering unsupported characters. The built-in list covers common games, not the full Wii catalog. No network access is needed. Custom games and region variants without a readable banner or matching database row fall back to the original ID.

Browsing is a read-only preview, not CRC validation. Select a backup game to see its full original title ID, filename and name source. Always run preflight before restores. The displayed name never supplies a NAND path, UID or authorization.

Final result cards stay on screen. Use Left/Right to switch outcome groups (games, Miis, ownership and disc listings); A opens the detailed report, D-pad changes its pages, and B returns. The top counts distinguish verified successes (including unchanged identical restores), failed items, known unsupported skips and items not attempted after a stop. Mii database results count the database as one item; individual Mii merge statistics are in the existing plan details. Optional disc-listing and ownership metadata outcomes are separate from the game-save outcome. An unexpected restore failure still stops the batch. A completed scan can contain warnings/skips; completion is not a claim that every item was restored. Complete text reports and named per-item details are saved under `savebridge/reports/` when storage remains writable. The listing-recovery journal's machine-readable records still use the original title IDs.

### Backup manager (v0.4.1)

- **Manage Backups → Browse snapshots**: select a backup or import and see game/Mii counts and total top-level file size. Snapshot details show the latest file modification time and number of files. Individual archive details show its name, ID, byte size and modified time. The dates are filesystem timestamps from the original or copied storage, not guaranteed creation times. Old archives require no migration.
- **Verify Backups**: scan a snapshot independently of destination NAND eligibility. SaveBridge validates each SBW1 archive's complete CRC, structure, safe paths and filename identity, and present ownership/disc sidecars against the matching verified archive. Missing optional metadata is a skip; invalid or orphan sidecars and unfinished .part files fail. For Miis, the main database CRC is checked; the full-file CRC in the original .validation.txt backup report is also checked when present. Without that report, a main-CRC-only warning is shown. CRC is not cryptographic authentication; this scan cannot detect a whole archive that has disappeared from a folder with no manifest. Text reports are written only to SD/USB, never NAND. Use the separate restore preflight before writing.
- **Game Save Manager → Back up selected games / Restore selected games**: A toggles an individual item, Select all/Clear all is optional, Continue proceeds to review. No Mii or unselected save is included. The existing batch engine rechecks the selected title states and archives and stops on unexpected failures.
- **Mii Manager → Restore selected Miis**: choose by name and original slot. Only selected records are eligible to merge, existing occupied slots and IDs stay unchanged, and duplicate/conflicting IDs retain destination data. Unselected source Miis and Parade data are not imported. Confirmed source and installed database bytes are rechecked before the normal verified NAND transaction.
- **Manage Backups → Rollback Manager**: browse numbered rollback snapshots, verify them, and explicitly restore one existing initialized game or the full Mii database. This creates another verified rollback backup before replacement. A Mii rollback requires the original full-file CRC report. This is not a full NAND undo, title installer or listing reversal; it does not remove newly created titles or restore missing content. A verified full NAND backup and recovery method are required before confirming. Never use ordinary rollback if a NAND staging/recovery path is active.
- **Manage Backups → Storage information**: selected storage capacity, free and used space, when the mounted filesystem exposes those values. The dashboard also shows the free-space summary and usage bar.

### Local cover artwork

Game backup, restore, browsing, rollback game selection and multi-selection open the graphical **cover grid** by default, with eight games per page (four columns by two rows). The page number and focused game name/ID appear above the grid. Choose **List** to switch to the traditional named list, or choose **Cover grid** there to switch back. Covers are optional display data only. Copy your own PNG covers into `savebridge/covers/` on the selected device (for example `RMCE.png` or `RMCE01.png`). SaveBridge also checks common local `images/`, `images/2D/`, `images/3D/`, `covers/`, `config/images/` and `apps/usbloader_gx/images/` folders on that same partition. It prefers an exact four-character game code (including region), otherwise accepts one unambiguous six-character match in the folder. It cannot infer the two publisher characters from a save title ID. Missing, invalid or ambiguous images use the built-in placeholder. PNG inputs are limited to 2 MiB and 614,400 pixels, with a maximum width/height of 1024; only page-sized thumbnail caches are kept. No covers are included with this program, and nothing is downloaded. Use the Wii Remote pointer or D-pad to move across covers. Up/Down navigate rows; PLUS/MINUS or Prev/Next change pages. Press A to select or toggle. Move Down from the last row and Left/Right across the footer to reach List and Continue without pointing. Use List for Select all/Clear all. Multi-select choices and the focused game are preserved when switching views. B returns/cancels; HOME exits. A game selection never replaces the separate restore confirmation. The text-only interface still uses lists.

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

Merge never deliberately changes an occupied destination slot or rewrites a Mii ID. It blocks ambiguous/invalid databases or insufficient space rather than partially importing. The normal database has up to 100 local Mii slots. A differing record with a matching or potentially conflicting CreateID keeps the destination version. Miis with the same name but different identities can coexist. All three modes require compatible, valid initialized source and destination databases. Game-specific associations are not guaranteed.

### Save creation and disc listings

Creation requires a registered destination title UID and validated source ownership metadata. SaveBridge will not fabricate or copy a UID registry. Titles requiring installation or unsupported ownership are skipped. A game save can still contain console-bound data.

Original disc TMD metadata can be captured on the source Wii with **Tools & Diagnostics → Capture source metadata** when live saves match the source archives. A validated, exact original TMD may be copied to an absent TMD-only content directory. Existing content is preserved. No signatures are forged, no TMDs are downloaded, and checksums and structural validation are **not** cryptographic signature verification. An original TMD may have an empty signature field.

A missing or unsupported listing may still require the game's first launch. On one real Wii, a bulk restore led to a Data Management freeze; corrected original listing metadata and relaunching affected games restored functionality. This beta must not be treated as universally safe. Do not run recovery tools or repeat a failed restore without reviewing the journal and preserving rollback copies.

### Storage and controls

| Location | Purpose |
|---|---|
| `savebridge/backups/NNNN/` | Numbered snapshots |
| `savebridge/import/` | Explicit import source |
| `savebridge/rollback/NNNN/` | Verified original data before replacements |
| `savebridge/reports/NNNN/` | Preflight and operation reports; restore journal |
| `savebridge/diagnostics_v0404.txt` | Session diagnostics |

Point the Wii Remote at dashboard tiles and list rows, then press **A** to select (a brief rumble confirms selection). The D-pad also works without a sensor bar: Up/Down moves through rows, Left/Right switches pages; PLUS/MINUS can also change list pages. **B** goes back/cancels; **HOME** exits from menus. A GameCube controller in port 1 supports D-pad, A, B, R (PLUS), and START (HOME). Pointer input is never sufficient to approve NAND writes: read every confirmation page and press PLUS (GameCube R) on the final page. Long operations must finish normally.

The graphical UI uses a safe-area 640×480 layout scaled to the active video mode. Ordinary low-level messages stay on the diagnostic console and existing detailed logs instead of scrolling over the progress screen. Manage Backups shows the selected snapshot's game archive count, number of named Miis in a valid database, top-level file sizes, and modification dates. Counts and names are previews, not integrity verification.

If a display or pointing problem occurs, use the D-pad or the legacy text interface: add `<arguments><arg>--text-ui</arg></arguments>` inside the app's `<app>` element in `meta.xml`, then relaunch. The app automatically falls back to the console if graphical framebuffer allocation fails.

## Hardware validation

The developer tester successfully transferred Wii Sports records and Miis between original Wii consoles, created missing game saves, completed a bulk restore and recovered Data Management visibility. On v0.3.1, the tester confirmed Mii Merge worked and a second merge of the same backup added zero Miis. The tester reported v0.3.2 working on a physical Wii. The tester reported that everything in the v0.4.0 graphical build worked on their physical Wii. The tester reported that everything in the v0.4.1 backup-management build worked on their physical Wii. The tester reported that v0.4.2 also appeared to work on their physical Wii. **Testing remains limited to this tester's console(s); v0.4.4 is a beta without physical Wii validation, not a comprehensive hardware validation.** Prior observations are limited, not a compatibility guarantee. vWii, Wii mini, alternate IOS configurations and all titles have not been comprehensively tested.

## Build from source

Install the devkitPro Wii development toolchain (devkitPPC, libogc, libfat, Wii tools, ppc-libpng and ppc-zlib). Set `DEVKITPRO` to the installation directory, then:

```sh
export DEVKITPRO=/opt/devkitpro
make -j2
```

The result is `apps/savebridge_wii/boot.dol`. Optional recovery utilities can be compiled separately with `make listing-recovery` or `make inspector`. These are specialized developer diagnostics; read the relevant documentation before use. Console-specific development-only recovery diagnostics are excluded from the public distribution.

### Host tests

On Linux or WSL with Python 3, a C++17 compiler, pkg-config and libpng-dev (14 public synthetic suites, including backup manager and cover tests):

```sh
bash tests/run_host_tests.sh
```

Tests use a mocked ISFS implementation and synthetic fixture data. Never attempt to restore those fixtures to a console. No private Wii snapshots, databases, original TMDs, or game-save payloads are included.

## Limitations and reports

- Experimental public pre-release. It is not a complete NAND migration utility, title installer, GameCube save manager, or system menu repair tool.
- Only supported title categories and destination states are eligible.
- The restore batch is not a single atomic operation: earlier verified restores remain after a later failure.
- A valid preflight does not guarantee enough free NAND/USB space or power-loss recovery.
- Keep original data, rollback copies and recovery folders intact.
- Report bugs via GitHub Issues. Share version, Wii model/region, IOS, operation, exact error and redacted logs; never upload actual Miis, saves, NAND dumps, keys, tickets, or TMD files publicly.

## License and credits

Original project code: MIT, see [LICENSE](LICENSE). Preserve the third-party notices in [LICENSE.libpatcher](LICENSE.libpatcher), [LICENSE.libogc](LICENSE.libogc), [LICENSE.libpng](LICENSE.libpng) and [LICENSE.zlib](LICENSE.zlib). Thanks to Wii homebrew developers, the devkitPro/libogc contributors, WiiLink24 Developers for libpatcher, and contributors documenting Wii title metadata and IOS behavior. See [CREDITS.md](CREDITS.md).

This project is independently developed and is not affiliated with Nintendo or the SaveMii project.
