# SaveBridge Wii 0.4.4 Beta

Match backup slots restores source Mii positions even after an earlier merge. Local records and IDs are preserved. Moving a local Mii may affect existing game associations. Check the preview and keep a full NAND backup. Ordinary and selective merges warn about displaced identities. No archive format changes. Physical Wii testing pending.

# SaveBridge Wii 0.4.3 Beta

On Dolphin, a newly installed disc listing can inherit default permissions during a directory move. SaveBridge now restores the verified 3/3/0 permissions when they become 3/3/3. It checks the directory, TMD bytes, metadata and game save before accepting the installation. Existing listings are preserved. Other attribute mismatches still trigger rollback. Diagnostics include expected and observed values in diagnostics_v0403.txt.

Use a verified NAND backup before restoring. This beta has no physical Wii validation. Archive formats are unchanged.


# SaveBridge Wii v0.4.2 Beta — Eight-Cover Default Grid

The tester reported v0.4.1 working on physical Wii hardware. This build makes the cover grid the default game-selection interface without changing any NAND/backup engine, archive format, or restore confirmation.

- Eight games per page in a 4×2 grid for browsing installed/backup games, single and multiple backup/restore selection, and rollback game selection.
- Page indicator and focused game name/ID in the header; local cover artwork matches as before, with placeholders when unavailable.
- Wii Remote pointer and D-pad navigation. Up/Down move rows, Left/Right move along a row; PLUS/MINUS or Prev/Next turn pages. Move down from the bottom row to access the footer.
- List switches to the traditional list; Cover grid switches back. Multi-select marks and current game focus survive view changes. Select all/Clear all remain in List. Continue is reachable with the D-pad or pointer; B cancels/returns.
- Backup browsing remembers the last selected game's page after viewing details.

## Install

Extract the ZIP to the root of FAT32 SD or USB; replace only `apps/savebridge_wii/`. Keep the existing `savebridge/` folder, including local covers, snapshots, reports and rollback files. Launch from Homebrew Channel. Keep v0.4.1 for fallback.

**Safety:** the application performs real NAND writes during restores. Use a verified full NAND backup and working recovery method. Independent restore preflight and separate PLUS (GameCube R) confirmation are unchanged. The tester reported that the new v0.4.2 cover-grid build appeared to work on their physical Wii. All 14 synthetic host test suites passed and the Wii-target build succeeded. Testing remains limited; this is a pre-release.

## Tested download

The release asset is the exact test ZIP; it was built from commit `e1f4d2f6f5aa8918981fda06a1071abd59462f43`. Its embedded documentation predates the tester's confirmation.

SHA-256: `c8b631caa80ee177968ea6003ba72373ae0411f2d5e0bde2307483f6a47e219e`
