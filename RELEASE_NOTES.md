# SaveBridge Wii v0.3.2 Beta — Game Name and Results Update

This pre-release focuses on browsing existing game saves and understanding operation results. No backup or sidecar format changed.

## New in v0.3.2

- Read human-readable game names from save banners in NAND and existing SBW1 archives, with a built-in offline title database and ID fallback.
- Alphabetically sorted game selection lists, with IDs preserved and archive details available in Tools → Browse backup games.
- Optional offline `savebridge/titles.txt` (GameTDB-style title lines) for additional common or custom disc-game IDs.
- Names in individual and bulk progress, preflight, and reports.
- Clear success, failure, skip and not-attempted counts; distinguish verified saves from optional ownership and disc listing metadata, and Mii database results. Failed restores still stop immediately.

## Install

Extract the Homebrew ZIP onto the root of a FAT32 SD card or USB drive. Replace only the existing `apps/savebridge_wii/` app files. Keep your `savebridge/` folder and existing snapshots. Launch SaveBridge Wii in the Homebrew Channel (IOS58/AHB access).

**Safety:** this remains experimental software with real NAND writes. Make a verified full destination NAND backup and have a working recovery method before restoring. Existing restore eligibility, ownership checks, CRC verification and rollback rules remain in place. Display names are not proof of archive integrity. Some games still require first launch or have console-bound progress.

**Testing:** the v0.3.2 source passed all 11 synthetic host-test suites and a Wii-target build; unlike the prior public release, the new build has not yet been tested on a physical Wii. Start with read-only browsing/preflight and a test backup before attempting any restore.
