# SaveBridge Wii v0.3.1 Beta

First public beta of SaveBridge Wii, a homebrew backup and migration tool for the original Nintendo Wii.

**Highlights:** bulk backup/restore, individual game saves, eligible missing-save creation, Mii Replace/Merge, original disc listing metadata, verified rollback and improved USB workflow.

**Hardware results:** real-console testing demonstrated Wii Sports record migration, missing-save creation, bulk restoration, Data Management recovery, and successful Mii Merge. Repeating the same merge added zero Miis.

**Installation:** extract the Homebrew ZIP to the root of a FAT32 SD card or USB drive and launch SaveBridge Wii from the Homebrew Channel (IOS58/AHB access). Keep existing savebridge backups intact.

**Important:** experimental software writes to NAND. Make a verified full destination NAND backup and have a recovery method before restoring. Some games use console-bound data or need first launch for listing visibility. The destination game must have a registered UID. Read the README for limitations. Do not use a fake or downloaded TMD. Do not repeat a failed restore without reviewing the logs.

The release executable is the exact v0.3.1 build tested by the developer tester. Host tests are available in the source tree. No personal Wii files are included.
