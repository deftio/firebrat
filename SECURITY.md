# Security policy

## Reporting a vulnerability

**Please do not open a public issue for a security problem.**

Use GitHub's private vulnerability reporting:

> [Report a vulnerability](https://github.com/deftio/firebrat/security/advisories/new)

That creates a private advisory visible only to you and the maintainer. If you cannot use it, email
<deftio@deftio.com> with "firebrat security" in the subject.

Firebrat is maintained by one person. Expect an acknowledgement within a week. Fixes ship in the next
release, or straight away if the issue is serious. You will be credited in the release notes and the
advisory unless you ask not to be.

## Supported versions

| Version | Supported |
|---------|-----------|
| Latest release on `main` | Yes |
| Anything older | No: update the firmware |

## Threat model

Firebrat is a hobby thermal camera for your own network and your own desk. Know what it does and
does not protect:

| Surface | What anyone in range can do | Protected |
|---------|-----------------------------|-----------|
| **Web app over WiFi** (plain HTTP, port 80) | Anyone on the same network can watch the camera and change view settings (palette, rate, filters). | The WiFi password cannot be read, and WiFi settings cannot be changed, over HTTP (the network name is shown). There is no login and no TLS: put the camera on a network you trust. |
| **Bluetooth, live view** | Anyone within Bluetooth range can connect and watch, and change view settings. | Same as above. |
| **Bluetooth, WiFi setup** | Change the camera's WiFi. | Only while the **setup window** is open: no WiFi saved, WiFi not connected, 5 minutes after power-up, or 5 minutes after a long press on KEY / `ble on`. The password characteristic is write-only. |
| **Bluetooth console** (Nordic UART) | Run read-only and view commands (`status`, `snap`, `palette`, ...). | Commands that could lock the owner out (`wifi` changes, `name`, `i2c`, `ble`, `reboot`) require the setup window. |
| **USB console** | Everything. | Physical access is full access. |
| **Flash storage** | Someone holding the camera can read its flash, including the saved WiFi password. | Flash encryption is not enabled. Use a guest network if that matters to you. |

In scope:

- Ways to change WiFi credentials, the hostname, the sensor pins or the setup window **outside** the setup
  window, over HTTP or Bluetooth.
- Reading the stored WiFi password over any interface.
- Memory-safety bugs reachable from the network or Bluetooth (the HTTP action handler, the SSE stream, the
  Bluetooth characteristics, the console parser), for example a crash or overflow from a crafted message.
- Script injection in the web app or the website: a value from the device (SSID, hostname) rendered as markup.
- The website (`docs/`) loading anything from a third party other than the documented
  `raw.githubusercontent.com` README fetch and the GoatCounter script (pinned, below).

Out of scope:

- The absence of authentication or TLS on the local web app and Bluetooth view (documented above).
- Denial of service by flooding the camera with WiFi or Bluetooth traffic.
- Physical attacks: USB access, reading flash, JTAG.

## Dependencies

Firmware libraries are pinned to exact versions in `platformio.ini`. The Adafruit MLX90640 driver and the
bitwrench embedded headers are vendored in `lib/`, and the website's bitwrench.js and quikdown.js are
vendored in `docs/vendor/`, each with its licence. Updates are made deliberately, after checking the
publisher, source repository and release history. GitHub Actions are pinned to commit SHAs.

The website's one third-party script is GoatCounter's page counter (`gc.zgo.at/count.v5.js`), loaded with a
`sha384` Subresource Integrity hash, so a changed file is refused by the browser rather than run on pages that
can talk to your camera over USB or Bluetooth. Updating it means checking the new file and its hash.
