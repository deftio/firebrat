#!/usr/bin/env node
/* Build the GitHub Pages site into docs/ from site/.
 *
 *   node tools/build_site.js
 *
 * Each page in site/pages.js is TACO, rendered to static HTML with bitwrench's
 * bw.html() so the content is crawlable and previews well. In the browser,
 * bitwrench (vendored in docs/vendor) styles the page and runs the
 * interactive parts. Pages start dark (the bw_theme_alt class); a saved
 * light choice is applied before first paint.
 *
 * Also writes sitemap.xml, site.webmanifest and llms.txt, and copies the brand
 * assets, the page scripts, the demo frames and web/thermal.js (the painter
 * shared with the firmware). PNG images (og.png, apple-touch-icon.png) are
 * made by tools/render_images.js. Node standard library only.
 */
'use strict';
const fs = require('fs');
const path = require('path');

const ROOT = path.resolve(__dirname, '..');
const DOCS = path.join(ROOT, 'docs');
const BASE = 'https://deftio.github.io/firebrat/';
const THEME = require(path.join(ROOT, 'site/theme.js'));

const bw = require(path.join(DOCS, 'vendor/bitwrench.umd.min.js'));
const { pages } = require(path.join(ROOT, 'site/pages.js'));

const esc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
// bw.html() stamps lifecycle classes (a random bw_uuid_*, bw_lc) meant for live
// DOM. Static output does not need them, and random ones make every build differ.
const clean = (html) => html.replace(/ ?\bbw_uuid_[a-z0-9_]+/g, '').replace(/ ?\bbw_lc\b/g, '').replace(/ class=""/g, '');

// At-rules go last so media queries win over the base rules they adjust.
const rules = require(path.join(ROOT, 'site/styles.js'));
const ordered = {};
Object.keys(rules).filter((k) => k[0] !== '@').concat(Object.keys(rules).filter((k) => k[0] === '@'))
  .forEach((k) => { ordered[k] = rules[k]; });
const CSS = bw.css(ordered, { minify: true });


function head(pg) {
  const url = BASE + (pg.file === 'index.html' ? '' : pg.file);
  const img = BASE + pg.image;
  const meta = [
    '<meta charset="utf-8">',
    '<meta name="viewport" content="width=device-width,initial-scale=1">',
    // 404.html is served at any path, so it resolves everything from the site root.
    pg.absolute ? `<base href="${BASE}">` : null,
    `<title>${esc(pg.title)}</title>`,
    `<meta name="description" content="${esc(pg.description)}">`,
    pg.noindex ? null : `<link rel="canonical" href="${url}">`,
    `<meta name="robots" content="${pg.noindex ? 'noindex' : 'index,follow'}">`,
    '<meta name="color-scheme" content="dark light">',
    '<meta name="theme-color" content="#0b0c10">',
    '<link rel="icon" href="favicon.svg" type="image/svg+xml">',
    '<link rel="apple-touch-icon" href="img/apple-touch-icon.png">',
    '<link rel="manifest" href="site.webmanifest">',
    '<link rel="preload" href="img/logo.svg" as="image" type="image/svg+xml">',
    '<meta property="og:type" content="website">',
    '<meta property="og:site_name" content="Firebrat">',
    `<meta property="og:title" content="${esc(pg.title)}">`,
    `<meta property="og:description" content="${esc(pg.description)}">`,
    `<meta property="og:url" content="${url}">`,
    `<meta property="og:image" content="${img}">`,
    '<meta property="og:image:width" content="1200">',
    '<meta property="og:image:height" content="630">',
    `<meta property="og:image:alt" content="${esc(pg.imageAlt)}">`,
    '<meta name="twitter:card" content="summary_large_image">',
    `<meta name="twitter:title" content="${esc(pg.title)}">`,
    `<meta name="twitter:description" content="${esc(pg.description)}">`,
    `<meta name="twitter:image" content="${img}">`,
    ...pg.jsonld.map((j) => `<script type="application/ld+json">${JSON.stringify(j).replace(/</g, '\\u003c')}</script>`),
    '<script src="vendor/bitwrench.umd.min.js"></script>',
    // Dark by default (the html element carries bw_theme_alt); a saved light
    // choice is restored here, before first paint.
    `<script>bw.loadStyles(${JSON.stringify(THEME)});` +
      `try{if(localStorage.getItem('fb-theme')==='light')bw.setThemeMode('primary')}catch(e){}</script>`,
    `<style>${CSS}</style>`
  ];
  return meta.filter(Boolean).join('\n');
}

function page(pg) {
  const body = clean(bw.html(pg.body));
  const scripts = (pg.scripts || []).map((s) => `<script src="${s}"></script>`).join('\n');
  return `<!DOCTYPE html>\n<html lang="en" class="bw_theme_alt">\n<head>\n${head(pg)}\n</head>\n<body>\n${body}\n${scripts}\n</body>\n</html>\n`;
}

function write(rel, text) {
  const out = path.join(DOCS, rel);
  fs.mkdirSync(path.dirname(out), { recursive: true });
  fs.writeFileSync(out, text);
  console.log('  docs/' + rel);
}

const copy = (src, rel, prefix) => write(rel, (prefix || '') + fs.readFileSync(path.join(ROOT, src), 'utf8'));

console.log('build_site:');
for (const pg of pages) write(pg.file, page(pg));
copy('site/brand/logo.svg', 'img/logo.svg');
copy('site/brand/logo.svg', 'favicon.svg');
copy('site/brand/logo.svg', 'logo.svg');   // the device UI's top bar asks for it by this name
copy('site/img/how-it-works.svg', 'img/how-it-works.svg');
copy('site/demo-frames.json', 'demo-frames.json');
copy('site/site.js', 'site.js');
copy('site/camera.js', 'camera.js');
copy('site/setup.js', 'setup.js');
copy('web/thermal.js', 'thermal.js', '/* Copied from web/thermal.js by tools/build_site.js. Edit that file. */\n');
copy('llms.txt', 'llms.txt');
write('.nojekyll', '');   // serve files as they are: no Jekyll processing
write('site.webmanifest', JSON.stringify({
  name: 'Firebrat thermal camera', short_name: 'Firebrat', start_url: './', display: 'standalone',
  background_color: '#0b0c10', theme_color: '#0b0c10',
  icons: [{ src: 'img/logo.svg', sizes: 'any', type: 'image/svg+xml' },
          { src: 'img/apple-touch-icon.png', sizes: '180x180', type: 'image/png' }]
}, null, 2) + '\n');
const today = new Date().toISOString().slice(0, 10);
write('sitemap.xml', '<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n' +
  pages.filter((pg) => !pg.noindex)
    .map((pg) => `  <url><loc>${BASE}${pg.file === 'index.html' ? '' : pg.file}</loc><lastmod>${today}</lastmod></url>`).join('\n') +
  '\n</urlset>\n');
