// The GitHub Pages site in docs/: SEO basics on every page, every local link
// and asset exists, the sitemap and manifest are valid.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, exists, htmlPages } from './helpers.mjs';

const pages = htmlPages();
const attr = (html, re) => (html.match(re) || [])[1];

test('there are the seven pages', () => {
  assert.deepEqual(pages.sort(), ['404.html', 'camera.html', 'docs.html', 'flash.html', 'how-it-works.html', 'index.html', 'setup.html']);
});

test('every page has the same top navigation and footer links', () => {
  const hrefs = (html, re) => [...(html.match(re) || [''])[0].matchAll(/href="([^"]+)"/g)].map((m) => m[1]);
  const nav = (p) => hrefs(read('docs/' + p), /<div class="fb_tabs">[\s\S]*?<\/div>/);
  const foot = (p) => hrefs(read('docs/' + p), /<nav class="fb_footer_links"[\s\S]*?<\/nav>/);
  const want = ['./', 'camera.html', 'setup.html', 'flash.html', 'how-it-works.html', 'docs.html'];
  for (const p of pages) {
    assert.deepEqual(nav(p), want, p + ' top navigation');
    assert.deepEqual(foot(p).slice(0, want.length), want, p + ' footer links');
  }
});

for (const page of pages) {
  const html = read('docs/' + page);
  test(`${page}: head has what search engines and link previews need`, () => {
    assert.match(html, /<html lang="en" class="bw_theme_alt">/, 'dark by default');
    const title = attr(html, /<title>([^<]+)<\/title>/);
    assert.ok(title && title.length >= 10 && title.length <= 90, `title length ${title && title.length}`);
    const desc = attr(html, /<meta name="description" content="([^"]+)"/);
    assert.ok(desc && desc.length >= 50 && desc.length <= 200, `description length ${desc && desc.length}`);
    const noindex = /<meta name="robots" content="noindex">/.test(html);
    if (!noindex) assert.match(html, /<link rel="canonical" href="https:\/\/deftio\.github\.io\/firebrat\//);
    assert.match(html, /<meta property="og:image" content="https:\/\/deftio\.github\.io\/firebrat\/img\/og\.png">/);
    assert.match(html, /<meta name="twitter:card" content="summary_large_image">/);
    assert.equal((html.match(/<h1[\s>]/g) || []).length, page === 'docs.html' ? 1 : 1, 'exactly one h1');
    for (const m of html.matchAll(/<script type="application\/ld\+json">([\s\S]*?)<\/script>/g)) JSON.parse(m[1]);
  });
  test(`${page}: every local link and asset exists`, () => {
    const refs = [...html.matchAll(/\s(?:href|src)="([^"]+)"/g)].map((m) => m[1])
      .filter((u) => !/^(https?:|mailto:|#|data:)/.test(u));
    for (const u of refs) {
      const file = u === './' ? 'index.html' : u.replace(/^\.\//, '').replace(/[#?].*$/, '');
      assert.ok(file === '' || exists('docs/' + file), `${page} -> ${u}`);
    }
  });
}

test('sitemap lists every indexable page and nothing missing', () => {
  const locs = [...read('docs/sitemap.xml').matchAll(/<loc>https:\/\/deftio\.github\.io\/firebrat\/([^<]*)<\/loc>/g)].map((m) => m[1] || 'index.html');
  const indexable = pages.filter((p) => !/noindex/.test(read('docs/' + p)));
  assert.deepEqual(locs.sort(), indexable.sort());
});

test('web manifest is valid and its icons exist', () => {
  const m = JSON.parse(read('docs/site.webmanifest'));
  assert.equal(m.short_name, 'Firebrat');
  for (const i of m.icons) assert.ok(exists('docs/' + i.src), i.src);
});

test('.nojekyll is present so Pages serves files as they are', () => {
  assert.ok(exists('docs/.nojekyll'));
});

test('website pages count views with the pinned GoatCounter script; the camera UI does not', () => {
  const tag = /<script data-goatcounter="https:\/\/deftio\.goatcounter\.com\/count" async src="https:\/\/gc\.zgo\.at\/count\.v5\.js"\s+crossorigin="anonymous" integrity="sha384-[A-Za-z0-9+/=]{64}"><\/script>/;
  for (const page of pages) assert.match(read('docs/' + page), tag, `${page} has the counter with an integrity hash`);
  assert.doesNotMatch(read('web/index.html'), /goatcounter|zgo\.at/, 'the camera web app never loads a counter');
});

// The Flash page (docs/flash.html, docs/flash.js), adapted from Pixelbrat's.
test('Flash page: vendored esptool-js and pako as published, with licences, and no minified bundle', () => {
  for (const d of ['docs/vendor/esptool-js-0.7.1', 'docs/vendor/pako-2.1.0']) assert.ok(exists(d + '/LICENSE'), d + ' LICENSE');
  assert.ok(!exists('docs/vendor/esptool-js-0.7.1/bundle.js'), 'the minified bundle is not vendored');
  assert.equal(JSON.parse(read('docs/vendor/esptool-js-0.7.1/package.json')).version, '0.7.1');
  const js = read('docs/flash.js'), html = read('docs/flash.html');
  assert.match(js, /from '\.\/vendor\/esptool-js-0\.7\.1\/lib\/index\.js'/);
  const map = JSON.parse(html.match(/<script type="importmap">([\s\S]*?)<\/script>/)[1]).imports;
  for (const [name, file] of Object.entries(map)) assert.ok(exists('docs/' + file.replace(/^\.\//, '')), name + ' -> ' + file);
  assert.deepEqual(Object.keys(map).sort(), ['atob-lite', 'pako'], 'the only bare imports esptool-js has');
  assert.match(read('THIRD_PARTY_NOTICES.md'), /esptool-js[\s\S]*pako/);
});

test('Flash page: keeps saved WiFi and settings unless asked, so NVS (0x9000) is never written on an update', () => {
  const js = read('docs/flash.js');
  assert.match(js, /const NVS = 0x9000, OTADATA = 0xe000, APP = 0x10000, PARTS = 0x8000;/);
  assert.match(js, /\{ data: b\.slice\(0, NVS\), address: 0 \}/, 'only bootloader and partition table below NVS');
  assert.match(js, /\{ data: b\.slice\(APP\), address: APP \}/, 'then the app, skipping NVS');
  assert.match(js, /eraseAll: !keeping/, 'erase only on a clean install');
  assert.match(js, /id: 'fl-keep', type: 'checkbox', checked: true/, 'keeping settings is the default');
  assert.match(js, /confirm\(/, 'a clean install asks first');
});

test('Flash page: published images are for tested boards, checked by SHA-256, at a rate USB-serial chips keep up with', () => {
  const m = JSON.parse(read('docs/firmware/manifest.json'));
  const py = read('tools/site_images.py');
  for (const im of m.images) {
    assert.ok(py.includes(`"${im.board}": (`), im.board + ' is in TESTED (tools/site_images.py)');
    assert.ok(exists('docs/firmware/' + im.file), im.file);
  }
  assert.equal(m.version, read('VERSION').trim(), 'the site carries the current version');
  const js = read('docs/flash.js');
  assert.ok(js.includes('await sha256(bytes) !== im.sha256'), 'a download is checked against the manifest');
  const baud = Number(js.match(/baudrate: (\d+)/)[1]);
  assert.ok(baud <= 460800, 'flashing at ' + baud);
});
