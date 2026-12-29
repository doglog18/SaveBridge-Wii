# SaveBridge Wii v0.4.0 Beta — Dashboard and Wii Remote Update

This test build is a presentation and usability update to v0.3.2, which the tester reported working on a physical Wii. No archive/sidecar format or restore eligibility rule has changed.

## New in v0.4.0

- Graphical dashboard with clear navigation and **Back Up Miis & Game Saves** / **Restore Miis & Game Saves** actions.
- Wii Remote IR pointer, selection rumble, D-pad fallback and existing GameCube controller support (port 1).
- Browse Backups on the dashboard: game names, IDs, archive count and valid Mii count.
- Live progress bar, current game and success/failure/skip counts; final result cards distinguish success, failure, skips and not attempted. Left/Right changes result groups; A opens the full report.
- Routine diagnostic output hidden during normal operations; existing reports and diagnostic console retained.
- Restore warnings and a separate physical PLUS (GameCube R) confirmation after reviewing all pages; B cancels.
- Optional classic interface using `--text-ui` in the app metadata arguments.

## Install

Extract the Homebrew ZIP onto the root of a FAT32 SD card or USB drive. Replace only `apps/savebridge_wii/`. Keep `savebridge/` and all snapshots, reports and rollback folders. Launch in the Homebrew Channel using IOS58/AHB access.

**Safety:** experimental beta with real NAND writes. Make a verified full destination NAND backup and establish working recovery before restoring. Do not interrupt power or remove storage. Start with browsing, preflight and a test backup. An archive name is not proof of integrity.

**Testing:** the graphical renderer is exercised on the host using synthetic data and the same layout code as Wii. The Wii target is compiled with devkitPPC/libogc. Physical testing of the new display and Wii Remote pointer remains pending; keep the v0.3.2 app ZIP available for fallback. 
