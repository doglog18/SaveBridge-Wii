# SaveBridge Wii

## v0.4.6 Beta • Test build

- The new rounded interface uses Nunito ExtraBold (see LICENSE.Nunito). Press Up on the top dashboard row to open Settings with A. Animation, screen format (System, 4:3 or 16:9), artwork, vibration and view preferences are saved on the selected device.
- **Game Save Manager** uses Back up selected games and Restore selected games for one or more saves. Both the game and Mii selection grids have **Select page** and **Clear page** for the visible cards only. Continue counts all pages. Press A on individual cards to adjust your selection, then choose **Continue** to review. Selecting games alone leaves Miis out.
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
