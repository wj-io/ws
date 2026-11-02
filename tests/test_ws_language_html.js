'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const directory = path.join(__dirname, '../docs/language');
const html = fs.readFileSync(path.join(directory, 'index.html'), 'utf8');
const script = fs.readFileSync(path.join(directory, 'assets/app.js'), 'utf8');
const metadata = JSON.parse(/<script type="application\/json" id="catalog">([^]*?)<\/script>/.exec(html)[1]);

// A small DOM model exercises the shipped script's navigation and ARIA state.
// No browser, external dependencies, network or source files are modified.
class Element {
    constructor(id, dataset = {}) {
        this.id = id; this.dataset = dataset; this.handlers = new Map(); this.attributes = {};
        this.value = ''; this.hidden = false; this.textContent = '';
        const classes = new Set();
        this.classList = {
            contains: value => classes.has(value),
            remove: value => classes.delete(value),
            toggle(value, force) { const enabled = force === undefined ? !classes.has(value) : force; if (enabled) classes.add(value); else classes.delete(value); return enabled; },
        };
    }
    addEventListener(name, callback) { this.handlers.set(name, [...(this.handlers.get(name) || []), callback]); }
    emit(name, event = {}) { for (const callback of this.handlers.get(name) || []) callback(event); }
    setAttribute(name, value) { this.attributes[name] = value; }
    get open() { return this._open || false; }
    set open(value) { if (this.open !== value) { this._open = value; this.emit('toggle'); } }
    closest(selector) {
        if (selector === '[data-entry-link]' && this.dataset.entryLink) return this;
        if (selector === '[data-chapter]' && this.dataset.chapter) return this;
        return undefined;
    }
    scrollIntoView() { this.scrolled = true; }
    focus() { this.focused = true; }
}

function page({ mobile = false, hash = '', saved = '{}' } = {}) {
    const elements = new Map(['catalog', 'chapter', 'search', 'status', 'count', 'empty', 'content', 'fold-all', 'toggle-menu'].map(id => [id, new Element(id)]));
    elements.get('catalog').textContent = JSON.stringify(metadata);
    elements.get('status').value = 'all';
    const groups = metadata.sections.map(section => new Element('', { navSection: section.id }));
    const links = metadata.entries.map(entry => new Element('', { entryLink: entry.id }));
    let articles = [];
    const content = elements.get('content');
    content.replaceChildren = fragment => { articles = fragment; };
    content.querySelectorAll = selector => selector === 'article' ? articles : [];
    const templates = metadata.sections.map(section => ({
        dataset: { chapterTemplate: section.id },
        content: { cloneNode: () => metadata.entries.filter(entry => entry.section === section.id).map(entry => new Element(entry.id)) },
    }));
    const document = new Element();
    document.body = new Element('body');
    document.activeElement = { tagName: 'BODY' };
    document.getElementById = id => elements.get(id) || articles.find(article => article.id === id);
    document.querySelectorAll = selector => selector.startsWith('template') ? templates : selector === '[data-nav-section]' ? groups : links;
    const window = new Element();
    const media = new Element(); media.matches = mobile;
    let stored = saved;
    const localStorage = { getItem: () => stored, setItem: (_key, value) => { stored = value; } };
    let currentHash = hash;
    const location = {
        get hash() { return currentHash; },
        set hash(value) { const next = value.startsWith('#') ? value : '#' + value; if (next !== currentHash) { currentHash = next; window.emit('hashchange'); } },
    };
    vm.runInNewContext(script, { document, window, location, localStorage, matchMedia: () => media, requestAnimationFrame: callback => callback(), setTimeout, navigator: {} });
    return {
        elements, groups, links, media, location, articles: () => articles,
        stored: () => JSON.parse(stored),
        click(element) { document.emit('click', { target: element, preventDefault() {} }); },
        escape() { document.emit('keydown', { key: 'Escape' }); },
    };
}

test('language page mounts only the chosen chapter and expands its navigation', () => {
    const p = page();
    const second = metadata.sections[1].id;
    const target = metadata.entries.find(entry => entry.section === second);
    p.click(new Element('', { chapter: second }));
    assert.equal(p.elements.get('chapter').value, second);
    assert.equal(p.groups.find(group => group.dataset.navSection === second).open, true);
    assert.deepEqual(p.articles().map(article => article.id), metadata.entries.filter(entry => entry.section === second).map(entry => entry.id));
    assert.equal(p.location.hash, '#' + target.id);
    p.elements.get('fold-all').emit('click');
    assert(p.groups.every(group => !group.open));
    assert(Object.values(p.stored()).every(value => value === false));
});

test('clicking the current hash clears filters and restores a hidden entry', () => {
    const first = metadata.entries[0];
    const p = page({ hash: '#' + first.id });
    p.elements.get('search').value = '不存在的检索条件-xyz';
    p.elements.get('search').emit('input');
    assert(p.articles().every(article => article.hidden));
    p.click(p.links.find(link => link.dataset.entryLink === first.id));
    assert.equal(p.elements.get('search').value, '');
    assert(p.articles().every(article => !article.hidden));
});

test('menu ARIA follows mobile, desktop, Escape and viewport changes', () => {
    const p = page({ mobile: true, saved: 'null' });
    const menu = p.elements.get('toggle-menu');
    assert.equal(menu.attributes['aria-expanded'], 'false');
    menu.emit('click'); assert.equal(menu.attributes['aria-expanded'], 'true');
    p.escape(); assert.equal(menu.attributes['aria-expanded'], 'false');
    p.media.matches = false; p.media.emit('change');
    assert.equal(menu.attributes['aria-expanded'], 'true');
    menu.emit('click'); assert.equal(menu.attributes['aria-expanded'], 'false');
    p.media.matches = true; p.media.emit('change');
    assert.equal(menu.attributes['aria-expanded'], 'false');
    menu.emit('click'); assert.equal(menu.attributes['aria-expanded'], 'true');
    p.click(p.links[0]); assert.equal(menu.attributes['aria-expanded'], 'false');
});

test('generated HTML preserves setting limits and distinguishes internal SDK APIs', () => {
    const editor = /<article[^>]*id="editor-ws-language"[^]*?<\/article>/.exec(html)[0];
    assert.match(editor, /允许值：<code>server<\/code>、<code>test<\/code>/);
    assert.match(editor, /范围（含端点）：100–10000/);
    assert.match(editor, /范围（含端点）：1000–300000/);
    assert.match(editor, /单位：毫秒/);
    for (const id of ['sdk-test-collect', 'sdk-test-run']) {
        const card = new RegExp(`<article[^>]*id="${id}"[^]*?<\\/article>`).exec(html)[0];
        assert.match(card, /scope-internal-test">内部测试接口/);
    }
    assert.match(html, /aria-controls="sidebar"/);
});

test('language reference exposes canonical .wd declarations and actual SDK source links', () => {
    const index = JSON.parse(fs.readFileSync(path.join(__dirname, '../language/sdk/index.json'), 'utf8'));
    assert(index.modules.length >= 6);
    for (const module of index.modules) {
        assert(module.path.endsWith('.wd'));
        assert(html.includes(`../../language/sdk/${module.path}`));
        assert(fs.existsSync(path.join(__dirname, '../language/sdk', module.path)));
    }
    const sourceFiles = /<article[^>]*id="language-source-files"[^]*?<\/article>/.exec(html)[0];
    assert.match(sourceFiles, /\.wd/);
});
