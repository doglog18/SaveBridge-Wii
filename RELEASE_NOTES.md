# SaveBridge Wii v0.4.1 Beta — Backup Management and Artwork Update

This test build extends v0.4.0, which the tester reported working on their physical Wii. All archive and sidecar formats remain unchanged; no save compression or network artwork downloader is included.

## New features

- Manage snapshots by filename, modification date, game/Mii count and file size. Free and used capacity for the selected volume, including a dashboard storage bar.
- Verify Backups independently checks complete archive CRC/structure/filename IDs, present sidecars, unfinished files, and Mii database CRC. If the original Mii validation report is present, check the full-file CRC as well. Missing optional sidecars are skipped and missing full-file Mii reports receive a warning. No NAND changes. A report is saved to SD/USB.
- Multiple selected game backups and restores use the existing validated batch engine. Miis and unselected games are excluded.
- Select individual Miis by name and slot to merge just those records, retaining existing destination slots/IDs and conflicts. The existing verified database transaction and independent PLUS confirmation remain.
- Rollback Manager browses and verifies numbered rollback snapshots, and restores one existing initialized matching save or a full Mii database with original full-file CRC proof. Existing data is backed up first. Does not reverse title/listing creation or replace full NAND recovery.
- Cover grid and list views with optional local PNG files. Place your covers in `savebridge/covers/` (e.g. `RMCE.png` or `RMCE01.png`); common USB Loader GX cover directories on the selected device work too. Missing or ambiguous artwork shows a neutral placeholder. No artwork is bundled or downloaded.

## Install and test

Extract the ZIP to the root of FAT32 SD or USB. Replace only `apps/savebridge_wii/`, retaining `savebridge/`, snapshots, reports and rollback folders. Launch from Homebrew Channel using IOS58/AHB access. Start with browsing, cover view, storage, independent verification and selected backups. Keep a copy of v0.4.0 for fallback.

**Safety:** this beta performs real NAND writes on restore. Maintain a verified full NAND backup and working recovery before any restore. Never remove storage or interrupt power. CRC checks do not authenticate data or prove destination eligibility. Older snapshots are compatible; date values are file modification times. The new UI and workflows have not yet been tested on physical Wii hardware.
