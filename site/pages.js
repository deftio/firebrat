/* Firebrat GitHub Pages content, as bitwrench TACO.
 *
 * tools/build_site.js renders each page to static HTML with bw.html(), so the
 * text is in the page source for search engines and link previews. In the
 * browser, bitwrench styles the page (dark by default) and site/site.js,
 * web/thermal.js and the page scripts bring the live parts to life.
 */
'use strict';

const REPO = 'https://github.com/deftio/firebrat';
const BITWRENCH = 'https://github.com/deftio/bitwrench';
const PALETTES = ['iron', 'rainbow', 'gray', 'hot', 'arctic'];
const INTERP = ['nearest', 'bilinear', 'bicubic'];

// ---------------------------------------------------------------- helpers
const a = (href, text, cls) => ({ t: 'a', a: { href, class: cls }, c: text });
const code = (text) => ({ t: 'code', c: text });
const pre = (text, label) => ({ t: 'pre', a: { 'aria-label': label }, c: { t: 'code', c: text } });
const p = (...c) => ({ t: 'p', c });
const li = (...c) => ({ t: 'li', c });
const section = (id, kicker, title, ...c) => ({ t: 'section', a: { id, class: 'fb_section', 'aria-labelledby': id + '-h' },
  c: [kicker ? { t: 'div', a: { class: 'fb_kicker' }, c: kicker } : null, { t: 'h2', a: { id: id + '-h' }, c: title }, ...c] });
const btn = (href, text, primary) => ({ t: 'a', a: { href,
  class: 'bw_bccl_btn ' + (primary ? 'bw_primary' : 'bw_bccl_btn_outline bw_primary') }, c: text });
const logo = (size, cls) => ({ t: 'img', a: { src: 'img/logo.svg', width: size, height: size, alt: '', class: cls } });
const table = (head, rows) => ({ t: 'div', a: { class: 'fb_table_wrap' }, c: { t: 'table', a: { class: 'bw_bccl_table' }, c: [
  { t: 'thead', c: { t: 'tr', c: head.map((h) => ({ t: 'th', a: { scope: 'col' }, c: h })) } },
  { t: 'tbody', c: rows.map((r) => ({ t: 'tr', c: r.map((d) => ({ t: 'td', c: d })) })) }
] } });

// Small line icons (24x24), stroke = currentColor.
const ICONS = {
  screen: 'M3 5h18v11H3zM8 20h8M12 16v4',
  wifi: 'M2 9a15 15 0 0 1 20 0M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0M12 19.5h.01',
  usb: 'M12 2v15M8 6l4-4 4 4M7 11v3l5 3M17 9v4l-5 3M12 17a2 2 0 1 0 0 4 2 2 0 0 0 0-4z',
  layers: 'M12 3l9 5-9 5-9-5 9-5zM3 13l9 5 9-5',
  palette: 'M12 3a9 9 0 1 0 0 18c1.5 0 2-1 2-2s-1-2 0-3 2-1 3-1a4 4 0 0 0 4-4c0-4.4-4-8-9-8zM7.5 11.5h.01M10 7.5h.01M14.5 7.5h.01',
  camera: 'M4 7h4l2-3h4l2 3h4v12H4zM12 10a3.5 3.5 0 1 0 0 7 3.5 3.5 0 0 0 0-7z',
  bt: 'M7 7l10 10-5 5V2l5 5L7 17',
  bolt: 'M13 2L4 14h7l-1 8 9-12h-7z'
};
const icon = (name) => ({ t: 'svg', a: { class: 'fb_icon', viewBox: '0 0 24 24', width: 24, height: 24, 'aria-hidden': 'true',
  fill: 'none', stroke: 'currentColor', 'stroke-width': 2, 'stroke-linecap': 'round', 'stroke-linejoin': 'round' },
  c: { t: 'path', a: { d: ICONS[name] } } });
const feature = (ic, title, ...text) => ({ t: 'div', a: { class: 'fb_feature' }, c: [
  { t: 'div', a: { class: 'fb_feature_icon' }, c: icon(ic) }, { t: 'h3', c: title }, p(...text)] });

// ---------------------------------------------------------------- frame
function nav(active) {
  const item = (href, text, key) => ({ t: 'a', a: { href, class: 'fb_nav_link' + (active === key ? ' fb_active' : ''),
    'aria-current': active === key ? 'page' : null }, c: text });
  return { t: 'header', a: { class: 'fb_header' }, c: { t: 'nav', a: { class: 'fb_nav', 'aria-label': 'Main' }, c: [
    { t: 'a', a: { href: './', class: 'fb_brand', 'aria-label': 'Firebrat home' }, c: [logo(34), { t: 'span', c: 'Firebrat' }] },
    { t: 'div', a: { class: 'fb_nav_links' }, c: [
      item('./', 'Home', 'home'),
      item('camera.html', 'USB camera', 'camera'),
      item('setup.html', 'WiFi setup', 'setup'),
      { t: 'a', a: { href: REPO, class: 'fb_nav_link' }, c: 'GitHub' },
      { t: 'button', a: { type: 'button', class: 'fb_theme_btn bw_act_theme', title: 'Light or dark', 'aria-label': 'Switch light or dark theme' },
        c: { t: 'svg', a: { viewBox: '0 0 24 24', width: 18, height: 18, 'aria-hidden': 'true' }, c: [
          { t: 'circle', a: { cx: 12, cy: 12, r: 9, fill: 'none', stroke: 'currentColor', 'stroke-width': 2 } },
          { t: 'path', a: { d: 'M12 3a9 9 0 0 1 0 18z', fill: 'currentColor' } }] } }
    ] }
  ] } };
}

const footer = { t: 'footer', a: { class: 'fb_footer' }, c: { t: 'div', a: { class: 'fb_footer_in' }, c: [
  { t: 'div', a: { class: 'fb_footer_brand' }, c: [logo(40), { t: 'div', c: [
    { t: 'strong', c: 'Firebrat' },
    { t: 'div', a: { class: 'fb_muted' }, c: 'Open-source thermal camera. Named after the firebrat, a small insect that loves the heat.' }] }] },
  { t: 'nav', a: { class: 'fb_footer_links', 'aria-label': 'Footer' }, c: [
    a('./', 'Home'), a('camera.html', 'USB camera'), a('setup.html', 'WiFi setup'), a(REPO, 'Source code'),
    a(REPO + '/blob/main/README.md', 'README'), a('llms.txt', 'llms.txt')] },
  { t: 'div', a: { class: 'fb_muted fb_small' }, c: ['BSD-2-Clause · Built with ', a(BITWRENCH, 'bitwrench.js')] }
] } };

// ---------------------------------------------------------------- home
const faq = [
  ['Do I need the screen?',
   'No. The LilyGO T-Display-S3 build drives its LCD, but the same firmware also builds without it (t-display-s3-headless), and for any ESP32-S3 board (esp32s3-headless). Without a screen you watch in a browser, over WiFi or over USB.'],
  ['Which sensor does it use?',
   'The Melexis MLX90640: a 32×24 thermopile array (768 pixels) on I2C at address 0x33, with a 55° or 110° field of view depending on the variant. Breakouts from Adafruit, Pimoroni, SparkFun and others all work.'],
  ['How fast is it?',
   'Up to 16 complete frames per second on the screen, in the browser and over USB. The display only updates when both halves of a frame have been read, so there is no half-old, half-new image. 8 fps is a little cleaner, because the sensor averages longer at lower rates.'],
  ['What are nearest, bilinear and bicubic?',
   'Ways of scaling the 32×24 image up for display. Nearest shows the real pixels as blocks. Bilinear blends neighbours. Bicubic (Catmull-Rom, the default) gives the smoothest picture with crisper edges. It changes how the image looks, not the temperatures.'],
  ['Which browsers work?',
   'The camera\'s own web page works in any modern browser. The USB camera page needs Web Serial, and the WiFi setup page needs Web Bluetooth: Chrome or Edge on desktop, and Chrome on Android. Safari has neither; on iOS the Bluefy browser supports Web Bluetooth.'],
  ['Why does this site not connect to the camera over WiFi?',
   'This site is served over HTTPS and the camera serves plain HTTP on your own network, and browsers block that mix. Open the camera\'s own address (shown on its screen, or http://firebrat.local/) for the WiFi view, or use the USB camera page here.'],
  ['Is it a calibrated instrument?',
   'No. It reports the MLX90640\'s object temperatures assuming an emissivity of 0.95, which is close for skin, wood, paint and most non-metals but wrong for shiny metal. Treat it as a good qualitative thermal camera.']
];

const chips = (prefix, items, active, label) => ({ t: 'div', a: { class: 'fb_chips', role: 'group', 'aria-label': label },
  c: items.map((x) => ({ t: 'button', a: { type: 'button', class: 'fb_chip bw_act_' + prefix + x + (x === active ? ' fb_on' : ''),
    'aria-pressed': x === active ? 'true' : 'false' }, c: x })) });

const demo = { t: 'figure', a: { class: 'fb_demo', 'aria-label': 'Live thermal demo' }, c: [
  { t: 'div', a: { class: 'fb_viewfinder' }, c: [
    { t: 'canvas', a: { id: 'demo-canvas', width: 320, height: 240, role: 'img',
      'aria-label': 'Thermal image of a person at a desk, recorded by a Firebrat' } },
    { t: 'noscript', c: { t: 'img', a: { src: 'img/web-ui.png', alt: 'Firebrat thermal image', width: 1200, height: 800 } } },
    { t: 'div', a: { class: 'fb_vf_badge' }, c: [{ t: 'span', a: { class: 'fb_dot' } }, 'REC · real frames'] },
    { t: 'div', a: { class: 'fb_vf_read' }, c: [
      { t: 'span', c: ['max ', { t: 'b', a: { id: 'demo-max' }, c: '--' }, ' °C'] },
      { t: 'span', c: ['min ', { t: 'b', a: { id: 'demo-min' }, c: '--' }, ' °C'] }] }
  ] },
  { t: 'div', a: { id: 'demo-bar', class: 'fb_bar' } },
  chips('demo-pal-', PALETTES, 'iron', 'Palette'),
  chips('demo-interp-', INTERP, 'bicubic', 'Interpolation'),
  { t: 'figcaption', a: { class: 'fb_muted fb_small' }, c: 'Recorded from a Firebrat and replayed in your browser with the same painter the camera uses. Try the palettes.' }
] };

const compare = (id, items, label) => ({ t: 'div', a: { class: 'fb_compare' }, c: items.map((x) => ({ t: 'figure', c: [
  { t: 'canvas', a: { 'data-demo': id, 'data-value': x, width: 320, height: 240, role: 'img', 'aria-label': label + ': ' + x } },
  { t: 'figcaption', c: x }] })) });

const home = {
  file: 'index.html',
  title: 'Firebrat: open-source ESP32-S3 thermal camera (MLX90640 + LilyGO T-Display-S3)',
  description: 'Build a pocket thermal camera from an MLX90640 and a LilyGO T-Display-S3 or any ESP32-S3. Live heat map on its screen, in your browser over WiFi, or over USB. Open-source firmware.',
  image: 'img/og.png',
  imageAlt: 'Firebrat: a cute firebrat logo next to a live thermal image',
  jsonld: [
    { '@context': 'https://schema.org', '@type': 'SoftwareSourceCode', name: 'Firebrat',
      description: 'Open-source firmware that turns an MLX90640 thermal sensor and an ESP32-S3 board into a thermal camera with an LCD view, a web UI over WiFi and a USB browser view.',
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
    { t: 'main', c: [
      { t: 'section', a: { class: 'fb_hero', 'aria-labelledby': 'hero-h' }, c: { t: 'div', a: { class: 'fb_hero_in' }, c: [
        { t: 'div', a: { class: 'fb_hero_text' }, c: [
          { t: 'div', a: { class: 'fb_eyebrow' }, c: [logo(28), 'Open-source thermal camera']},
          { t: 'h1', a: { id: 'hero-h' }, c: ['See heat. ', { t: 'span', a: { class: 'fb_heat_text' }, c: 'Anywhere.' }] },
          { t: 'p', a: { class: 'fb_lead' }, c: 'Firebrat turns an MLX90640 heat sensor and a LilyGO T-Display-S3, or any ESP32-S3 board, into a pocket thermal camera. Watch it on the built-in screen, in a browser over WiFi, or over a USB cable. No app to install.' },
          { t: 'div', a: { class: 'fb_cta' }, c: [
            btn('#build', 'Build one', true), btn('camera.html', 'Open the USB camera'), btn(REPO, 'View on GitHub')] },
          { t: 'ul', a: { class: 'fb_facts', 'aria-label': 'At a glance' }, c: [
            li({ t: 'b', c: '32×24' }, ' thermal pixels'), li({ t: 'b', c: '16 fps' }, ' full frames'),
            li({ t: 'b', c: '3' }, ' ways to watch'), li({ t: 'b', c: 'BSD-2' }, ' licence')] }
        ] },
        demo
      ] } },

      { t: 'div', a: { class: 'fb_main' }, c: [
        section('ways', 'Three ways to watch', 'One camera, three screens',
          { t: 'div', a: { class: 'fb_grid3' }, c: [
            feature('screen', 'On the device', 'A false-colour heat map on the T-Display-S3\'s 320×170 LCD with max, center and min readouts, a colour scale and a crosshair.'),
            feature('wifi', 'In a browser, over WiFi', 'The camera serves its own web app from flash and streams every frame. Phones and laptops can all watch at once, in sync.'),
            feature('usb', 'In a browser, over USB', 'No WiFi? Plug it into a computer and open the ', a('camera.html', 'USB camera page'), ' in Chrome or Edge. Same interface, carried over the cable.')
          ] }),

        section('features', 'Features', 'Small camera, full toolkit',
          { t: 'div', a: { class: 'fb_grid3' }, c: [
            feature('layers', 'Clean, smooth images', 'Nearest, bilinear or bicubic upscaling, on the screen and in the browser, plus a motion-aware denoise filter that halves sensor speckle.'),
            feature('palette', 'Five palettes', 'Iron, rainbow, gray, hot and arctic, with an automatic smoothed range or a held one for comparing scenes.'),
            feature('camera', 'Snapshots', 'Save a PNG, or the raw 32×24 temperatures as CSV. Scripts can read ', code('/api/frame'), ' as JSON.'),
            feature('bt', 'WiFi from your phone', 'Send your WiFi name and password over Bluetooth with the ', a('setup.html', 'setup page'), ', or type them at the USB console.'),
            feature('screen', 'Screen optional', 'Build for the T-Display-S3 with or without its LCD, or for any ESP32-S3 board with 4 MB of flash.'),
            feature('bolt', 'Fast and tiny', 'Up to 16 full frames per second. The whole web app, bitwrench.js included, is compiled into the firmware: no filesystem, no CDN, no cloud.')
          ] }),

        section('interpolation', 'Interpolation', 'Nearest, bilinear or bicubic',
          p('The MLX90640 measures 32×24 points. Firebrat scales that up with one filter, three ways. It changes the picture only: the readouts, hover temperatures and CSV use the 32×24 values, not the upscaled image. A denoise filter (on by default) removes the sensor\'s chess-pattern offset and averages out jitter on still parts of the scene.'),
          compare('interp', INTERP, 'Interpolation')),

        section('palettes', 'Palettes', 'Pick how heat looks',
          compare('pal', PALETTES, 'Palette')),

        section('hardware', 'Hardware', 'What you need',
          table(['Part', 'Notes'], [
            [{ t: 'strong', c: 'LilyGO T-Display-S3' }, 'ESP32-S3 with a 1.9" 170×320 LCD, 16 MB flash, 8 MB PSRAM. Or any ESP32-S3 board for a screenless build.'],
            [{ t: 'strong', c: 'MLX90640 breakout' }, '3.3 V I2C. 55° (BAA) for general use, 110° (BAB) for wide scenes.'],
            [{ t: 'strong', c: 'JST-SH 4-pin cable' }, 'Qwiic / STEMMA QT style, or four jumper wires: 3V3, GND, SDA, SCL.'],
            [{ t: 'strong', c: 'USB-C cable' }, 'Power, flashing, the console and the USB camera view.']
          ]),
          p('Plug the sensor into either 4-pin connector on the T-Display-S3. The firmware probes 18/17, 43/44 and, on generic boards, 8/9, and uses whichever answers.')),

        section('build', 'Get started', 'Build and flash',
          { t: 'ol', a: { class: 'fb_steps' }, c: [
            li({ t: 'strong', c: 'Install ' }, a('https://platformio.org/', 'PlatformIO'), ' and clone the code.',
              pre('git clone https://github.com/deftio/firebrat\ncd firebrat', 'Clone')),
            li({ t: 'strong', c: 'Flash the build for your board.' },
              pre('pio run -e t-display-s3 -t upload            # T-Display-S3 with its screen\npio run -e t-display-s3-headless -t upload   # same board, no screen\npio run -e esp32s3-headless -t upload        # any ESP32-S3', 'Flash')),
            li({ t: 'strong', c: 'Put it on WiFi' }, ' at the console, or with the ', a('setup.html', 'Bluetooth setup page'), '.',
              pre('pio device monitor\nwifi "My Network" "my password"', 'WiFi')),
            li({ t: 'strong', c: 'Open the address on its screen' }, ', or ', code('http://firebrat.local/'), '.')
          ] }),

        section('how', 'Under the hood', 'How it works',
          { t: 'img', a: { src: 'img/how-it-works.svg', class: 'fb_diagram', width: 960, height: 300, loading: 'lazy',
            alt: 'Diagram: the ESP32-S3 composes the UI and sends JSON messages over Server-Sent Events or USB serial; the browser renders them with bitwrench.js and posts button actions back.' } },
          p('The camera never sends HTML. Its web UI is built with ', a(BITWRENCH, 'bitwrench.js'),
            ': when a browser connects, the firmware mounts the whole interface in one small JSON message composed in C++, and every thermal frame after that is one more message — a call that hands the 32×24 temperatures to the page\'s painter, plus patches for the readouts.'),
          pre("{v:1, type:'batch', ops:[\n  {v:1, type:'call',  name:'thermal', args:[{w:32, h:24, pal:'iron', interp:'bicubic', lo:22.1, hi:30.3, px:'…'}]},\n  {v:1, type:'patch', ref:'fb-max', text:'30.3'},\n  {v:1, type:'patch', ref:'fb-min', text:'22.2'}\n]}", 'Frame message'),
          p('The same messages travel over WiFi (Server-Sent Events) or over USB (Web Serial), so the view is identical either way. Buttons post their action names back and the device decides what changes, so the screen and every browser stay in sync.')),

        section('faq', 'FAQ', 'Questions',
          ...faq.map(([q, ans]) => ({ t: 'details', a: { class: 'fb_faq' }, c: [{ t: 'summary', c: q }, p(ans)] })))
      ] }
    ] },
    footer
  ]
};

// ---------------------------------------------------------------- camera (Web Serial)
const camera = {
  file: 'camera.html',
  title: 'Firebrat USB camera: live MLX90640 thermal view in your browser',
  description: 'Plug a Firebrat thermal camera into USB and watch it live in Chrome or Edge with Web Serial. No WiFi, no app: palettes, interpolation, PNG and CSV snapshots.',
  image: 'img/og.png',
  imageAlt: 'Firebrat logo and a live thermal image',
  jsonld: [{ '@context': 'https://schema.org', '@type': 'WebApplication', name: 'Firebrat USB camera',
    applicationCategory: 'UtilitiesApplication', operatingSystem: 'Any',
    browserRequirements: 'Requires Web Serial (Chrome or Edge on desktop)',
    description: 'Browser viewer for the Firebrat MLX90640 thermal camera over USB.',
    offers: { '@type': 'Offer', price: '0', priceCurrency: 'USD' }, isAccessibleForFree: true }],
  scripts: ['thermal.js', 'site.js', 'camera.js'],
  body: [
    nav('camera'),
    { t: 'main', a: { class: 'fb_main' }, c: [
      { t: 'div', a: { class: 'fb_page_head' }, c: [
        { t: 'div', a: { class: 'fb_kicker' }, c: 'Web Serial' },
        { t: 'h1', c: 'USB camera' },
        p({ t: 'span', a: { class: 'fb_lead' }, c: 'Plug your Firebrat into this computer with a USB cable and connect. The camera sends its interface and live frames over the cable; nothing goes over the internet.' })
      ] },
      { t: 'div', a: { class: 'fb_connect' }, c: [
        { t: 'button', a: { id: 'cam-connect', class: 'bw_bccl_btn bw_primary', type: 'button' }, c: 'Connect over USB' },
        { t: 'button', a: { id: 'cam-disconnect', class: 'bw_bccl_btn bw_bccl_btn_outline bw_primary', type: 'button' }, c: 'Disconnect' },
        { t: 'span', a: { id: 'cam-status', class: 'fb_muted', role: 'status' }, c: 'Not connected.' }
      ] },
      { t: 'div', a: { id: 'cam-unsupported', class: 'fb_note', hidden: true }, c:
        'This browser has no Web Serial. Use Chrome or Edge on a desktop computer, or put the camera on WiFi and open its own address.' },
      { t: 'div', a: { id: 'app', class: 'fb_cam' }, c: { t: 'div', a: { class: 'fb_placeholder' }, c: [
        logo(72), p('Waiting for a camera. Connect it over USB and press ', { t: 'strong', c: 'Connect over USB' }, '.')] } },
      section('help', 'Help', 'If it does not connect',
        { t: 'ul', a: { class: 'fb_list' }, c: [
          li('Pick the port named "USB JTAG/serial debug unit" (or similar) in the browser\'s list.'),
          li('Close any other program using the port, such as a serial monitor; only one can have it open.'),
          li('The camera must run Firebrat firmware 0.1.0 or newer. See ', a('./#build', 'Build and flash'), '.'),
          li('On WiFi instead? Open the camera\'s own address for the same view.')
        ] })
    ] },
    footer
  ]
};

// ---------------------------------------------------------------- setup (Web Bluetooth)
const field = (label, id, type, ph) => ({ t: 'label', a: { class: 'fb_field', for: id }, c: [
  { t: 'span', c: label },
  { t: 'input', a: { id, type, placeholder: ph, class: 'bw_bccl_form_control', autocomplete: 'off', spellcheck: 'false' } }
] });
const card = (title, ...c) => ({ t: 'section', a: { class: 'fb_card' }, c: [{ t: 'h2', c: title }, ...c] });

const setup = {
  file: 'setup.html',
  title: 'Firebrat WiFi setup over Bluetooth (Web Bluetooth)',
  description: 'Give your Firebrat thermal camera your WiFi name and password from a phone or laptop over Bluetooth, right in the browser. Works in Chrome and Edge.',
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
    { t: 'main', a: { class: 'fb_main fb_narrow' }, c: [
      { t: 'div', a: { class: 'fb_page_head' }, c: [
        { t: 'div', a: { class: 'fb_kicker' }, c: 'Web Bluetooth' },
        { t: 'h1', c: 'WiFi setup' },
        p({ t: 'span', a: { class: 'fb_lead' }, c: 'Power the camera, connect to it over Bluetooth, and give it your WiFi. Your password goes only to the camera.' })
      ] },
      { t: 'div', a: { id: 'su-unsupported', class: 'fb_note', hidden: true }, c:
        'This browser has no Web Bluetooth. Use Chrome or Edge on desktop or Android (on iOS, the Bluefy browser), or set WiFi at the USB console: wifi "MySSID" "password".' },
      card('1. Find the camera',
        { t: 'div', a: { class: 'fb_connect' }, c: [
          { t: 'button', a: { id: 'su-connect', class: 'bw_bccl_btn bw_primary', type: 'button' }, c: 'Connect over Bluetooth' },
          { t: 'button', a: { id: 'su-disconnect', class: 'bw_bccl_btn bw_bccl_btn_outline bw_primary', type: 'button' }, c: 'Disconnect' }
        ] },
        { t: 'div', a: { id: 'su-status', class: 'fb_status', role: 'status' }, c: 'Not connected.' },
        { t: 'div', a: { id: 'su-go' } }),
      card('2. Choose a network',
        { t: 'div', a: { class: 'fb_connect' }, c: [
          { t: 'button', a: { id: 'su-scan', class: 'bw_bccl_btn bw_bccl_btn_outline bw_primary', type: 'button' }, c: 'Scan for networks' },
          { t: 'span', a: { id: 'su-scan-state', class: 'fb_muted' } }
        ] },
        { t: 'div', a: { id: 'su-nets', class: 'fb_nets' } },
        field('Network name (SSID)', 'su-ssid', 'text', 'MyNetwork'),
        field('Password', 'su-pass', 'password', 'leave empty for an open network'),
        { t: 'div', a: { class: 'fb_connect' }, c: [
          { t: 'button', a: { id: 'su-save', class: 'bw_bccl_btn bw_primary', type: 'button' }, c: 'Save and connect' },
          { t: 'button', a: { id: 'su-forget', class: 'bw_bccl_btn bw_bccl_btn_outline bw_primary', type: 'button' }, c: 'Forget saved WiFi' }
        ] }),
      section('when', 'Security', 'When the camera accepts setup',
        p('To keep neighbours from changing its WiFi, the camera only advertises over Bluetooth while no WiFi is saved, while it is not connected, for 5 minutes after power-up, or for 5 minutes after a long press on its KEY button (or ', code('ble on'), ' at the USB console). The password can be written but never read back.'))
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
  absolute: true,   // served at any path, so assets use absolute URLs
  jsonld: [],
  scripts: ['thermal.js', 'site.js'],
  body: [
    nav(''),
    { t: 'main', a: { class: 'fb_main fb_narrow fb_404' }, c: [
      logo(120),
      { t: 'h1', c: 'Too cold here.' },
      p('That page does not exist. The firebrat went looking for somewhere warmer.'),
      { t: 'div', a: { class: 'fb_cta' }, c: [btn('./', 'Go home', true), btn('camera.html', 'USB camera')] }
    ] },
    footer
  ]
};

module.exports = { pages: [home, camera, setup, notFound] };
