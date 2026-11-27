/* Firebrat site styles, as data. tools/build_site.js runs them through
 * bw.css() at build time into a <style> block, so pages paint styled with no
 * extra request. bitwrench's theme (site/theme.js) styles its own components;
 * these tokens style ours, for dark (the default, html.bw_theme_alt) and light. */
'use strict';

const HEAT = 'linear-gradient(90deg, #7a0f8a, #c22a5a 30%, #ec5f1f 60%, #fba40a 85%, #fde16b)';
const HEAT_TEXT = 'linear-gradient(90deg, #d6336c, #ec5f1f 40%, #fba40a 75%, #fde16b)';   // readable on dark and light
const column = (max) => ({ maxWidth: max, margin: '0 auto', boxSizing: 'border-box' });

const dark = {
  '--fb-bg': '#0b0c10', '--fb-surface': '#14161c', '--fb-surface-2': '#1b1e26', '--fb-text': '#ecebea',
  '--fb-muted': '#a3a1a6', '--fb-border': 'rgba(255,255,255,.09)', '--fb-accent': '#ff7a1a',
  '--fb-glow': 'rgba(255,106,19,.18)', '--fb-code': '#101217', '--fb-nav': 'rgba(11,12,16,.78)'
};
const light = {
  '--fb-bg': '#faf8f5', '--fb-surface': '#ffffff', '--fb-surface-2': '#f3efe9', '--fb-text': '#1d1b1a',
  '--fb-muted': '#5f5a57', '--fb-border': 'rgba(0,0,0,.09)', '--fb-accent': '#d4500a',
  '--fb-glow': 'rgba(232,89,12,.12)', '--fb-code': '#f3efe9', '--fb-nav': 'rgba(250,248,245,.82)'
};

module.exports = {
  ':root': light,
  'html.bw_theme_alt': dark,
  html: { scrollBehavior: 'smooth' },
  body: { margin: 0, background: 'var(--fb-bg)', color: 'var(--fb-text)',
    font: '16px/1.6 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif', WebkitFontSmoothing: 'antialiased' },
  '::selection': { background: 'var(--fb-accent)', color: '#000' },
  'h1, h2, h3': { lineHeight: 1.15, letterSpacing: '-.015em' },
  'a': { color: 'var(--fb-accent)' },
  ':focus-visible': { outline: '2px solid var(--fb-accent)', outlineOffset: '2px', borderRadius: '4px' },
  '.fb_muted': { color: 'var(--fb-muted)' },
  '.fb_small': { fontSize: '14px' },
  '@media (prefers-reduced-motion: reduce)': { html: { scrollBehavior: 'auto' }, '*': { transition: 'none !important', animation: 'none !important' } },

  // header
  '.fb_header': { position: 'sticky', top: 0, zIndex: 10, background: 'var(--fb-nav)', backdropFilter: 'blur(10px)',
    WebkitBackdropFilter: 'blur(10px)', borderBottom: '1px solid var(--fb-border)' },
  '.fb_nav': { ...column('1120px'), padding: '10px 20px', display: 'flex', alignItems: 'center', justifyContent: 'space-between', gap: '12px', flexWrap: 'wrap' },
  '.fb_header a.fb_brand, .fb_footer a.fb_brand': { display: 'inline-flex', alignItems: 'center', gap: '10px', fontWeight: 800, fontSize: '20px',
    color: 'var(--fb-text)', textDecoration: 'none', letterSpacing: '-.01em' },
  '.fb_header a.fb_brand:hover': { textDecoration: 'none', color: 'var(--fb-text)' },
  '.fb_nav_links': { display: 'flex', gap: '4px', alignItems: 'center', flexWrap: 'wrap' },
  '.fb_header a.fb_nav_link': { color: 'var(--fb-muted)', textDecoration: 'none', padding: '6px 10px', borderRadius: '8px', fontSize: '15px' },
  '.fb_header a.fb_nav_link:hover': { color: 'var(--fb-text)', background: 'var(--fb-surface-2)', textDecoration: 'none' },
  '.fb_header a.fb_nav_link.fb_active': { color: 'var(--fb-text)', fontWeight: 600 },
  '.fb_theme_btn': { display: 'inline-flex', alignItems: 'center', justifyContent: 'center', width: '36px', height: '36px',
    marginLeft: '4px', borderRadius: '50%', border: '1px solid var(--fb-border)', background: 'transparent',
    color: 'var(--fb-text)', cursor: 'pointer' },
  '.fb_theme_btn:hover': { background: 'var(--fb-surface-2)' },

  // hero
  '.fb_hero': { position: 'relative', overflow: 'hidden', borderBottom: '1px solid var(--fb-border)',
    background: 'radial-gradient(60% 80% at 85% 20%, var(--fb-glow), transparent 70%), radial-gradient(50% 60% at 0% 100%, rgba(122,15,138,.14), transparent 70%)' },
  '.fb_hero_in': { ...column('1120px'), padding: '56px 20px 64px', display: 'grid', gridTemplateColumns: '1.05fr 1fr', gap: '48px', alignItems: 'center' },
  '@media (max-width: 900px)': {
    '.fb_hero_in': { gridTemplateColumns: '1fr', gap: '32px', padding: '36px 20px 44px' },
    '.fb_grid3': { gridTemplateColumns: '1fr 1fr' }
  },
  '@media (max-width: 600px)': {
    '.fb_grid3': { gridTemplateColumns: '1fr' },
    '.fb_compare': { gridTemplateColumns: '1fr 1fr' },
    '.fb_header a.fb_nav_link': { padding: '6px 7px', fontSize: '14px' }
  },
  '.fb_eyebrow': { display: 'inline-flex', alignItems: 'center', gap: '8px', padding: '4px 12px 4px 6px', borderRadius: '999px',
    border: '1px solid var(--fb-border)', background: 'var(--fb-surface)', fontSize: '14px', color: 'var(--fb-muted)', fontWeight: 600 },
  '.fb_hero h1': { fontSize: 'clamp(40px, 6.5vw, 68px)', margin: '18px 0 14px', fontWeight: 850 },
  '.fb_heat_text': { background: HEAT_TEXT, WebkitBackgroundClip: 'text', backgroundClip: 'text', color: 'transparent' },
  '.fb_lead': { fontSize: 'clamp(17px, 2vw, 20px)', color: 'var(--fb-muted)', maxWidth: '620px' },
  '.fb_cta': { display: 'flex', gap: '10px', flexWrap: 'wrap', alignItems: 'center', margin: '24px 0' },
  '.fb_cta a': { textDecoration: 'none' },
  '.fb_facts': { display: 'flex', gap: '22px', flexWrap: 'wrap', listStyle: 'none', padding: 0, margin: '8px 0 0', color: 'var(--fb-muted)', fontSize: '15px' },
  '.fb_facts b': { color: 'var(--fb-text)', fontSize: '18px' },

  // demo viewfinder
  '.fb_demo': { margin: 0, padding: '14px', borderRadius: '18px', background: 'var(--fb-surface)',
    border: '1px solid var(--fb-border)', boxShadow: '0 30px 80px -30px rgba(236,95,31,.35)' },
  '.fb_viewfinder': { position: 'relative', borderRadius: '12px', overflow: 'hidden', background: '#000', aspectRatio: '4/3' },
  '.fb_viewfinder canvas, .fb_viewfinder img': { width: '100%', height: '100%', display: 'block' },
  '.fb_vf_badge': { position: 'absolute', top: '10px', left: '10px', display: 'flex', alignItems: 'center', gap: '6px',
    padding: '3px 9px', borderRadius: '999px', background: 'rgba(0,0,0,.55)', color: '#fff', font: '600 12px/1.6 ui-monospace, monospace' },
  '.fb_dot': { width: '8px', height: '8px', borderRadius: '50%', background: '#ff3b30', animation: 'fb-blink 1.6s infinite' },
  '@keyframes fb-blink': { '50%': { opacity: 0.25 } },
  '.fb_vf_read': { position: 'absolute', right: '10px', bottom: '10px', display: 'flex', gap: '12px', padding: '3px 10px',
    borderRadius: '8px', background: 'rgba(0,0,0,.55)', color: '#fff', font: '12px/1.6 ui-monospace, monospace', fontVariantNumeric: 'tabular-nums' },
  '.fb_bar': { height: '8px', borderRadius: '4px', margin: '12px 0 10px', background: HEAT },
  '.fb_chips': { display: 'flex', gap: '6px', flexWrap: 'wrap', marginBottom: '8px' },
  '.fb_chip': { padding: '4px 12px', borderRadius: '999px', border: '1px solid var(--fb-border)', background: 'transparent',
    color: 'var(--fb-muted)', font: 'inherit', fontSize: '14px', cursor: 'pointer' },
  '.fb_chip:hover': { color: 'var(--fb-text)', borderColor: 'var(--fb-accent)' },
  '.fb_chip.fb_on': { background: 'var(--fb-accent)', borderColor: 'var(--fb-accent)', color: '#000', fontWeight: 600 },
  '.fb_demo figcaption': { marginTop: '6px' },

  // sections
  '.fb_main': { ...column('1120px'), padding: '8px 20px 24px' },
  '.fb_narrow': { maxWidth: '680px' },
  '.fb_section': { margin: '72px 0' },
  '.fb_section h2': { fontSize: 'clamp(26px, 3.4vw, 36px)', margin: '4px 0 18px', fontWeight: 800 },
  '.fb_kicker': { color: 'var(--fb-accent)', fontWeight: 700, fontSize: '13px', textTransform: 'uppercase', letterSpacing: '.12em' },
  '.fb_grid3': { display: 'grid', gridTemplateColumns: 'repeat(3, 1fr)', gap: '16px' },
  '.fb_feature': { padding: '22px', borderRadius: '14px', background: 'var(--fb-surface)', border: '1px solid var(--fb-border)' },
  '.fb_feature h3': { fontSize: '18px', margin: '14px 0 6px' },
  '.fb_feature p': { margin: 0, color: 'var(--fb-muted)' },
  '.fb_feature_icon': { width: '42px', height: '42px', borderRadius: '10px', display: 'flex', alignItems: 'center', justifyContent: 'center',
    color: '#000', background: 'linear-gradient(135deg, #fba40a, #ec5f1f 60%, #c22a5a)' },
  '.fb_compare': { display: 'grid', gridTemplateColumns: 'repeat(auto-fit, minmax(170px, 1fr))', gap: '14px' },
  '.fb_compare figure': { margin: 0 },
  '.fb_compare canvas': { width: '100%', height: 'auto', aspectRatio: '4/3', display: 'block', borderRadius: '10px', background: '#000' },
  '.fb_compare figcaption': { textAlign: 'center', fontSize: '14px', color: 'var(--fb-muted)', marginTop: '6px', fontFamily: 'ui-monospace, monospace' },
  '.fb_table_wrap': { overflowX: 'auto', borderRadius: '12px', border: '1px solid var(--fb-border)' },
  '.fb_table_wrap table': { width: '100%', margin: 0 },
  '.fb_steps': { paddingLeft: '22px' },
  '.fb_steps > li': { margin: '0 0 18px', paddingLeft: '6px' },
  '.fb_steps > li::marker': { color: 'var(--fb-accent)', fontWeight: 800 },
  '.fb_main pre': { overflow: 'auto', padding: '14px 16px', borderRadius: '10px', background: 'var(--fb-code)',
    border: '1px solid var(--fb-border)', fontSize: '14px', lineHeight: 1.55, margin: '10px 0' },
  '.fb_main code': { fontFamily: 'ui-monospace, SFMono-Regular, Menlo, monospace', fontSize: '.92em' },
  '.fb_diagram': { width: '100%', height: 'auto', margin: '4px 0 16px' },
  '.fb_faq': { borderBottom: '1px solid var(--fb-border)', padding: '14px 0' },
  '.fb_faq summary': { cursor: 'pointer', fontWeight: 650, fontSize: '17px' },
  '.fb_faq p': { color: 'var(--fb-muted)', margin: '10px 0 0' },
  '.fb_list li': { margin: '6px 0' },
  '.fb_note': { padding: '12px 14px', borderRadius: '10px', background: 'var(--fb-glow)', border: '1px solid var(--fb-border)', margin: '12px 0' },

  // page heads, camera and setup
  '.fb_page_head': { margin: '40px 0 8px' },
  '.fb_page_head h1': { fontSize: 'clamp(34px, 5vw, 48px)', margin: '6px 0 10px', fontWeight: 850 },
  '.fb_connect': { display: 'flex', gap: '10px', flexWrap: 'wrap', alignItems: 'center', margin: '18px 0' },
  '.fb_cam': { marginTop: '8px' },
  '.fb_cam .fb_topbar': { display: 'none' },
  '.fb_placeholder': { display: 'flex', flexDirection: 'column', alignItems: 'center', textAlign: 'center', gap: '8px',
    padding: '56px 20px', borderRadius: '16px', border: '1px dashed var(--fb-border)', background: 'var(--fb-surface)', color: 'var(--fb-muted)' },
  '.fb_card': { margin: '16px 0', padding: '22px', borderRadius: '14px', background: 'var(--fb-surface)', border: '1px solid var(--fb-border)' },
  '.fb_card h2': { fontSize: '20px', margin: '0 0 6px' },
  '.fb_field': { display: 'block', margin: '14px 0' },
  '.fb_field span': { display: 'block', fontSize: '14px', color: 'var(--fb-muted)', marginBottom: '4px' },
  '.fb_field input': { width: '100%', boxSizing: 'border-box' },
  '.fb_nets': { display: 'flex', flexDirection: 'column', gap: '4px', margin: '8px 0', maxHeight: '260px', overflow: 'auto' },
  '.fb_nets button': { display: 'flex', justifyContent: 'space-between', textAlign: 'left' },
  '.fb_status': { fontFamily: 'ui-monospace, monospace', fontSize: '14px', whiteSpace: 'pre-wrap', color: 'var(--fb-muted)' },
  '.fb_go': { fontSize: '18px', fontWeight: 600 },
  '.fb_404': { textAlign: 'center', padding: '80px 20px' },
  '.fb_404 .fb_cta': { justifyContent: 'center' },

  // footer
  '.fb_footer': { borderTop: '1px solid var(--fb-border)', marginTop: '40px', background: 'var(--fb-surface)' },
  '.fb_footer_in': { ...column('1120px'), padding: '28px 20px', display: 'grid', gridTemplateColumns: '1.4fr 1fr', gap: '18px 32px', alignItems: 'start' },
  '.fb_footer_brand': { display: 'flex', gap: '12px', alignItems: 'flex-start', maxWidth: '440px' },
  '.fb_footer_links': { display: 'flex', flexWrap: 'wrap', gap: '8px 18px', justifyContent: 'flex-end' },
  '.fb_footer .fb_footer_links a': { color: 'var(--fb-muted)', textDecoration: 'none' },
  '.fb_footer .fb_footer_links a:hover': { color: 'var(--fb-text)' },
  '@media (max-width: 700px)': { '.fb_footer_in': { gridTemplateColumns: '1fr' }, '.fb_footer_links': { justifyContent: 'flex-start' } }
};
