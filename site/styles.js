/* Firebrat site styles, as data. tools/build_site.js runs them through
 * bw.css() at build time into a <style> block, so pages paint styled with no
 * extra request. Layout follows the deftio project sites (bitwrench,
 * quikdown): thin top bar with tab links, compact gradient hero, an install
 * strip, then content in cards with a tinted header. Dark is the default
 * (html.bw_theme_alt); these tokens cover both themes. */
'use strict';

const MAX = '1180px';
const column = { maxWidth: MAX, margin: '0 auto', padding: '0 24px', boxSizing: 'border-box' };
const mono = 'ui-monospace, SFMono-Regular, Menlo, Consolas, monospace';

const dark = {
  '--fb-bg': '#0d0e12', '--fb-surface': '#15171d', '--fb-surface-2': '#1c1f27', '--fb-head': '#191c23',
  '--fb-text': '#e7e5e4', '--fb-muted': '#9d9aa1', '--fb-border': 'rgba(255,255,255,.08)',
  '--fb-accent': '#ff7a1a', '--fb-accent-soft': 'rgba(255,122,26,.14)', '--fb-code': '#0f1116'
};
const light = {
  '--fb-bg': '#f6f4f1', '--fb-surface': '#ffffff', '--fb-surface-2': '#f1ede8', '--fb-head': '#f8f1ea',
  '--fb-text': '#1f1c1a', '--fb-muted': '#625c58', '--fb-border': 'rgba(0,0,0,.09)',
  '--fb-accent': '#d4500a', '--fb-accent-soft': 'rgba(212,80,10,.10)', '--fb-code': '#f3efe9'
};

module.exports = {
  ':root': light,
  'html.bw_theme_alt': dark,
  body: { margin: 0, background: 'var(--fb-bg)', color: 'var(--fb-text)',
    font: '15px/1.6 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif', WebkitFontSmoothing: 'antialiased' },
  '::selection': { background: 'var(--fb-accent)', color: '#000' },
  'h1, h2, h3': { lineHeight: 1.2, letterSpacing: '-.01em' },
  'main a, footer a': { color: 'var(--fb-accent)' },
  ':focus-visible': { outline: '2px solid var(--fb-accent)', outlineOffset: '2px' },
  '.fb_muted': { color: 'var(--fb-muted)' },
  '.fb_small': { fontSize: '13px' },
  '@media (prefers-reduced-motion: reduce)': { '*': { transition: 'none !important', animation: 'none !important' } },

  // ---- top bar: thin and always dark, like the other deftio sites ----
  '.fb_topnav': { position: 'sticky', top: 0, zIndex: 20, background: '#111216', borderBottom: '1px solid rgba(255,255,255,.07)' },
  '.fb_topnav_in': { ...column, height: '52px', display: 'flex', alignItems: 'center', gap: '18px' },
  '.fb_topnav a.fb_logo': { display: 'inline-flex', alignItems: 'center', gap: '8px', color: '#f2f0ee', textDecoration: 'none',
    fontWeight: 700, fontSize: '17px', letterSpacing: '-.01em', marginRight: '6px' },
  '.fb_topnav a.fb_logo:hover': { color: '#fff', textDecoration: 'none' },
  '.fb_ver': { fontSize: '12px', fontWeight: 500, color: '#8e8b92', fontFamily: mono },
  '.fb_tabs': { display: 'flex', gap: '2px', alignItems: 'center', overflowX: 'auto', scrollbarWidth: 'none' },
  '.fb_topnav a.fb_tab': { color: '#b9b6bd', textDecoration: 'none', padding: '6px 11px', borderRadius: '6px', fontSize: '14px',
    fontWeight: 500, whiteSpace: 'nowrap' },
  '.fb_topnav a.fb_tab:hover': { color: '#fff', background: 'rgba(255,255,255,.06)', textDecoration: 'none' },
  '.fb_topnav a.fb_tab.fb_active': { color: '#fff', background: '#c2410c' },
  '.fb_topnav_right': { marginLeft: 'auto', display: 'flex', gap: '8px', alignItems: 'center' },
  '.fb_topnav .fb_icon_btn, .fb_topnav a.fb_icon_btn': { width: '32px', height: '32px', display: 'inline-flex', alignItems: 'center', justifyContent: 'center',
    borderRadius: '6px', border: '1px solid rgba(255,255,255,.14)', background: 'transparent', color: '#d8d5d9', cursor: 'pointer',
    textDecoration: 'none' },
  '.fb_topnav .fb_icon_btn:hover, .fb_topnav a.fb_icon_btn:hover': { background: 'rgba(255,255,255,.07)', color: '#fff' },

  // ---- hero: compact gradient band, iron-palette colours ----
  '.fb_hero': { position: 'relative', overflow: 'hidden', color: '#fff',
    background: 'linear-gradient(120deg, #1b0a2a 0%, #4a0f5c 35%, #9a1d4a 65%, #c2410c 100%)' },
  '.fb_hero::after': { content: '""', position: 'absolute', inset: 0, pointerEvents: 'none',
    background: 'radial-gradient(40% 80% at 92% 10%, rgba(251,164,10,.35), transparent 70%)' },
  '.fb_hero_in': { ...column, position: 'relative', zIndex: 1, padding: '26px 24px 24px', display: 'grid',
    gridTemplateColumns: 'minmax(0, 1fr) 360px', gap: '32px', alignItems: 'center' },
  '.fb_hero_brand': { display: 'flex', alignItems: 'center', gap: '12px', marginBottom: '10px' },
  '.fb_hero_brand b': { fontSize: '40px', fontWeight: 800, letterSpacing: '-.025em' },
  '.fb_hero_brand .fb_ver': { color: 'rgba(255,255,255,.6)', alignSelf: 'flex-end', marginBottom: '9px' },
  '.fb_hero h1': { fontSize: '24px', fontWeight: 700, margin: '0 0 8px' },
  '.fb_hero p': { margin: '0 0 12px', maxWidth: '640px', color: 'rgba(255,255,255,.86)' },
  '.fb_pills': { display: 'flex', flexWrap: 'wrap', gap: '4px 0', listStyle: 'none', padding: 0, margin: '0 0 16px',
    fontSize: '13px', color: 'rgba(255,255,255,.78)' },
  '.fb_pills li + li::before': { content: '"·"', margin: '0 10px', opacity: 0.6 },
  '.fb_actions': { display: 'flex', gap: '10px', flexWrap: 'wrap' },
  '.fb_btn': { display: 'inline-flex', alignItems: 'center', gap: '6px', padding: '8px 18px', borderRadius: '6px', fontWeight: 600,
    fontSize: '14px', textDecoration: 'none', border: '1px solid transparent', cursor: 'pointer', fontFamily: 'inherit', lineHeight: 1.4 },
  'a.fb_btn_light': { background: '#fff', color: '#7c2d12' },
  'a.fb_btn_light:hover': { background: '#fff3ea', textDecoration: 'none' },
  'a.fb_btn_ghost': { color: '#fff', borderColor: 'rgba(255,255,255,.45)' },
  'a.fb_btn_ghost:hover': { background: 'rgba(255,255,255,.1)', textDecoration: 'none' },

  // demo, in the hero
  '.fb_demo': { margin: 0, padding: '10px', borderRadius: '10px', background: 'rgba(10,10,14,.55)', border: '1px solid rgba(255,255,255,.12)' },
  '.fb_viewfinder': { position: 'relative', borderRadius: '6px', overflow: 'hidden', background: '#000', aspectRatio: '4/3' },
  '.fb_viewfinder canvas, .fb_viewfinder img': { width: '100%', height: '100%', display: 'block' },
  '.fb_vf_tag': { position: 'absolute', top: '8px', left: '8px', display: 'flex', alignItems: 'center', gap: '6px', padding: '2px 8px',
    borderRadius: '4px', background: 'rgba(0,0,0,.6)', color: '#fff', font: '600 11px/1.6 ' + mono },
  '.fb_dot': { width: '7px', height: '7px', borderRadius: '50%', background: '#ff3b30', animation: 'fb-blink 1.6s infinite' },
  '@keyframes fb-blink': { '50%': { opacity: 0.25 } },
  '.fb_vf_read': { position: 'absolute', right: '8px', bottom: '8px', padding: '2px 8px', borderRadius: '4px', background: 'rgba(0,0,0,.6)',
    color: '#fff', font: '11px/1.6 ' + mono, fontVariantNumeric: 'tabular-nums' },
  '.fb_bar': { height: '6px', borderRadius: '3px', margin: '8px 0' },
  '.fb_chips': { display: 'flex', gap: '4px', flexWrap: 'wrap', marginTop: '6px' },
  '.fb_chip': { padding: '2px 9px', borderRadius: '4px', border: '1px solid rgba(255,255,255,.18)', background: 'transparent',
    color: 'rgba(255,255,255,.8)', fontFamily: 'inherit', fontSize: '12px', cursor: 'pointer' },
  '.fb_chip:hover': { borderColor: '#ffb27a', color: '#fff' },
  '.fb_chip.fb_on': { background: '#ff7a1a', borderColor: '#ff7a1a', color: '#1a0b02', fontWeight: 600 },

  // ---- install strip ----
  '.fb_strip': { background: 'var(--fb-surface)', borderBottom: '1px solid var(--fb-border)' },
  '.fb_strip_in': { ...column, minHeight: '50px', display: 'flex', alignItems: 'center', gap: '14px', flexWrap: 'wrap', padding: '8px 24px' },
  '.fb_strip_label': { fontSize: '12px', fontWeight: 700, letterSpacing: '.12em', textTransform: 'uppercase', color: 'var(--fb-muted)' },
  '.fb_strip code': { fontFamily: mono, fontSize: '13px', padding: '4px 10px', borderRadius: '5px', background: 'var(--fb-code)',
    border: '1px solid var(--fb-border)' },
  '.fb_strip_right': { marginLeft: 'auto', display: 'flex', gap: '8px' },
  'a.fb_btn_dark': { background: 'var(--fb-surface-2)', color: 'var(--fb-text)', border: '1px solid var(--fb-border)', padding: '5px 12px', fontSize: '13px' },
  'a.fb_btn_dark:hover': { borderColor: 'var(--fb-accent)', textDecoration: 'none' },

  // ---- content cards ----
  '.fb_main': { ...column, padding: '20px 24px 8px' },
  '.fb_narrow': { maxWidth: '760px' },
  '.fb_card': { background: 'var(--fb-surface)', border: '1px solid var(--fb-border)', borderRadius: '8px', margin: '0 0 18px', overflow: 'hidden' },
  '.fb_card_head': { background: 'var(--fb-head)', borderBottom: '1px solid var(--fb-border)', borderLeft: '4px solid var(--fb-accent)',
    padding: '10px 18px' },
  '.fb_card_head h2': { fontSize: '17px', fontWeight: 650, margin: 0 },
  '.fb_card_body': { padding: '16px 18px' },
  '.fb_card_body > p:first-child': { marginTop: 0 },
  '.fb_card_body > :last-child': { marginBottom: 0 },
  '.fb_grid3': { display: 'grid', gridTemplateColumns: 'repeat(3, 1fr)', gap: '12px' },
  '.fb_grid2': { display: 'grid', gridTemplateColumns: '1fr 1fr', gap: '18px' },
  '.fb_feature': { padding: '12px 14px', borderRadius: '6px', background: 'var(--fb-surface-2)', border: '1px solid var(--fb-border)' },
  '.fb_feature h3': { display: 'flex', alignItems: 'center', gap: '8px', fontSize: '15px', margin: '0 0 4px' },
  '.fb_feature p': { margin: 0, color: 'var(--fb-muted)', fontSize: '14px' },
  '.fb_feature svg': { color: 'var(--fb-accent)', flex: 'none' },
  '.fb_compare': { display: 'grid', gridTemplateColumns: 'repeat(auto-fit, minmax(96px, 1fr))', gap: '10px' },
  '.fb_compare figure': { margin: 0 },
  '.fb_compare canvas': { width: '100%', height: 'auto', aspectRatio: '4/3', display: 'block', borderRadius: '5px', background: '#000' },
  '.fb_compare figcaption': { textAlign: 'center', fontSize: '12px', color: 'var(--fb-muted)', marginTop: '4px', fontFamily: mono },
  '.fb_main table': { width: '100%', borderCollapse: 'collapse', fontSize: '14px' },
  '.fb_main th, .fb_main td': { textAlign: 'left', padding: '7px 10px', borderBottom: '1px solid var(--fb-border)', verticalAlign: 'top' },
  '.fb_main th': { fontSize: '12px', textTransform: 'uppercase', letterSpacing: '.06em', color: 'var(--fb-muted)', fontWeight: 600 },
  '.fb_main pre': { overflow: 'auto', padding: '10px 14px', borderRadius: '6px', background: 'var(--fb-code)', border: '1px solid var(--fb-border)',
    fontSize: '13px', lineHeight: 1.55, margin: '8px 0' },
  '.fb_main code': { fontFamily: mono, fontSize: '.92em' },
  '.fb_steps': { margin: 0, paddingLeft: '20px' },
  '.fb_steps > li': { margin: '0 0 10px' },
  '.fb_steps > li::marker': { color: 'var(--fb-accent)', fontWeight: 700 },
  '.fb_diagram': { width: '100%', height: 'auto', display: 'block', margin: '0 0 8px' },
  '.fb_faq': { borderBottom: '1px solid var(--fb-border)', padding: '9px 0' },
  '.fb_faq:last-child': { borderBottom: 0 },
  '.fb_faq summary': { cursor: 'pointer', fontWeight: 600 },
  '.fb_faq p': { color: 'var(--fb-muted)', margin: '6px 0 2px' },
  '.fb_note': { padding: '10px 14px', borderRadius: '6px', background: 'var(--fb-accent-soft)', border: '1px solid var(--fb-border)', margin: '0 0 14px' },

  // ---- page heads and controls (camera, setup) ----
  '.fb_pagehead': { background: 'var(--fb-surface)', borderBottom: '1px solid var(--fb-border)' },
  '.fb_pagehead_in': { ...column, padding: '18px 24px 16px' },
  '.fb_pagehead h1': { fontSize: '24px', margin: '0 0 4px', fontWeight: 750 },
  '.fb_pagehead p': { margin: 0, color: 'var(--fb-muted)', maxWidth: '760px' },
  '.fb_connect': { display: 'flex', gap: '8px', flexWrap: 'wrap', alignItems: 'center', margin: '0 0 14px' },
  'button.fb_btn_primary': { background: 'var(--fb-accent)', color: '#160800', border: '1px solid var(--fb-accent)' },
  'button.fb_btn_primary:hover': { filter: 'brightness(1.08)' },
  'button.fb_btn_outline': { background: 'transparent', color: 'var(--fb-text)', border: '1px solid var(--fb-border)' },
  'button.fb_btn_outline:hover': { borderColor: 'var(--fb-accent)' },
  'button.fb_btn:disabled': { opacity: 0.45, cursor: 'not-allowed' },
  '.fb_cam .fb_topbar': { display: 'none' },
  '.fb_placeholder': { display: 'flex', flexDirection: 'column', alignItems: 'center', textAlign: 'center', gap: '6px',
    padding: '44px 20px', borderRadius: '8px', border: '1px dashed var(--fb-border)', background: 'var(--fb-surface)', color: 'var(--fb-muted)' },
  '.fb_field': { display: 'block', margin: '10px 0' },
  '.fb_field span': { display: 'block', fontSize: '13px', color: 'var(--fb-muted)', marginBottom: '4px' },
  '.fb_field input': { width: '100%', boxSizing: 'border-box' },
  '.fb_nets': { display: 'flex', flexDirection: 'column', gap: '4px', margin: '6px 0', maxHeight: '240px', overflow: 'auto' },
  '.fb_nets button': { display: 'flex', justifyContent: 'space-between', textAlign: 'left' },
  '.fb_status': { fontFamily: mono, fontSize: '13px', whiteSpace: 'pre-wrap', color: 'var(--fb-muted)' },
  '.fb_go': { fontSize: '16px', fontWeight: 600 },
  '.fb_404': { textAlign: 'center', padding: '60px 20px' },
  '.fb_404 .fb_actions': { justifyContent: 'center' },

  // ---- footer ----
  '.fb_footer': { borderTop: '1px solid var(--fb-border)', marginTop: '18px' },
  '.fb_footer_in': { ...column, padding: '16px 24px 22px', display: 'flex', gap: '10px 22px', flexWrap: 'wrap', alignItems: 'center',
    fontSize: '13px', color: 'var(--fb-muted)' },
  '.fb_footer_in img': { verticalAlign: 'middle' },
  '.fb_footer a': { color: 'var(--fb-muted)', textDecoration: 'none' },
  '.fb_footer a:hover': { color: 'var(--fb-text)' },
  '.fb_footer_links': { marginLeft: 'auto', display: 'flex', gap: '16px', flexWrap: 'wrap' },

  // ---- responsive ----
  '@media (max-width: 920px)': {
    '.fb_hero_in': { gridTemplateColumns: '1fr', gap: '18px' },
    '.fb_grid3': { gridTemplateColumns: '1fr 1fr' },
    '.fb_grid2': { gridTemplateColumns: '1fr' }
  },
  '@media (max-width: 600px)': {
    '.fb_topnav_in': { gap: '8px', padding: '0 12px' },
    '.fb_ver': { display: 'none' },
    '.fb_topnav a.fb_tab': { padding: '6px 8px', fontSize: '13px' },
    '.fb_grid3': { gridTemplateColumns: '1fr' },
    '.fb_hero_brand b': { fontSize: '32px' },
    '.fb_strip_right': { marginLeft: 0 }
  }
};
