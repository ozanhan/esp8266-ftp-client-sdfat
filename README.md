# ESP8266 FTP Client (SD card / SdFat)

An FTP **client** for the ESP8266 that works directly against an **SD card** (via
the ESP8266 core's bundled `SdFat`), with a small **synchronous command API**
(login, list, mkdir, delete, rename) on top of plain file transfers.

> **Attribution.** Derived from the client portion of
> **[dplasa/FTPClientServer](https://github.com/dplasa/FTPClientServer)** by
> Daniel Plasa, whose client was inspired by
> [danbicks](https://github.com/esp8266/Arduino/issues/1183#issuecomment-634556135).
> The GPLv3 *server* part of the upstream library is **not** included here. All
> original copyrights are retained. See [CHANGES.md](CHANGES.md) for what this
> fork modifies.

Maintained by **Ozanhan Anaç — Dinamik Çözüm** ([www.dinamikcozum.com](https://www.dinamikcozum.com)).

## What's different from the upstream client

1. **SD-card (SdFat) storage.** The client constructor takes a `sdfat::SdFat&`
   instead of an `FS&`. File access uses SdFat open flags (`O_RDONLY`,
   `O_RDWR | O_CREAT | O_AT_END`).

2. **Synchronous client command API.** The upstream client only did blocking /
   non-blocking `transfer()` (STOR/RETR). This fork adds higher-level helpers:
   `login()`, `listFiles()`, `makeDir()`, `deleteFileOrDir()`, `rename()` and a
   generic `runCommand()`.

It also fixes a few robustness issues (multi-line FTP reply parsing, a missing
`yield()` that could trigger the watchdog, an unbounded directory-listing wait,
and `printf_P` used with RAM string literals). The full list is in
[CHANGES.md](CHANGES.md).

## Compatibility

Tested against the **ESP8266 Arduino core 2.7.4**. Requires an SD card on the
hardware SPI bus. Not currently ported to ESP32.

## Usage

```cpp
#include <ESP8266WiFi.h>
#include "SdFat.h"
#include <FTPClient.h>

sdfat::SdFat sd;                 // the ESP8266 core ships SdFat in namespace `sdfat`
FTPClient ftpClient(sd);
FTPClient::ServerInfo info("user", "pass", "192.168.1.10", 21);

void setup() {
  // ... bring up WiFi, then:
  sd.begin(15 /* CS pin */);
  ftpClient.begin(info);

  // blocking transfers (recommended)
  ftpClient.transfer("/local.txt", "/remote.txt", FTPClient::FTP_PUT); // STOR
  ftpClient.transfer("/remote.txt", "/local.txt", FTPClient::FTP_GET); // RETR

  // command API
  ftpClient.makeDir("/dir");
  String listing = ftpClient.listFiles("/");
  ftpClient.rename("/a.txt", "/b.txt");
  ftpClient.deleteFileOrDir("/b.txt", true /* pathIsFile */);
}

void loop() {
  ftpClient.handleFTP();  // only needed for the *_NONBLOCKING transfer variants
}
```

See [`examples/FTPClientSample`](examples/FTPClientSample).

## Limitations

* No encryption (FTPS) yet.
* The client uses passive mode.

## Support

This is published **as-is**, on a best-effort basis, with no warranty and no
guaranteed support. Issues and pull requests are welcome, but please do not
expect a response on any particular timeline.

## License

**LGPL-2.1** — see [LICENSE](LICENSE).

The package is composed of two source pairs from the upstream repository:
`FTPClient.*` (declared MIT by Daniel Plasa) and the shared base class
`FTPCommon.*` (no per-file header, so it falls under the upstream repository's
default LGPL-2.1 license). Because the client cannot be separated from
`FTPCommon`, the combined package is distributed under **LGPL-2.1**. The MIT
notice in `FTPClient.h` is preserved.

For users: LGPL-2.1 lets you link this library into a closed/commercial
application (e.g. device firmware) without releasing your application's source,
provided the library itself remains LGPL and replaceable.
