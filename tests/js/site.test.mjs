// The GitHub Pages site in docs/: SEO basics on every page, every local link
// and asset exists, the sitemap and manifest are valid.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, exists, htmlPages } from './helpers.mjs';

const pages = htmlPages();
const attr = (html, re) => (html.match(re) || [])[1];

test('there are the six pages', () => {
  assert.deepEqual(pages.sort(), ['404.html', 'camera.html', 'docs.html', 'how-it-works.html', 'index.html', 'setup.html']);
});

test('every page has the same top navigation and footer links', () => {
  const hrefs = (html, re) => [...(html.match(re) || [''])[0].matchAll(/href="([^"]+)"/g)].map((m) => m[1]);
  const nav = (p) => hrefs(read('docs/' + p), /<div class="fb_tabs">[\s\S]*?<\/div>/);
  const foot = (p) => hrefs(read('docs/' + p), /<nav class="fb_footer_links"[\s\S]*?<\/nav>/);
  const want = ['./', 'camera.html', 'setup.html', 'how-it-works.html', 'docs.html'];
  for (const p of pages) {
    assert.deepEqual(nav(p), want, p + ' top navigation');
    assert.deepEqual(foot(p).slice(0, 5), want, p + ' footer links');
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
