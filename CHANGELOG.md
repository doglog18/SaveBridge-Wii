# Changelog

## v0.4.6 Beta — Game and Mii selection, backup verification and restore comparisons

- **Dashboard and settings.** The rounded buttons, larger Nunito font and animated highlights support 4:3 and 16:9. Save your screen format, animations, artwork priority, default view and Wii Remote vibration on the selected device.
- **Games and Miis.** Back up or restore all supported content together, all games alone or all Miis alone. Use the selected actions for one or more games or Miis. Selected Mii backups preserve IDs and source slots and support merging only.
- **Selection grids.** Select page and Clear page affect the eight visible cards or the remaining cards on the last page. Continue shows the total across pages. Switch to List to select or clear all pages.
- **Backup browser.** Automatic Game_Backup, Mii_Backup, Full_Backup and Rollback names identify the contents. Icons, dates and counts help distinguish snapshots. Restore menus filter out incompatible sources.
- **Verification and recovery.** New backups are checked automatically. Compare installed saves with the backup before confirming. Review separate results for game saves, Miis and metadata, and use Rollback Manager to inspect recovery copies.
- **Storage.** See Wii block counts and KiB, SD or USB capacity and NAND requirements. Restore checks account for staging, rollback space, clusters and file entries. A successful check cannot reserve space.
- **Game artwork and status.** SaveBridge reads custom USB Loader GX cover paths on the selected device and can use native save banner icons. The installed game grid shows Saved, Changed, No backup or Check.
- **Mii portraits.** Open eyes have visible whites, irises and pupils. Inspect a larger portrait, slot, Create ID and identity status when reviewing duplicates or conflicts.

| Widescreen dashboard | Standard dashboard |
| --- | --- |
| ![Widescreen dashboard](docs/screenshots/v046/home-wide.png) | ![Standard dashboard](docs/screenshots/v046/home-standard.png) |

All 16 host test suites passed. The final dashboard was tested at 4:3 and 16:9 in separate Dolphin 2612 profiles. Earlier v0.4.6 builds verified snapshots and restored Wii Sports and Super Mario Galaxy from emulated SD. The restored files matched their reference copies and the Mii database stayed unchanged. Physical Wii and USB tests for this version are pending. [See the illustrated guide](README.md#download-and-install).

## v0.4.5 Beta — Mii previews and gender icons

- Browse installed and backed-up Miis in a 4×2 grid. SaveBridge draws shaded 2D portraits from local appearance data, including hair, expressions and glasses. Each card shows the Mii’s name, original slot and saved gender (♂ or ♀).
- Press **A** while browsing for slot and ID details. In **Restore selected Miis**, press **A** to toggle a selection. Switch between pages or list and grid views without losing selections.
- Existing snapshots remain compatible. Portraits require no extra downloads or artwork. [See the new screens](README.md#mii-previews-and-gender-icons).
- In an isolated Dolphin 2612 profile with emulated SD storage, the grid showed 40 installed Miis and 39 in backup 0002. All 40 installed gender icons matched the stored flags. The selection test stopped before writing a restore. All 15 host test suites passed. Physical Wii testing of v0.4.5 is pending.

## v0.4.4 Beta — Mii slot preservation

- Added **Match backup slots** for combined restores and repairs of prior merges. The app retains local Miis and previews how many will move.
- Added warnings for mismatched positions in ordinary and selective merges. The archive format is unchanged.
- The developer reported success on a physical Wii. In Dolphin, both merge scenarios preserved all 40 Miis and the two tested Wii Sports Bowling records loaded without a removal warning. All 14 host test suites passed.

## v0.4.3 Beta — Disc listing permissions

- Corrected permissions when a directory move changes a new disc listing from 3/3/0 to 3/3/3. SaveBridge verifies the directory, title metadata and save data. Other unexpected changes trigger rollback.
- In Dolphin, Wii Sports and Super Mario Galaxy appeared in Wii Data Management before first launch.

## v0.4.2 Beta — Eight-Cover Default Grid

- Game browsing and single/multiple game selection now open the cover grid by default: eight games per page in a 4×2 arrangement.
- Focused title name/ID and page count above the grid. Optional list view, focus and multi-selection preserved when switching.
- D-pad row navigation and reachable footer controls, PLUS/MINUS or Prev/Next paging, partial-page hit testing. Returning from a backup detail remembers the selected game.
- No NAND, save format, artwork matching or restore-confirmation changes.
- v0.4.1 reported working on physical Wii; new layout pending hardware test.

## v0.4.1 Beta — Backup Management and Artwork Update

- Snapshot dates, contents and sizes; selected-volume storage information and dashboard free-space bar.
- Independent archive and sidecar integrity checks with result cards and reports, including full-file Mii checks when the original report exists.
- Selected-game backup/restore; selective Mii merge retains destination slots and original IDs.
- Dedicated verified rollback manager for existing saves and full Mii database, separate NAND confirmation and new rollback copies.
- Optional local PNG cover grid with ID matching, bounded decoding and no bundled or downloaded game artwork.
- No compression or archive format changes. Physical Wii testing pending for v0.4.1.

## v0.4.0 Beta — Dashboard and Wii Remote Update

- New original graphical dashboard and paginated browser, with Wii Remote IR pointing, D-pad and GameCube button navigation, and selection rumble.
- Renamed combined actions to **Miis & Game Saves**; promoted Browse Backups to the dashboard with archive and Mii counts.
- Quiet progress with current game, bar and live counters; distinct result cards with detailed reports on demand.
- Separate button-only PLUS/R NAND confirmation retained, along with the original restore engine, archive formats, validation and rollback.
- Classic text UI available with `--text-ui`; host rendering and navigation tests added. Physical Wii testing pending.

## v0.3.2 Beta — Game Name and Results Update

- Resolve names from installed and archived Wii save banners, with a curated offline ID database, optional user-supplied title list, and unknown-ID fallback.
- Alphabetical individual backup/restore and browse lists; show the original title ID and full archive path in details.
- Display names in progress, preflight and reports; retain original journal IDs and unchanged SBW1/metadata formats.
- Paged completion summaries with explicit successful, failed, skipped and not-attempted counts; distinguish saves, Miis and optional metadata/listing work.
- New synthetic tests for UTF-16BE banners, fallback, sorted selection, old archive compatibility and result accounting. No new real-console testing.

## v0.3.1 Beta — first public release candidate

- Replace and Merge Mii restore modes in individual and bulk restore.
- Duplicate and possible ID conflict protection; preserve existing slots in Merge.
- Original slot preference, capacity checks, paged confirmation and detailed results.
- Verified on one real Wii: Mii merge succeeded and repeat merge added zero Miis.
- Public documentation and self-contained synthetic host-test fixtures. Console-specific diagnostics are excluded.

## v0.3.0 — performance and menus

- Streamlined menus, held D-pad and paged reports.
- Table-based checksums, streaming byte comparisons, fewer verification copies and faster snapshot allocation.
- Verified rollback and preflight retained.

## v0.2.7 — original disc listing metadata

- Accept structurally valid original disc TMDs with empty signature fields under the existing ownership, archive and listing safeguards.
- Source metadata capture, manual listing recovery and listing repair journal.
- Original metadata correction resolved a Data Management issue on a real console.

## v0.2.0–0.2.2 — bulk restore and listing visibility

- One-click backup and restore of supported Miis and game saves.
- Automatic original disc TMD listing addition, long-path staging fix and per-title reporting.
- Skip identical saves and known unsupported states; stop on unexpected errors.

## v0.1.x — foundation

- Validated Mii database backups/restores, FAT32 storage, USB and IOS fixes.
- Staged NAND transactions, ownership mapping and creation of eligible missing saves.
