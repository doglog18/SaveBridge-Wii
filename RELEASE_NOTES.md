# SaveBridge Wii v0.4.2 Beta — Eight-Cover Default Grid

The tester reported v0.4.1 working on physical Wii hardware. This build makes the cover grid the default game-selection interface without changing any NAND/backup engine, archive format, or restore confirmation.

- Eight games per page in a 4×2 grid for browsing installed/backup games, single and multiple backup/restore selection, and rollback game selection.
- Page indicator and focused game name/ID in the header; local cover artwork matches as before, with placeholders when unavailable.
- Wii Remote pointer and D-pad navigation. Up/Down move rows, Left/Right move along a row; PLUS/MINUS or Prev/Next turn pages. Move down from the bottom row to access the footer.
- List switches to the traditional list; Cover grid switches back. Multi-select marks and current game focus survive view changes. Select all/Clear all remain in List. Continue is reachable with the D-pad or pointer; B cancels/returns.
- Backup browsing remembers the last selected game's page after viewing details.

## Install

Extract the ZIP to the root of FAT32 SD or USB; replace only `apps/savebridge_wii/`. Keep the existing `savebridge/` folder, including local covers, snapshots, reports and rollback files. Launch from Homebrew Channel. Keep v0.4.1 for fallback.

**Safety:** the application performs real NAND writes during restores. Use a verified full NAND backup and working recovery method. Independent restore preflight and separate PLUS (GameCube R) confirmation are unchanged. The new cover layout has not yet been tested on physical Wii hardware.
