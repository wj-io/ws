"use strict";
(() => {
  const byId = id => document.getElementById(id);
  const metadata = JSON.parse(byId("catalog").textContent);
  const lookup = new Map(metadata.entries.map(item => [item.id, item]));
  const templates = new Map([...document.querySelectorAll("template[data-chapter-template]")].map(node => [node.dataset.chapterTemplate, node]));
  const groups = [...document.querySelectorAll("[data-nav-section]")];
  const chapter = byId("chapter"), search = byId("search"), status = byId("status");
  let mounted = null;
  const fold = text => text.normalize("NFKC").toLocaleLowerCase().replace(/[\s._:#()\-]+/g, "");
  const saved = () => { try { const value = JSON.parse(localStorage.getItem("ws.language.navigation.v1") || "{}"); return value && typeof value === "object" && !Array.isArray(value) ? value : {}; } catch { return {}; } };
  const state = saved();
  const save = () => { try { localStorage.setItem("ws.language.navigation.v1", JSON.stringify(state)); } catch {} };
  for (const group of groups) {
    group.open = Boolean(state[group.dataset.navSection]);
    group.addEventListener("toggle", () => { state[group.dataset.navSection] = group.open; save(); });
  }
  function filter() {
    const terms = search.value.trim().split(/\s+/).filter(Boolean).map(fold);
    let visible = 0;
    for (const article of byId("content").querySelectorAll("article")) {
      const item = lookup.get(article.id);
      const matches = (status.value === "all" || status.value === item.status) && terms.every(term => fold(item.text).includes(term));
      article.hidden = !matches;
      if (matches) visible++;
    }
    byId("count").textContent = visible + " 个条目";
    byId("empty").hidden = visible !== 0;
  }
  function mount(section, anchor) {
    if (!templates.has(section)) section = metadata.sections[0].id;
    if (mounted !== section) {
      byId("content").replaceChildren(templates.get(section).content.cloneNode(true));
      mounted = section;
    }
    chapter.value = section;
    for (const group of groups) {
      group.classList.toggle("is-current", group.dataset.navSection === section);
      if (anchor && group.dataset.navSection === section) group.open = true;
    }
    for (const link of document.querySelectorAll("[data-entry-link]")) link.classList.toggle("active", link.dataset.entryLink === anchor);
    filter();
    if (anchor) {
      const node = byId(anchor);
      if (node && !node.hidden) requestAnimationFrame(() => node.scrollIntoView({ block: "start" }));
    }
  }
  function navigate() {
    let anchor = "";
    try { anchor = decodeURIComponent(location.hash.slice(1)); } catch {}
    const entry = lookup.get(anchor);
    if (entry) {
      search.value = ""; status.value = "all";
      mount(entry.section, anchor);
    } else mount(mounted || metadata.sections[0].id);
  }
  function showEntry(id) {
    if (location.hash.slice(1) === id) navigate();
    else location.hash = id;
  }
  chapter.addEventListener("change", () => {
    search.value = ""; status.value = "all";
    const first = metadata.entries.find(entry => entry.section === chapter.value);
    if (first) showEntry(first.id);
  });
  search.addEventListener("input", filter); status.addEventListener("change", filter);
  byId("fold-all").addEventListener("click", () => { for (const group of groups) group.open = false; });
  const menu = byId("toggle-menu");
  const mobile = matchMedia("(max-width:900px)");
  const syncMenu = () => menu.setAttribute("aria-expanded", String(mobile.matches ? document.body.classList.contains("menu-open") : !document.body.classList.contains("menu-hidden")));
  const closeMobileMenu = () => { document.body.classList.remove("menu-open"); syncMenu(); };
  menu.addEventListener("click", () => {
    if (mobile.matches) document.body.classList.toggle("menu-open");
    else document.body.classList.toggle("menu-hidden");
    syncMenu();
  });
  mobile.addEventListener("change", syncMenu); syncMenu();
  document.addEventListener("click", async event => {
    const nav = event.target.closest("[data-chapter]");
    if (nav) { event.preventDefault(); const first = metadata.entries.find(entry => entry.section === nav.dataset.chapter); if (first) showEntry(first.id); closeMobileMenu(); }
    const entryLink = event.target.closest("[data-entry-link]");
    if (entryLink) { event.preventDefault(); showEntry(entryLink.dataset.entryLink); closeMobileMenu(); }
    const button = event.target.closest(".copy-code");
    if (button) {
      const value = button.closest("figure").querySelector("code").textContent;
      try { await navigator.clipboard.writeText(value); button.textContent = "已复制"; }
      catch { const box = document.createElement("textarea"); box.value = value; document.body.append(box); box.select(); document.execCommand("copy"); box.remove(); button.textContent = "已复制"; }
      setTimeout(() => { button.textContent = "复制"; }, 1500);
    }
  });
  document.addEventListener("keydown", event => {
    if (event.key === "/" && !/input|textarea/i.test(document.activeElement.tagName)) { event.preventDefault(); search.focus(); }
    if (event.key === "Escape") { search.value = ""; filter(); closeMobileMenu(); }
  });
  window.addEventListener("hashchange", navigate); navigate();
})();
