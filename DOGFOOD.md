# bitwrench dogfood log

HeatWrench is built on bitwrench **2.1.16** (the embedded headers plus `bw.connect()`), with the device
driving the entire web UI. Below is what that turned up, checked against the 2.1.16 tag.

## What worked first time

- **Device-composed page.** The whole page (navbar, cards, canvas, 13 buttons, info panel) is one
  `mount` of about 6.4 KB, built in C++ with `bw::nest` / `bw::array` / `bw::taco_attr`. No HTML on the device.
- **One SSE frame per thermal frame.** A `batch` holding a `call` plus six `patch`es (about 2.5 KB)
  at 8 fps, from an ESP32-S3, rendered with no client-side glue beyond the painter.
- **`bw.registerRemote` + `call`** is the right escape hatch for a widget whose drawing needs code
  (a canvas). The page registers `thermal`, and the device decides when and with what.
- **`bw.actions`** worked on device-mounted buttons with no wiring, and `bw_parse_action()` read the posts.
  Local-only buttons could also hook `act:<name>` with `bw.sub()`.
- **`patch` with `text` + `attrs`** (from `bwserve::patch_attr`) restyled the palette bar in place.
- `bitwrench_embedded.h` served gzipped from flash: 47 KB, no filesystem.

## Friction and bugs

1. **No C/C++ builder for `call` or `update`.** `bwserve.h` covers mount, patch, append, remove,
   message and batch. A device that streams to a custom widget has to hand-write
   `r{'v':1,'type':'call','name':...,'args':[...]}`, as `src/net.cpp` `frameMessage()` does.
   Suggest `BW_CALL` / `bwserve::call(name, args_json)` and `BW_UPDATE` / `bwserve::update(ref, data_json)`.
2. **`BW_REPLACE` and `bwserve::replace()` emit `mount`, not the v1 `replace` verb.** v1 has a real
   `replace` (swap the element itself), so the name now means two different things. Someone reaching
   for `bwserve::replace("hw-bar", ...)` gets the new node mounted *inside* the bar.
3. **`registerRemote` is missing from `docs/bwserve.md`.** Its `call` section says "Invoke built-in
   function" and lists only scrollTo, focus, download, clipboard, redirect and log. The device-driven
   custom-widget path is documented only in the source JSDoc of `bw.apply`. `embedded_c/README.md`
   mentions neither `call` nor `registerRemote`.
4. **Cheat sheet class names drift.** `component-cheatsheet.md` says makeInput, makeTextarea and makeSelect
   use `bw_form_control`. 2.1.16 emits `bw_bccl_form_control`. A hand-written TACO following the
   docs renders an unstyled input (seen in `docs/setup.html` before switching to `bw.makeInput`).
5. **`bw:diag` `remote_status: connected` fires before the server's first message.** In a fully
   device-mounted page, the element you would show connection state in does not exist yet, and
   `bw.patch` warns "target not found". The workaround is to check for the element and have the device
   mount it already reading "live". Maybe also publish something after the first applied message,
   such as `first_message`.
6. **No local-only actions.** A `bw_act_pause` button handled entirely in the page (via `act:pause`)
   still POSTs to the device. Harmless, but it is noise on a constrained server. A marker such as
   `bw_act_local_*`, or `bw.actions.local(['pause', ...])`, would help.
7. **The device has to mirror BCCL internals.** Reproducing `makeStatCard` / `makeCard` from C means
   copying class strings (`bw_bccl_statCard bw_stat_card`, `bw_bccl_card_body`, ...) out of the JS
   factories. There is also no way to put an `id` on a stat card's value element through
   `makeStatCard`. Either a stable, documented class contract for BCCL shapes, or C helpers
   (`bw::stat_card(label, value_id)`), would remove that coupling.
8. **CSS has no wire path.** The device can mount structure but not styles, so the layout CSS lives
   in the page's `thermal.js` (`bw.injectCSS`). That is probably right (styles are page concerns), but
   worth stating in the embedded docs, since "the page is four lines" stops being true as soon as
   you need any custom layout.
9. Minor: `bw.connect(url)` posts actions to `url.replace('/events/', '/apply/')`. With `/bw/events`
   (no trailing slash) that is the same URL, which is what the embedded tutorial wants, but the rewrite
   rule itself is not documented.
