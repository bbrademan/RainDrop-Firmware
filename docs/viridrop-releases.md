# Releasing ViriDrop firmware

Controllers update from **https://firmware.viridrop.com/v1/manifest.json**. Each release is signed with
the ViriDrop release key; a controller installs only images whose signature matches the public key built
into it (`services/firmware_update_public_key.h`).

## The signing key (one time)

* The private key lives in `C:\Users\bryan\ViriDrop-keys\release.pem` — **outside every repository**.
* Keep two offline backups (e.g. two USB sticks). If it is lost, controllers in the field can no longer be
  updated over the air; if it leaks, someone else can sign firmware.
* Never commit it, upload it, email it, or paste it anywhere. Only the public header is committed.

## Each release

1. In `defines.h`, raise `OS_FW_MINOR` by one (ViriDrop builds count up from 100). Commit.
2. Write the release notes (plain text, a few lines for owners) in
   `docs/release-notes/2.2.1-<build>.txt`, e.g. `docs/release-notes/2.2.1-110.txt`. Commit it.
   The update page shows them under "View Release Notes". Optional, but recommended.
3. PlatformIO: build `os4_esp32c6_n8`.
4. In a VS Code terminal in this folder:

   ```
   %USERPROFILE%\.platformio\penv\Scripts\python.exe tools\firmware_release.py prepare ^
     --private-key %USERPROFILE%\ViriDrop-keys\release.pem ^
     --output-dir ..\ViriDrop-Releases\v1 ^
     --esp32c6-n8 .pio\build\os4_esp32c6_n8\firmware.bin32n8
   ```

5. Commit and sync the **ViriDrop-Releases** repository. The Droplet pulls it every 5 minutes.
6. Optional check: `python tools\firmware_release.py verify`.

Released folders are immutable: never edit or delete a published `v1/releases/<id>/` folder.
