/* Firebrat docs page: renders the project README with quikdown.js.
 * The README stays the single source of truth; this page fetches the
 * current one from the main branch, fixes repo-relative links, gives the
 * headings ids, and builds the table of contents. */
document.addEventListener('DOMContentLoaded', function () {
  'use strict';
  var RAW = 'https://raw.githubusercontent.com/deftio/firebrat/main/README.md';
  var BLOB = 'https://github.com/deftio/firebrat/blob/main/';
  var doc = document.getElementById('doc'), toc = document.getElementById('doc-toc');

  function slug(t) { return t.toLowerCase().replace(/[^a-z0-9 -]/g, '').trim().replace(/\s+/g, '-'); }

  fetch(RAW).then(function (r) { if (!r.ok) throw new Error(r.status); return r.text(); }).then(function (md) {
    // The page has its own header: drop the README's leading HTML blocks (logo,
    // centred title) — quikdown escapes raw HTML, by design.
    var blocks = md.split(/\n\s*\n/);
    while (blocks.length && /^\s*</.test(blocks[0])) blocks.shift();
    md = blocks.join('\n\n');
    doc.innerHTML = quikdown(md, { inline_styles: false });

    // Repo-relative links: site images are served here, everything else from GitHub.
    doc.querySelectorAll('img[src]').forEach(function (img) {
      var s = img.getAttribute('src');
      if (/^docs\//.test(s)) img.setAttribute('src', s.slice(5));
      img.setAttribute('loading', 'lazy');
    });
    doc.querySelectorAll('a[href]').forEach(function (a) {
      var h = a.getAttribute('href');
      if (/^(https?:|mailto:|#)/.test(h)) return;
      a.setAttribute('href', BLOB + h.replace(/^\.\//, ''));
    });

    // Heading ids (GitHub style), so README anchors like #quick-start work here too.
    var items = [];
    doc.querySelectorAll('h1, h2, h3').forEach(function (h) {
      h.id = slug(h.textContent);
      if (h.tagName === 'H2') items.push({ t: 'a', a: { href: '#' + h.id }, c: h.textContent });
    });
    doc.querySelector('h1') && doc.querySelector('h1').remove();   // the page head already says it
    bw.mount('#doc-toc', { t: 'div', c: [{ t: 'div', a: { class: 'fb_toc_title' }, c: 'On this page' }].concat(items) });
    if (location.hash) { var el = document.getElementById(location.hash.slice(1)); if (el) el.scrollIntoView(); }
  }).catch(function (e) {
    doc.innerHTML = '';
    bw.mount('#doc', { t: 'p', c: ['Could not load the README (' + e.message + '). Read it ',
      { t: 'a', a: { href: 'https://github.com/deftio/firebrat#readme' }, c: 'on GitHub' }, '.'] });
  });
});
