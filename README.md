# SaveBridge Wii

**Experimental Wii homebrew for moving game saves and Miis between consoles.**

SaveBridge Wii backs up supported Wii saves and the Mii database to FAT32 SD or USB storage, and restores them on another original Wii. It can create missing save directories for eligible, already-registered disc titles without first launching the game.

> **Beta — real NAND writes.** Make a verified, full NAND backup of the destination Wii and establish a working recovery method before restoring anything. SaveBridge snapshots are not full NAND backups. Keep the original snapshot somewhere separate. Never interrupt power or remove storage during a restore.

## Features

- Graphical dashboard, Wii Remote pointing and button navigation, live progress bars, and clear result cards.
- Back up or restore Miis and all supported game saves in one workflow, with a preflight review.
- Back up, restore or browse individual game saves and Miis.
- Game names from installed/archived save banners, with an offline title database and ID fallback. Individual game lists are sorted alphabetically; original title IDs stay visible.
- Paged completion reports with successful, failed, skipped and not-attempted totals; separate Mii, save, metadata and listing outcomes.
- Mii restore modes: **Replace** (exact source database) or **Merge** (preserve destination Miis and import missing identities).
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

Choose **Game Save Manager → Back up a game / Restore a game / Browse installed saves** or **Browse Backups** on the dashboard. SaveBridge reads the name field of each existing Wii save's `banner.bin` (including inside old `.sbw` archives), then uses a curated built-in database of common disc games if the banner is missing, generic or unsupported by the Wii console font. Unknown titles remain selectable by their ID. Only the display changes: title IDs, archive names, metadata and the SBW1 format are unchanged. You do not need to re-back up an existing archive.

An optional offline `savebridge/titles.txt` can extend the title database. Use ASCII lines such as `RMCE01 = Mario Kart Wii` (a four-character ID also works). The first four characters identify the save; the first matching entry wins. Up to 5,000 entries, 4 MiB total, and 80 printable ASCII characters per name are supported. GameTDB-style exports can be used after filtering unsupported characters. The built-in list covers common games, not the full Wii catalog. No network access is needed. Custom games and region variants without a readable banner or matching database row fall back to the original ID.

Browsing is a read-only preview, not CRC validation. Select a backup game to see its full original title ID, filename and name source. Always run preflight before restores. The displayed name never supplies a NAND path, UID or authorization.

Final result cards stay on screen. Use Left/Right to switch outcome groups (games, Miis, ownership and disc listings); A opens the detailed report, D-pad changes its pages, and B returns. The top counts distinguish verified successes (including unchanged identical restores), failed items, known unsupported skips and items not attempted after a stop. Mii database results count the database as one item; individual Mii merge statistics are in the existing plan details. Optional disc-listing and ownership metadata outcomes are separate from the game-save outcome. An unexpected restore failure still stops the batch. A completed scan can contain warnings/skips; completion is not a claim that every item was restored. Complete text reports and named per-item details are saved under `savebridge/reports/` when storage remains writable. The listing-recovery journal's machine-readable records still use the original title IDs.

### Mii restore modes

| | Replace | Merge |
|---|---|---|
| Source database copied byte for byte | Yes | No |
| Existing destination Miis kept | No | Yes |
| Incoming original Mii IDs retained | Yes | Yes |
| Source slot positions | Exact | Preferred when empty |
| Matching IDs | Source replaces database | Identical skipped; conflicting destination kept |
| Parade/hidden data | Source | Destination preserved |

Merge never deliberately changes an occupied destination slot or rewrites a Mii ID. It blocks ambiguous/invalid databases or insufficient space rather than partially importing. The normal database has up to 100 local Mii slots. A differing record with a matching or potentially conflicting CreateID keeps the destination version. Miis with the same name but different identities can coexist. Both modes require compatible, valid initialized source and destination databases. Game-specific associations are not guaranteed.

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
| `savebridge/diagnostics_v0400.txt` | Session diagnostics |

Point the Wii Remote at dashboard tiles and list rows, then press **A** to select (a brief rumble confirms selection). The D-pad also works without a sensor bar: Up/Down moves through rows, Left/Right switches pages; PLUS/MINUS can also change list pages. **B** goes back/cancels; **HOME** exits from menus. A GameCube controller in port 1 supports D-pad, A, B, R (PLUS), and START (HOME). Pointer input is never sufficient to approve NAND writes: read every confirmation page and press PLUS (GameCube R) on the final page. Long operations must finish normally.

The graphical UI uses a safe-area 640×480 layout scaled to the active video mode. Ordinary low-level messages stay on the diagnostic console and existing detailed logs instead of scrolling over the progress screen. Browse Backups shows the selected snapshot's game archive count and the number of valid Miis when its database is readable. Counts and names are previews, not integrity verification.

If a display or pointing problem occurs, use the D-pad or the legacy text interface: add `<arguments><arg>--text-ui</arg></arguments>` inside the app's `<app>` element in `meta.xml`, then relaunch. The app automatically falls back to the console if graphical framebuffer allocation fails.

## Hardware validation

The developer tester successfully transferred Wii Sports records and Miis between original Wii consoles, created missing game saves, completed a bulk restore and recovered Data Management visibility. On v0.3.1, the tester confirmed Mii Merge worked and a second merge of the same backup added zero Miis. The tester reported v0.3.2 working on a physical Wii. **The v0.4.0 graphical build has not yet been validated on physical hardware.** Prior observations are limited, not a compatibility guarantee. vWii, Wii mini, alternate IOS configurations and all titles have not been comprehensively tested.

## Build from source

Install the devkitPro Wii development toolchain (devkitPPC, libogc, libfat and Wii tools). Set `DEVKITPRO` to the installation directory, then:

```sh
export DEVKITPRO=/opt/devkitpro
make -j2
```

The result is `apps/savebridge_wii/boot.dol`. Optional recovery utilities can be compiled separately with `make listing-recovery` or `make inspector`. These are specialized developer diagnostics; read the relevant documentation before use. Console-specific development-only recovery diagnostics are excluded from the public distribution.

### Host tests

On Linux or WSL with Python 3 and a C++17 compiler (12 public suites, including the graphical layout and controller hit-test suite):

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

Original project code: MIT, see [LICENSE](LICENSE). Preserve the third-party notices in [LICENSE.libpatcher](LICENSE.libpatcher) and [LICENSE.libogc](LICENSE.libogc). Thanks to Wii homebrew developers, the devkitPro/libogc contributors, WiiLink24 Developers for libpatcher, and contributors documenting Wii title metadata and IOS behavior. See [CREDITS.md](CREDITS.md).

This project is independently developed and is not affiliated with Nintendo or the SaveMii project.
