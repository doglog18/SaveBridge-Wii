# SaveBridge Wii v0.4.4 Beta

## What changed

- **Match backup slots** keeps all local Miis and restores the positions used by the backup. Choose it during a combined restore or under **Mii Manager → Restore all Miis** to repair an earlier merge.
- Ordinary and selective merges warn when a Mii would occupy a different slot. Review the move count before confirming. Moving local Miis can affect their links to existing saves.
- This release includes the v0.4.3 fix for disc listing permissions after a directory move. Eligible saves can appear in Wii Data Management before the first game launch.

## Testing

The developer reported that v0.4.4 Beta worked on a physical Wii. All 14 host test suites passed. In Dolphin 2612, a fresh merge and a repair both retained 40 Miis and matched all 39 backup positions. Wii Sports Bowling loaded the two tested player records without the Mii removal warning. These checks used emulated SD storage. USB detection failed in Dolphin.

## Installation

Extract **SaveBridge-Wii-v0.4.4-beta.zip** to the root of a FAT32 SD card or USB drive. Launch SaveBridge Wii from the Homebrew Channel. When upgrading, keep your `savebridge/` folder. The archive format is unchanged.

**Before restoring**, make a verified full NAND backup and confirm you have a working recovery method. SaveBridge writes to real NAND.

`boot.dol` SHA-256 `62857c73c538c16e677a00af4d6d16f803b3f5a1300cc0907b4488a7a22733ce`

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
