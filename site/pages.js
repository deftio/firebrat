/* Firebrat GitHub Pages content, as bitwrench TACO.
 *
 * tools/build_site.js renders each page to static HTML with bw.html(), so the
 * text is in the page source for search engines and link previews. In the
 * browser, bitwrench styles the page (dark by default) and site/site.js,
 * web/thermal.js and the page scripts bring the live parts to life.
 * Layout follows the other deftio project sites: thin top bar, compact hero,
 * install strip, content cards.
 */
'use strict';
const fs = require('fs');
const path = require('path');

const VERSION = (fs.readFileSync(path.join(__dirname, '../src/config.h'), 'utf8').match(/FB_VERSION\s+"([^"]+)"/) || [])[1] || '';
const REPO = 'https://github.com/deftio/firebrat';
const BITWRENCH = 'https://github.com/deftio/bitwrench';
const PALETTES = ['iron', 'rainbow', 'gray', 'hot', 'arctic'];
const INTERP = ['nearest', 'bilinear', 'bicubic'];

// ---------------------------------------------------------------- helpers
const a = (href, text) => ({ t: 'a', a: { href }, c: text });
const code = (text) => ({ t: 'code', c: text });
const pre = (text, label) => ({ t: 'pre', a: { 'aria-label': label }, c: { t: 'code', c: text } });
const p = (...c) => ({ t: 'p', c });
const li = (...c) => ({ t: 'li', c });
const logo = (size) => ({ t: 'img', a: { src: 'img/logo.svg', width: size, height: size, alt: '' } });
const card = (id, title, ...body) => ({ t: 'section', a: { id, class: 'fb_card', 'aria-labelledby': id + '-h' }, c: [
  { t: 'div', a: { class: 'fb_card_head' }, c: { t: 'h2', a: { id: id + '-h' }, c: title } },
  { t: 'div', a: { class: 'fb_card_body' }, c: body }] });
const table = (head, rows) => ({ t: 'table', c: [
  { t: 'thead', c: { t: 'tr', c: head.map((h) => ({ t: 'th', a: { scope: 'col' }, c: h })) } },
  { t: 'tbody', c: rows.map((r) => ({ t: 'tr', c: r.map((d) => ({ t: 'td', c: d })) })) }] });
const button = (id, text, kind) => ({ t: 'button', a: { id, type: 'button', class: 'fb_btn fb_btn_' + kind }, c: text });

// Small line icons (24x24), stroke = currentColor.
const ICONS = {
  screen: 'M3 5h18v11H3zM8 20h8M12 16v4',
  wifi: 'M2 9a15 15 0 0 1 20 0M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0M12 19.5h.01',
  usb: 'M12 2v15M8 6l4-4 4 4M7 11v3l5 3M17 9v4l-5 3M12 17a2 2 0 1 0 0 4 2 2 0 0 0 0-4z',
  bt: 'M7 7l10 10-5 5V2l5 5L7 17',
  layers: 'M12 3l9 5-9 5-9-5 9-5zM3 13l9 5 9-5',
  bolt: 'M13 2L4 14h7l-1 8 9-12h-7z',
  camera: 'M4 7h4l2-3h4l2 3h4v12H4zM12 10a3.5 3.5 0 1 0 0 7 3.5 3.5 0 0 0 0-7z',
  github: 'M9 19c-4 1.5-4-2-6-2.5M15 21v-3.5c0-1 .1-1.4-.5-2 2.8-.3 5.5-1.4 5.5-6a4.6 4.6 0 0 0-1.3-3.2 4.2 4.2 0 0 0-.1-3.2s-1.1-.3-3.5 1.3a12 12 0 0 0-6.2 0C6.5 2.8 5.4 3.1 5.4 3.1a4.2 4.2 0 0 0-.1 3.2A4.6 4.6 0 0 0 4 9.5c0 4.6 2.7 5.7 5.5 6-.6.6-.6 1.2-.5 2V21'
};
const icon = (name, size) => ({ t: 'svg', a: { viewBox: '0 0 24 24', width: size || 18, height: size || 18, 'aria-hidden': 'true',
  fill: 'none', stroke: 'currentColor', 'stroke-width': 2, 'stroke-linecap': 'round', 'stroke-linejoin': 'round' },
  c: { t: 'path', a: { d: ICONS[name] } } });
const feature = (ic, title, ...text) => ({ t: 'div', a: { class: 'fb_feature' }, c: [
  { t: 'h3', c: [icon(ic), title] }, p(...text)] });

// ---------------------------------------------------------------- frame
function nav(active) {
  const tab = (href, text, key) => ({ t: 'a', a: { href, class: 'fb_tab' + (active === key ? ' fb_active' : ''),
    'aria-current': active === key ? 'page' : null }, c: text });
  return { t: 'header', a: { class: 'fb_topnav' }, c: { t: 'nav', a: { class: 'fb_topnav_in', 'aria-label': 'Main' }, c: [
    { t: 'a', a: { href: './', class: 'fb_logo', 'aria-label': 'Firebrat home' }, c: [logo(26), 'Firebrat',
      { t: 'span', a: { class: 'fb_ver' }, c: 'v' + VERSION }] },
    { t: 'div', a: { class: 'fb_tabs' }, c: [
      tab('./', 'Home', 'home'),
      tab('camera.html', 'Live camera', 'camera'),
      tab('setup.html', 'WiFi setup', 'setup'),
      tab(REPO + '#readme', 'Docs', 'docs')] },
    { t: 'div', a: { class: 'fb_topnav_right' }, c: [
      { t: 'a', a: { href: REPO, class: 'fb_icon_btn', title: 'Source on GitHub', 'aria-label': 'Source on GitHub' }, c: icon('github', 16) },
      { t: 'button', a: { type: 'button', class: 'fb_icon_btn bw_act_theme', title: 'Light or dark', 'aria-label': 'Switch light or dark theme' },
        c: { t: 'svg', a: { viewBox: '0 0 24 24', width: 16, height: 16, 'aria-hidden': 'true' }, c: [
          { t: 'circle', a: { cx: 12, cy: 12, r: 9, fill: 'none', stroke: 'currentColor', 'stroke-width': 2 } },
          { t: 'path', a: { d: 'M12 3a9 9 0 0 1 0 18z', fill: 'currentColor' } }] } }] }
  ] } };
}

const footer = { t: 'footer', a: { class: 'fb_footer' }, c: { t: 'div', a: { class: 'fb_footer_in' }, c: [
  { t: 'span', c: [logo(18), ' Firebrat v' + VERSION + ' · BSD-2-Clause · built with ', a(BITWRENCH, 'bitwrench.js')] },
  { t: 'nav', a: { class: 'fb_footer_links', 'aria-label': 'Footer' }, c: [
    a('./', 'Home'), a('camera.html', 'Live camera'), a('setup.html', 'WiFi setup'), a(REPO, 'GitHub'), a('llms.txt', 'llms.txt')] }
] } };

// ---------------------------------------------------------------- home
const faq = [
  ['Do I need the screen?',
   'No. The LilyGO T-Display-S3 build drives its LCD, but the same firmware also builds without it (t-display-s3-headless), and for any ESP32-S3 board (esp32s3-headless). Without a screen you watch in a browser: over WiFi, USB or Bluetooth.'],
  ['Which sensor does it use?',
   'The Melexis MLX90640: a 32×24 thermopile array (768 pixels) on I2C at address 0x33, with a 55° or 110° field of view depending on the variant. Breakouts from Adafruit, Pimoroni, SparkFun and others all work.'],
  ['How fast is it?',
   'Up to 16 complete frames per second on the screen, over WiFi and over USB. The display only updates once both halves of a frame have been read, so there is never a half-old image. 8 fps is a little cleaner, because the sensor averages longer.'],
  ['How is the noise handled?',
   'Three filters, each switchable live: a chess-pattern fix (the sensor reads alternate pixels in two halves), a motion-aware temporal filter that averages still areas and shows movement at once, and a small median filter. At 16 fps they cut speckle from about 0.9 °C to 0.16 °C.'],
  ['What are nearest, bilinear and bicubic?',
   'Ways of scaling the 32×24 image up for display. Nearest shows the real pixels as blocks, bilinear blends neighbours, and bicubic (Catmull-Rom, the default) is the smoothest with crisper edges. Readouts and CSV use the 32×24 values.'],
  ['Which browsers work?',
   'The camera\'s own web page works in any modern browser. The live camera page here needs Web Serial (USB) or Web Bluetooth, and the WiFi setup page needs Web Bluetooth: Chrome or Edge on desktop, Chrome on Android. On iOS, the Bluefy browser supports Web Bluetooth.'],
  ['Why can this site not reach the camera over WiFi?',
   'This site is served over HTTPS and the camera serves plain HTTP on your own network, and browsers block that mix. Open the camera\'s own address (on its screen, or http://firebrat.local/) for the WiFi view, or use USB or Bluetooth here.'],
  ['Is it a calibrated instrument?',
   'No. It reports the MLX90640\'s object temperatures assuming an emissivity of 0.95, close for skin, wood, paint and most non-metals but wrong for shiny metal. Treat it as a good qualitative thermal camera.']
];

const chips = (prefix, items, active, label) => ({ t: 'div', a: { class: 'fb_chips', role: 'group', 'aria-label': label },
  c: items.map((x) => ({ t: 'button', a: { type: 'button', class: 'fb_chip bw_act_' + prefix + x + (x === active ? ' fb_on' : ''),
    'aria-pressed': x === active ? 'true' : 'false' }, c: x })) });

const demo = { t: 'figure', a: { class: 'fb_demo', 'aria-label': 'Live thermal demo' }, c: [
  { t: 'div', a: { class: 'fb_viewfinder' }, c: [
    { t: 'canvas', a: { id: 'demo-canvas', width: 320, height: 240, role: 'img',
      'aria-label': 'Thermal image of a person at a desk, recorded by a Firebrat' } },
    { t: 'noscript', c: { t: 'img', a: { src: 'img/web-ui.png', alt: 'Firebrat thermal image', width: 1200, height: 800 } } },
    { t: 'div', a: { class: 'fb_vf_tag' }, c: [{ t: 'span', a: { class: 'fb_dot' } }, 'replay · real frames'] },
    { t: 'div', a: { class: 'fb_vf_read' }, c: ['max ', { t: 'b', a: { id: 'demo-max' }, c: '--' }, ' · min ', { t: 'b', a: { id: 'demo-min' }, c: '--' }, ' °C'] }
  ] },
  { t: 'div', a: { id: 'demo-bar', class: 'fb_bar' } },
  chips('demo-pal-', PALETTES, 'iron', 'Palette'),
  chips('demo-interp-', INTERP, 'bicubic', 'Interpolation')
] };

const compare = (id, items, label) => ({ t: 'div', a: { class: 'fb_compare' }, c: items.map((x) => ({ t: 'figure', c: [
  { t: 'canvas', a: { 'data-demo': id, 'data-value': x, width: 320, height: 240, role: 'img', 'aria-label': label + ': ' + x } },
  { t: 'figcaption', c: x }] })) });

const home = {
  file: 'index.html',
  title: 'Firebrat: open-source ESP32-S3 thermal camera (MLX90640 + LilyGO T-Display-S3)',
  description: 'Build a pocket thermal camera from an MLX90640 and a LilyGO T-Display-S3 or any ESP32-S3. Live heat map at up to 16 fps on its screen, in your browser over WiFi, USB or Bluetooth. Open-source firmware.',
  image: 'img/og.png',
  imageAlt: 'Firebrat: a cute firebrat logo next to a live thermal image',
  jsonld: [
    { '@context': 'https://schema.org', '@type': 'SoftwareSourceCode', name: 'Firebrat', version: VERSION,
      description: 'Open-source firmware that turns an MLX90640 thermal sensor and an ESP32-S3 board into a thermal camera with an LCD view and a web UI over WiFi, USB and Bluetooth.',
      codeRepository: REPO, programmingLanguage: ['C++', 'JavaScript'], license: 'https://opensource.org/licenses/BSD-2-Clause',
      runtimePlatform: 'ESP32-S3 (Arduino)', image: 'https://deftio.github.io/firebrat/img/og.png',
      keywords: 'thermal camera, MLX90640, ESP32-S3, LilyGO T-Display-S3, DIY thermal imager, Web Serial, Web Bluetooth, bitwrench',
      author: { '@type': 'Organization', name: 'deftio', url: 'https://github.com/deftio' } },
    { '@context': 'https://schema.org', '@type': 'FAQPage',
      mainEntity: faq.map(([q, ans]) => ({ '@type': 'Question', name: q, acceptedAnswer: { '@type': 'Answer', text: ans } })) }
  ],
  scripts: ['thermal.js', 'site.js'],
  body: [
    nav('home'),
    { t: 'section', a: { class: 'fb_hero', 'aria-labelledby': 'hero-h' }, c: { t: 'div', a: { class: 'fb_hero_in' }, c: [
      { t: 'div', c: [
        { t: 'div', a: { class: 'fb_hero_brand' }, c: [logo(52), { t: 'b', c: 'Firebrat' }, { t: 'span', a: { class: 'fb_ver' }, c: 'v' + VERSION }] },
        { t: 'h1', a: { id: 'hero-h' }, c: 'An open-source thermal camera for the ESP32-S3' },
        p('An MLX90640 heat sensor on a LilyGO T-Display-S3, or any ESP32-S3 board. Watch the heat map on its screen, or in any browser over WiFi, USB or Bluetooth. No app to install.'),
        { t: 'ul', a: { class: 'fb_pills', 'aria-label': 'At a glance' }, c: [
          li('32×24 MLX90640'), li('16 fps full frames'), li('Screen optional'), li('WiFi · USB · Bluetooth'), li('BSD-2')] },
        { t: 'div', a: { class: 'fb_actions' }, c: [
          { t: 'a', a: { href: '#build', class: 'fb_btn fb_btn_light' }, c: 'Build one' },
          { t: 'a', a: { href: 'camera.html', class: 'fb_btn fb_btn_ghost' }, c: 'Live camera' },
          { t: 'a', a: { href: REPO, class: 'fb_btn fb_btn_ghost' }, c: 'GitHub' }] }
      ] },
      demo
    ] } },
    { t: 'div', a: { class: 'fb_strip' }, c: { t: 'div', a: { class: 'fb_strip_in' }, c: [
      { t: 'span', a: { class: 'fb_strip_label' }, c: 'Flash' },
      { t: 'code', c: 'pio run -e t-display-s3 -t upload' },
      { t: 'div', a: { class: 'fb_strip_right' }, c: [
        { t: 'a', a: { href: 'llms.txt', class: 'fb_btn fb_btn_dark' }, c: 'llms.txt' },
        { t: 'a', a: { href: REPO + '#readme', class: 'fb_btn fb_btn_dark' }, c: 'Docs →' }] }
    ] } },

    { t: 'main', a: { class: 'fb_main' }, c: [
      card('ways', 'One camera, four views, full toolkit',
        { t: 'div', a: { class: 'fb_grid3' }, c: [
          feature('screen', 'On the device', 'False-colour heat map on the 320×170 LCD with max, center and min, a colour scale and a crosshair.'),
          feature('wifi', 'Browser, over WiFi', 'The camera serves its own web app from flash. Phones and laptops on your network watch at once, in sync.'),
          feature('usb', 'Browser, over USB', 'Plug it into a computer and open the ', a('camera.html', 'live camera page'), '. No WiFi needed.'),
          feature('bt', 'Browser, over Bluetooth', 'Same page, wireless, no network: connect over Bluetooth from Chrome or Edge.'),
          feature('bolt', '16 fps, full frames', 'The display updates only on complete frames. 8 and 16 fps run the sensor bus at 1 MHz.'),
          feature('layers', 'Clean images', 'Chess-pattern fix, motion-aware temporal filter and median, tunable live with sliders.'),
          feature('camera', 'Snapshots and recordings', 'PNG snapshots, CSV, video and raw-data recordings from the browser, or ', code('firebrat.py snap'), ' / ', code('record'), ' from a computer.')
        ] }),

      { t: 'div', a: { class: 'fb_grid2' }, c: [
        card('interpolation', 'Interpolation',
          p('32×24 measurements, scaled up three ways. The picture changes; the readouts and CSV use the 32×24 values.'),
          compare('interp', INTERP, 'Interpolation')),
        card('palettes', 'Palettes', compare('pal', PALETTES, 'Palette'))
      ] },

      card('hardware', 'What you need',
        table(['Part', 'Notes'], [
          [{ t: 'strong', c: 'LilyGO T-Display-S3' }, 'ESP32-S3 with a 1.9" 170×320 LCD, 16 MB flash, 8 MB PSRAM. Or any ESP32-S3 for a screenless build.'],
          [{ t: 'strong', c: 'MLX90640 breakout' }, '3.3 V I2C. 55° (BAA) for general use, 110° (BAB) for wide scenes.'],
          [{ t: 'strong', c: 'JST-SH 4-pin cable' }, 'Qwiic / STEMMA QT style, or four jumper wires: 3V3, GND, SDA, SCL.'],
          [{ t: 'strong', c: 'USB-C cable' }, 'Power, flashing, the console and the USB view.']
        ]),
        p({ t: 'span', a: { class: 'fb_muted fb_small' }, c: 'Plug the sensor into either 4-pin connector; the firmware probes 18/17, 43/44 and, on generic boards, 8/9.' })),

      card('build', 'Build and flash',
        { t: 'ol', a: { class: 'fb_steps' }, c: [
          li({ t: 'strong', c: 'Install ' }, a('https://platformio.org/', 'PlatformIO'), ' and clone:',
            pre('git clone https://github.com/deftio/firebrat && cd firebrat', 'Clone')),
          li({ t: 'strong', c: 'Flash the build for your board:' },
            pre('pio run -e t-display-s3 -t upload            # T-Display-S3 with its screen\npio run -e t-display-s3-headless -t upload   # same board, no screen\npio run -e esp32s3-headless -t upload        # any ESP32-S3', 'Flash')),
          li({ t: 'strong', c: 'Join WiFi' }, ' with the ', a('setup.html', 'Bluetooth setup page'), ', or at the console:',
            pre('pio device monitor\nwifi "My Network" "my password"', 'WiFi')),
          li({ t: 'strong', c: 'Open the address on its screen' }, ', or ', code('http://firebrat.local/'), '.')
        ] }),

      card('how', 'How it works',
        { t: 'img', a: { src: 'img/how-it-works.svg', class: 'fb_diagram', width: 960, height: 300, loading: 'lazy',
          alt: 'Diagram: the ESP32-S3 composes the UI and sends JSON messages over Server-Sent Events, USB serial or Bluetooth; the browser renders them with bitwrench.js and posts button actions back.' } },
        p('The camera never sends HTML. Its UI is built with ', a(BITWRENCH, 'bitwrench.js'),
          ': on connect the firmware mounts the whole interface in one JSON message composed in C++, then every frame is one more message — a call that hands the 32×24 temperatures to the page\'s painter, plus patches for the readouts. The same messages travel over WiFi (Server-Sent Events), USB (Web Serial) or Bluetooth.'),
        pre("{v:1, type:'batch', ops:[\n  {v:1, type:'call',  name:'thermal', args:[{w:32, h:24, pal:'iron', interp:'bicubic', lo:22.1, hi:30.3, px:'…'}]},\n  {v:1, type:'patch', ref:'fb-max', text:'30.3'}\n]}", 'Frame message')),

      card('faq', 'Questions',
        ...faq.map(([q, ans]) => ({ t: 'details', a: { class: 'fb_faq' }, c: [{ t: 'summary', c: q }, p(ans)] })))
    ] },
    footer
  ]
};

// ---------------------------------------------------------------- live camera (USB or Bluetooth)
const pagehead = (title, text) => ({ t: 'div', a: { class: 'fb_pagehead' }, c: { t: 'div', a: { class: 'fb_pagehead_in' }, c: [
  { t: 'h1', c: title }, p(text)] } });

const camera = {
  file: 'camera.html',
  title: 'Firebrat live camera: MLX90640 thermal view over USB or Bluetooth',
  description: 'Watch a Firebrat thermal camera live in Chrome or Edge, over USB (Web Serial) or Bluetooth (Web Bluetooth). No WiFi, no app: palettes, interpolation, denoise, PNG and CSV snapshots.',
  image: 'img/og.png',
  imageAlt: 'Firebrat logo and a live thermal image',
  jsonld: [{ '@context': 'https://schema.org', '@type': 'WebApplication', name: 'Firebrat live camera',
    applicationCategory: 'UtilitiesApplication', operatingSystem: 'Any',
    browserRequirements: 'Requires Web Serial or Web Bluetooth (Chrome or Edge)',
    description: 'Browser viewer for the Firebrat MLX90640 thermal camera over USB or Bluetooth.',
    offers: { '@type': 'Offer', price: '0', priceCurrency: 'USD' }, isAccessibleForFree: true }],
  scripts: ['thermal.js', 'site.js', 'camera.js'],
  body: [
    nav('camera'),
    pagehead('Live camera', 'Connect to your Firebrat over a USB cable or over Bluetooth. The camera sends its interface and live frames directly to this page; nothing goes over the internet.'),
    { t: 'main', a: { class: 'fb_main' }, c: [
      { t: 'div', a: { class: 'fb_connect' }, c: [
        button('cam-usb', 'Connect over USB', 'primary'),
        button('cam-ble', 'Connect over Bluetooth', 'primary'),
        button('cam-disconnect', 'Disconnect', 'outline'),
        { t: 'span', a: { id: 'cam-status', class: 'fb_muted', role: 'status' }, c: 'Not connected.' }] },
      { t: 'div', a: { id: 'cam-unsupported', class: 'fb_note', hidden: true }, c:
        'This browser has neither Web Serial nor Web Bluetooth. Use Chrome or Edge, or put the camera on WiFi and open its own address.' },
      { t: 'div', a: { id: 'app', class: 'fb_cam' }, c: { t: 'div', a: { class: 'fb_placeholder' }, c: [
        logo(64), p('Waiting for a camera. Plug it in or power it up, then connect.')] } },
      card('help', 'If it does not connect',
        { t: 'ul', c: [
          li({ t: 'strong', c: 'USB: ' }, 'pick the port named "USB JTAG/serial debug unit" (or similar), and close any serial monitor first; only one program can hold the port.'),
          li({ t: 'strong', c: 'Bluetooth: ' }, 'pick Firebrat-XXXX. Bluetooth is slower than USB (about 17 KB/s), so frames are sent in a compact 8-bit form; expect about 10 fps.'),
          li('The camera must run Firebrat firmware ' + VERSION + ' or newer; see ', a('./#build', 'Build and flash'), '.'),
          li('On WiFi already? Open the camera\'s own address for the same view.')
        ] })
    ] },
    footer
  ]
};

// ---------------------------------------------------------------- WiFi setup (Web Bluetooth)
const field = (label, id, type, ph) => ({ t: 'label', a: { class: 'fb_field', for: id }, c: [
  { t: 'span', c: label },
  { t: 'input', a: { id, type, placeholder: ph, class: 'bw_bccl_form_control', autocomplete: 'off', spellcheck: 'false' } }] });

const setup = {
  file: 'setup.html',
  title: 'Firebrat WiFi setup over Bluetooth (Web Bluetooth)',
  description: 'Give your Firebrat thermal camera your WiFi name and password from a phone or laptop over Bluetooth, right in the browser, then open it on your network.',
  image: 'img/og.png',
  imageAlt: 'Firebrat logo and a live thermal image',
  jsonld: [{ '@context': 'https://schema.org', '@type': 'WebApplication', name: 'Firebrat WiFi setup',
    applicationCategory: 'UtilitiesApplication', operatingSystem: 'Any',
    browserRequirements: 'Requires Web Bluetooth (Chrome or Edge; Bluefy on iOS)',
    description: 'Send WiFi credentials to a Firebrat thermal camera over Bluetooth Low Energy.',
    offers: { '@type': 'Offer', price: '0', priceCurrency: 'USD' }, isAccessibleForFree: true }],
  scripts: ['thermal.js', 'site.js', 'setup.js'],
  body: [
    nav('setup'),
    pagehead('WiFi setup', 'Connect to the camera over Bluetooth, give it your WiFi, then open it on your network. Your password goes only to the camera.'),
    { t: 'main', a: { class: 'fb_main fb_narrow' }, c: [
      { t: 'div', a: { id: 'su-unsupported', class: 'fb_note', hidden: true }, c:
        'This browser has no Web Bluetooth. Use Chrome or Edge on desktop or Android (on iOS, the Bluefy browser), or set WiFi at the USB console: wifi "MySSID" "password".' },
      card('find', '1. Find the camera',
        { t: 'div', a: { class: 'fb_connect' }, c: [button('su-connect', 'Connect over Bluetooth', 'primary'), button('su-disconnect', 'Disconnect', 'outline')] },
        { t: 'div', a: { id: 'su-status', class: 'fb_status', role: 'status' }, c: 'Not connected.' },
        { t: 'div', a: { id: 'su-go' } }),
      card('network', '2. Choose a network',
        { t: 'div', a: { class: 'fb_connect' }, c: [button('su-scan', 'Scan for networks', 'outline'), { t: 'span', a: { id: 'su-scan-state', class: 'fb_muted' } }] },
        { t: 'div', a: { id: 'su-nets', class: 'fb_nets' } },
        field('Network name (SSID)', 'su-ssid', 'text', 'MyNetwork'),
        field('Password', 'su-pass', 'password', 'leave empty for an open network'),
        { t: 'div', a: { class: 'fb_connect' }, c: [button('su-save', 'Save and connect', 'primary'), button('su-forget', 'Forget saved WiFi', 'outline')] }),
      card('when', 'When the camera accepts WiFi changes',
        p('Anyone nearby can view over Bluetooth, but WiFi credentials are only accepted while no WiFi is saved, while the camera is not connected, for 5 minutes after power-up, or for 5 minutes after a long press on its KEY button (or ', code('ble on'), ' at the USB console). The password can be written but never read back.'))
    ] },
    footer
  ]
};

// ---------------------------------------------------------------- 404
const notFound = {
  file: '404.html',
  title: 'Page not found · Firebrat',
  description: 'This page does not exist. Firebrat is an open-source ESP32-S3 thermal camera.',
  image: 'img/og.png',
  imageAlt: 'Firebrat',
  noindex: true,
  absolute: true,   // served at any path, so assets resolve from the site root
  jsonld: [],
  scripts: ['thermal.js', 'site.js'],
  body: [
    nav(''),
    { t: 'main', a: { class: 'fb_main fb_narrow fb_404' }, c: [
      logo(110),
      { t: 'h1', c: 'Too cold here.' },
      p('That page does not exist. The firebrat went looking for somewhere warmer.'),
      { t: 'div', a: { class: 'fb_actions' }, c: [
        { t: 'a', a: { href: './', class: 'fb_btn fb_btn_light' }, c: 'Home' },
        { t: 'a', a: { href: 'camera.html', class: 'fb_btn fb_btn_dark' }, c: 'Live camera' }] }
    ] },
    footer
  ]
};

module.exports = { pages: [home, camera, setup, notFound] };
