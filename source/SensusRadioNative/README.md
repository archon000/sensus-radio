# Sensus Radio

An internet radio app for the Volvo Sensus head unit (IHU, Windows Embedded Compact 7 with Qt 5.1, software 3.0 and 3.2).

**0.2.7 test candidate.** Loads an HTTPS M3U playlist, caches the last working station list, supports importing a playlist URL from a USB stick, and includes experimental HLS playback for AAC-LC streams. Music Choice HE-AAC/SBR is not supported, and playback has not yet been confirmed on the IHU. Diagnostics reports USB scan results and warns if the app and its still-running service have different versions. The service also supports cooperative handover: a newer build can request a clean stop from a service version that implements this protocol. Upgrading from older services such as 0.2.6 still requires a full vehicle shutdown.

> [!CAUTION]
> Unofficial software can damage the head unit; you use this at your own risk. Do not use it while driving.

* Browse and select stations from an M3U playlist
* Refresh the playlist over HTTPS
* Keep the last working playlist as a cache
* Configure or change the playlist URL in the app or on a USB stick
* Enter a playlist URL with the built-in on-screen keyboard
* Experimentally play HTTPS HLS streams containing MPEG-TS and AAC-LC audio
* View service diagnostics and retry a failed download
* See how many USB drives were scanned and the last scan result
* When parked, manually play a quiet 440 Hz tone on the left and right channels for two seconds each

To opt in to copying diagnostics, create a `SensusRadio-logs` folder at the root of the USB stick before inserting it. While the app is running, it checks mounted USB sticks periodically and copies `view.log` and `radio-v2.log` there.

## Installing

For IHU 3.0 and 3.2. Whether it runs on a 3.1 is not known. The car needs an internet connection that lets apps out, such as a phone's hotspot.

**With [Homebrew](https://github.com/aaayd/SPAppstore) on the unit:** add the repository `archon000/sensus-radio` in SPAStore, then install **Sensus Radio 0.2.7** from that repository. It is intentionally unlisted and will not appear in Discover. Or download the `.vbf` from the [releases](../../releases), copy it to a USB stick, and in Homebrew open **Repositories** -> **Install from USB**.

**Without Homebrew** you need a USB stick formatted as **FAT32**:

1. Download the `.vbf` from the [releases](../../releases).
2. Copy it to the **root** of the USB stick, not into a folder. Remove any other `.vbf` files from the stick.
3. Plug the stick into the car.
4. The car offers a **Gracenote** update. That is this app: install it.
5. When it has finished installing, leave the USB stick in, lock the car and leave it for **4-5 minutes**.
6. Unlock the car and turn it back on. If Diagnostics says the app and service versions differ, give a supported service handover a short time to complete. If the mismatch persists, lock the car and allow it to shut down fully before reopening the app. Older services without cooperative handover support require a full shutdown.
7. Check that **Sensus Radio** is among your apps, then take out the stick.

## Building

    pip install ziglang
    python build.py all            the host service and the IHU package
    python build.py car <XX>       build/car/*.vbf; XX = two capital letters
    python preview_radio.py        preview the radio UI on the PC (needs PySide6)

## Checks

After building the host service, run `python tests/test_radio_usb.py` for simulated USB import and player/audio API checks, `python tests/test_service_handover.py` for same-version protection and cooperative service replacement, `python tests/test_radio_hls.py` for HLS playlist parsing, and `python tests/test_radio_screen.py` for the diagnostics UI (needs PySide6). These do not verify audio output; test the audio feature in the parked car with the volume low.

## Licences

This project's code: GNU GPL 3.0, `LICENSE.md`. Third-party licences are listed in `THIRD-PARTY.md`.
