# SaveBridge Wii

## v0.4.6 Beta • Test build

- **Backups** run a second scan after writing. Review the automatic verification result and open the detailed report for individual archives, Mii checksums and sidecars. Missing optional metadata can still produce warnings.
- **Manage Backups → Browse snapshots → Name this backup** saves a preset or a custom label up to 18 characters in `sbw-name.txt`. The numbered folder stays in place. Use left/right to move and up/down to change a letter.
- **Restore** compares installed and archived saves side by side. Matching sizes alone do not determine equality. Review every page before the separate NAND confirmation.
- **Game artwork** uses local covers first, falling back to the first native save icon from `banner.bin`. Switch the priority in Settings. Missing or invalid artwork does not prevent selection.
- **Mii Manager** shows the highlighted Mii’s identity status. Press A while browsing for a larger portrait, slot and Create ID. A duplicate or conflicting ID requires review. No automatic deletion occurs.
- **Tools & Diagnostics → Settings** remembers artwork priority, grid or list, theme and remote vibration on the selected device in `savebridge/sbw-ui.cfg`.

### Storage checks

Backup and restore paths check free space on the selected SD or USB volume. Restore planning also checks NAND clusters and file entries, staging, rollback copies and a safety margin. The estimates are conservative and can reject a batch that might fit. Split a large selection or free space and rerun preflight. Unknown capacity blocks the affected operation. Changes after the check, filesystem limits, device errors and power loss can still interrupt a write. Keep a verified full NAND backup and a recovery method. Physical Wii testing of this version is pending.
