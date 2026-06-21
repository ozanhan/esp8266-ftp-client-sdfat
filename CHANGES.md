# Changes from the upstream library

This is the **client-only** part of
[dplasa/FTPClientServer](https://github.com/dplasa/FTPClientServer), distributed
under LGPL-2.1. The upstream GPLv3 server (`FTPServer.*`) is intentionally not
included. This file documents the changes made here; all modifications in the
source are also marked inline with `// Ozan -->` / `// Ozan <--` blocks.

## Scope

* Ships only `FTPClient.*` and the shared base class `FTPCommon.*`.
* The GPLv3 server and the ESP32 compatibility shim were removed.

## Storage backend: LittleFS/SPIFFS → SD card (SdFat)

* `FTPClient` and `FTPCommon` constructors now take a `sdfat::SdFat&` instead of
  an `FS&`.
* File handles are `sdfat::File`; files are opened with SdFat flags
  (`O_RDONLY`, `O_RDWR | O_CREAT | O_AT_END`) instead of `"r"` / `"w"` modes.
* On download, an existing local file is removed before being re-created.

## New synchronous client command API (`FTPClient`)

The upstream client only exposed `transfer()` (STOR/RETR). Added:

* `login()` — connect and authenticate, returning an error string or "".
* `waitForLoop()` — wait for a specific reply code until success/error/timeout.
* `finish()` — end the current command.
* `runCommand()` — generic "login → send command → wait for code → finish".
* `listFiles()` — `PWD` + `TYPE I` + `PASV` + `LIST`, returning the raw listing.
* `makeDir()` (MKD), `deleteFileOrDir()` (DELE / RMD), `rename()` (RNFR + RNTO).

## Robustness fixes

* **Multi-line FTP replies.** `waitFor()` now ignores continuation lines (it
  checks that the 4th character of the status line is a space) and parses the
  reply code from the first three characters only.
* **Watchdog safety.** `waitForLoop()` now calls `yield()` inside its wait loop;
  without it a slow server reply could trigger an ESP8266 watchdog reset. It
  also passes its `errorString`/`timeOut` through to `waitFor()` (previously
  accepted but unused), so the loop honours its timeout and cannot hang.
* **Unbounded directory-listing wait.** `listFiles()` now bounds the wait for the
  first data byte (10 s + connection check); an empty/closed listing returns ""
  instead of hanging forever.
* **`printf_P` with RAM literals.** Format strings that live in RAM are now sent
  with `printf` instead of `printf_P`, which is the correct call and portable
  across cores.
* **Reduced heap fragmentation.** `listFiles()` reads the listing in 64-byte
  batches and appends once per batch instead of one `String += c` per byte.
* **`rename()`** checks the RNFR result and skips RNTO if RNFR failed.

## Known limitations

* No FTPS/encryption.
* The client uses passive mode only.
