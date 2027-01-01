# Restoring drops

Turns the nightly backups from `pi5` back into a drop log the chip can read (ADR-0006). Use it to move the drops to a new board, or to recover from a board that lost them.

**This replaces every drop on the board it's uploaded to.** Before you start, make sure the board on USB is the one you mean to restore.

## Steps

1. **Build the log** from the backup folder on `tape`. It needs Node, but no `npm install`.

   ```powershell
   cd C:\code\guestmap\tools\restore
   node src/restore.js \\tape\datalab\guestmap
   ```

   It writes `data/drops-v1.log` at the root of the repo and prints the totals. If the log doesn't add up to the newest backup, it writes nothing.

2. **Upload the firmware** if the board is new (→ in PlatformIO). Build `web/` and the place list first; see their READMEs.

3. **Upload the drops.** Close the Serial Monitor first, since only one program can use the port.

   ```powershell
   cd C:\code\guestmap
   & "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run --environment esp32s3 --target uploadfs
   ```

4. **Check it.** Open the Serial Monitor and tap **RST**. The `Drops:` line should show the same totals as step 1. If the place list has lost a town since the backup, a second line counts that town's drops as "unlisted". Add the two lines together. Those drops are safe on the chip, and they return to the map if the town returns to the list.

5. **Delete the `data/` folder**, so an old copy can't be uploaded by mistake later.

A board that's new to the network has to be let out of Firewalla's quarantine before it can get the time and accept drops. The `Drops:` line doesn't need the network.

## What comes back

- **All-time counts** come back exactly as they were in the newest backup. Drops made after that backup are lost.
- **Recent counts** are rebuilt from the difference between one backup and the next, so they can be off by a day around midnight UTC.
- The more nightly files in the folder, the better the recent counts. One file is enough for the all-time counts.

If a place's count falls from one backup to the next, the tool stops and names the two files. That shouldn't happen, so look into it before restoring.
