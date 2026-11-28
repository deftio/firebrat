# Privacy

Firebrat has no accounts, no cloud service and no telemetry. Nothing the camera measures leaves your network
unless you send it somewhere yourself. The project website counts page views with GoatCounter (below); the
camera and its own web app do not.

## The camera

- **Stores** in its own flash: your WiFi name and password, its hostname, and its view settings. `wifi forget`
  erases the WiFi credentials.
- **Sends** thermal frames only to the browsers and tools you connect to it: over your local network (web app),
  a USB cable, or Bluetooth.
- **Announces** itself on your network as `firebrat.local` (mDNS), and over Bluetooth as `Firebrat-XXXX`, where
  `XXXX` comes from the last two bytes of its MAC address.
- **Never contacts** any server on the internet.

## Snapshots and recordings

PNG, CSV, video and data files are created by your browser or by `tools/firebrat.py` and saved on your own
computer. They are never uploaded anywhere. A thermal image can show people; treat recordings accordingly.

## The website (deftio.github.io/firebrat)

- Hosted on GitHub Pages. GitHub receives the usual request data (such as your IP address) when you load a page;
  see the [GitHub Privacy Statement](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement).
- Page views are counted with [GoatCounter](https://www.goatcounter.com) (open source, no cookies, no
  personal data stored). On each page load the script sends the page path, title and query string, the
  referrer, your screen size and a bot check; GoatCounter's server adds the browser (user agent) and a country
  derived from your IP address, and does not store the IP address itself. See GoatCounter's
  [privacy policy](https://www.goatcounter.com/help/privacy). It sees nothing from your camera: no frames,
  no WiFi details, no console traffic. The camera's own web app, served from the camera, has no counter.
- No cookies, trackers, ads or third-party fonts.
- The **Docs** page fetches `README.md` from `raw.githubusercontent.com` (also GitHub).
- Your light/dark choice is kept in your browser's `localStorage` (`fb-theme`) and never sent anywhere.
- The **Live camera** and **WiFi setup** pages talk to your camera directly over USB (Web Serial) or Bluetooth
  (Web Bluetooth). The browser asks your permission first; the data goes between the page and the camera only.
  The WiFi password you type goes to the camera, not to any server.

## Questions

Open an issue, or email <deftio@deftio.com>.
