"use strict";
(() => {
  const byId = id => document.getElementById(id);
  const search = byId("search");
  const systemFilter = byId("system-filter");
  const content = byId("api-content");
  const metadata = JSON.parse(byId("api-catalog").textContent);
  const systems = new Map(metadata.systems.map(system => [system.key, system]));
  const templates = new Map([...document.querySelectorAll("template[data-system-template]")]
    .map(template => [template.dataset.systemTemplate, template]));
  const groups = [...document.querySelectorAll(".nav-system")];
  const fold = text => text.normalize("NFKC").toLocaleLowerCase().replace(/[\s._:#()\-]+/g, "");
  const catalog = metadata.entries.map(entry => ({
    ...entry,
    text: fold(entry.text),
    link: document.querySelector(`[data-nav-api="${entry.id}"]`),
  }));
  const entries = new Map(catalog.map(entry => [entry.id, entry]));
  const specialViews = new Set(["overview", "conventions", "error-index"]);
  let status = "all";
  let view = "api";
  let currentCards = [];
  let mountedSystem = null;
  let pendingNavigation = null;
  let toastTimer;

  function readStorage(key) {
    try { return localStorage.getItem(key); } catch { return null; }
  }

  function writeStorage(key, value) {
    try { localStorage.setItem(key, value); } catch { /* Preferences remain usable without storage. */ }
  }

  const savedSystem = readStorage("ws-api-system");
  let activeSystem = systems.has(savedSystem) ? savedSystem : metadata.systems[0].key;
  const initialSystem = activeSystem;
  let savedExpansion = {};
  try {
    const parsed = JSON.parse(readStorage("ws-api-expanded") || "{}");
    if (parsed && typeof parsed === "object" && !Array.isArray(parsed)) savedExpansion = parsed;
  } catch { /* A corrupt preference falls back to all systems collapsed. */ }
  for (const group of groups) group.open = savedExpansion[group.dataset.system] === true;

  function updateExpansionButton() {
    byId("nav-toggle").textContent = groups.every(group => group.open) ? "全部收起" : "全部展开";
  }

  function saveExpansion() {
    writeStorage("ws-api-expanded", JSON.stringify(Object.fromEntries(groups.map(group => [group.dataset.system, group.open]))));
    updateExpansionButton();
  }

  function mountSystem(key) {
    if (!systems.has(key)) return;
    activeSystem = key;
    if (mountedSystem !== key) {
      // Inactive APIs stay in inert templates, outside the live content DOM.
      content.replaceChildren(templates.get(key).content.cloneNode(true));
      currentCards = [...content.querySelectorAll("[data-api]")];
      mountedSystem = key;
    }
    systemFilter.value = key;
    writeStorage("ws-api-system", key);
  }

  function matches(entry, tokens) {
    return (status === "all" || entry.status === status)
      && tokens.every(token => entry.text.includes(token));
  }

  function applyFilters() {
    const tokens = search.value.trim().split(/\s+/).filter(Boolean).map(fold);
    const filtered = tokens.length > 0 || status !== "all";
    let visible = 0;
    for (const card of currentCards) {
      card.hidden = !matches(entries.get(card.id), tokens);
      if (!card.hidden) visible++;
    }
    for (const category of content.querySelectorAll("[data-category]")) {
      category.hidden = ![...category.querySelectorAll("[data-api]")].some(card => !card.hidden);
    }
    // Other systems must remain reachable when the current system is filtered.
    for (const entry of catalog) {
      entry.link.parentElement.hidden = entry.system === activeSystem && !matches(entry, tokens);
    }
    for (const category of document.querySelectorAll(".nav-category")) {
      category.hidden = ![...category.querySelectorAll("li")].some(li => !li.hidden);
    }
    for (const group of groups) {
      const key = group.dataset.system;
      group.hidden = false;
      group.classList.toggle("is-current", key === activeSystem && view === "api");
      group.querySelector(".nav-count").textContent = key === activeSystem && filtered
        ? `${visible}/${systems.get(key).count}` : String(systems.get(key).count);
    }
    for (const id of specialViews) byId(id).hidden = view !== id;
    content.hidden = view !== "api";
    byId("filters").hidden = view !== "api";
    byId("clear-filters").hidden = !filtered;
    byId("no-results").hidden = view !== "api" || visible > 0;
    const system = systems.get(activeSystem);
    byId("result-count").textContent = filtered
      ? `本系统找到 ${visible} / ${system.count} 个功能` : `本系统 ${system.count} 个功能`;
    document.title = view === "api" ? `${system.title} · WS API 参考手册` : "WS API 参考手册";
    document.querySelectorAll("[data-status-filter]").forEach(button => button.setAttribute("aria-pressed", String(button.dataset.statusFilter === status)));
  }

  function resetFilters() {
    search.value = "";
    status = "all";
    applyFilters();
  }

  function setMenu(open) {
    const mobile = window.innerWidth <= 900;
    open = mobile && open;
    const sidebar = byId("sidebar");
    const returnFocus = !open && mobile && sidebar.contains(document.activeElement);
    document.body.classList.toggle("nav-open", open);
    byId("menu-toggle").setAttribute("aria-expanded", String(open));
    byId("backdrop").hidden = !open;
    sidebar.inert = mobile && !open;
    sidebar.setAttribute("aria-hidden", String(mobile && !open));
    if (returnFocus) byId("menu-toggle").focus({preventScroll: true});
  }

  function revealHash() {
    let id;
    try { id = decodeURIComponent(location.hash.slice(1)); } catch { pendingNavigation = null; return; }
    const keepMenu = pendingNavigation?.id === id && pendingNavigation.keepMenu;
    pendingNavigation = null;
    if (!id) {
      mountSystem(initialSystem);
      view = "api";
      applyFilters();
      document.querySelectorAll("[data-nav-api],.overview-link").forEach(link => link.removeAttribute("aria-current"));
      setMenu(false);
      return;
    }
    if (specialViews.has(id)) {
      view = id;
      applyFilters();
    } else {
      const owner = Object.hasOwn(metadata.anchors, id) ? metadata.anchors[id] : null;
      if (owner) {
        mountSystem(owner);
        view = "api";
        applyFilters();
        const target = byId(id);
        if (target && (target.hidden || target.closest("[hidden]"))) resetFilters();
      } else if (!byId(id)) return;
    }
    document.querySelectorAll("[data-nav-api],.overview-link").forEach(link => link.removeAttribute("aria-current"));
    const link = document.querySelector(`[data-nav-api="${CSS.escape(id)}"]`)
      || document.querySelector(`.overview-link[href="#${CSS.escape(id)}"]`);
    if (link) link.setAttribute("aria-current", "location");
    // Selection never rewrites the user's independent disclosure preferences.
    if (!keepMenu) setMenu(false);
    const target = byId(id);
    if (target) requestAnimationFrame(() => target.scrollIntoView({block: "start"}));
  }

  function navigateTo(id, keepMenu = false) {
    pendingNavigation = {id, keepMenu};
    if (location.hash === "#" + id) revealHash();
    else location.hash = id;
  }

  function announce(message) {
    const toast = byId("toast");
    toast.textContent = message;
    toast.hidden = false;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => { toast.hidden = true; }, 2000);
  }

  async function copyText(text) {
    try {
      if (navigator.clipboard && window.isSecureContext) {
        await navigator.clipboard.writeText(text);
      } else {
        const active = document.activeElement;
        const field = document.createElement("textarea");
        field.value = text;
        field.setAttribute("readonly", "");
        field.style.cssText = "position:fixed;left:-9999px;top:0;opacity:0";
        document.body.append(field);
        field.select();
        const copied = document.execCommand("copy");
        field.remove();
        if (active instanceof HTMLElement) active.focus({preventScroll: true});
        if (!copied) throw new Error("clipboard unavailable");
      }
      announce("已复制");
    } catch {
      announce("当前环境无法写入剪贴板，请选中文本复制");
    }
  }

  function filterFromControl() {
    view = "api";
    applyFilters();
    window.scrollTo({top: 0, behavior: "instant"});
  }
  search.addEventListener("input", filterFromControl);
  systemFilter.addEventListener("change", () => navigateTo("system-" + systemFilter.value));
  document.querySelectorAll("[data-status-filter]").forEach(button => button.addEventListener("click", () => {
    status = button.dataset.statusFilter;
    filterFromControl();
  }));
  byId("clear-filters").addEventListener("click", resetFilters);
  byId("reset-search").addEventListener("click", () => { resetFilters(); search.focus(); });
  byId("menu-toggle").addEventListener("click", () => setMenu(!document.body.classList.contains("nav-open")));
  byId("backdrop").addEventListener("click", () => setMenu(false));
  byId("nav-toggle").addEventListener("click", () => {
    const open = !groups.every(group => group.open);
    groups.forEach(group => { group.open = open; });
    saveExpansion();
  });
  for (const group of groups) {
    group.addEventListener("toggle", saveExpansion);
    group.querySelector("summary").addEventListener("click", event => {
      event.preventDefault();
      group.open = !group.open;
      saveExpansion();
      navigateTo("system-" + group.dataset.system, document.body.classList.contains("nav-open"));
    });
  }
  // Delegation keeps controls working after a system's content is remounted.
  document.addEventListener("click", event => {
    const codeButton = event.target.closest(".copy-code");
    if (codeButton) { copyText(codeButton.closest("figure").querySelector("code").textContent); return; }
    const linkButton = event.target.closest(".copy-link");
    if (linkButton) { copyText(location.href.split("#")[0] + "#" + linkButton.dataset.target); return; }
    const link = event.target.closest("a[href^='#']");
    if (link && !event.metaKey && !event.ctrlKey && !event.altKey && !event.shiftKey && !(event.button > 0)) {
      let id;
      try { id = decodeURIComponent(link.hash.slice(1)); } catch { return; }
      event.preventDefault();
      navigateTo(id);
    }
  });
  document.addEventListener("keydown", event => {
    const typing = event.target instanceof HTMLElement && (event.target.matches("input,textarea,select") || event.target.isContentEditable);
    if ((event.key === "/" && !typing) || ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === "k")) {
      event.preventDefault(); search.focus(); search.select();
    }
    if (event.key === "Escape") { if (document.activeElement === search) resetFilters(); setMenu(false); }
  });
  const themeButton = byId("theme-toggle");
  function setTheme(theme) {
    document.documentElement.dataset.theme = theme;
    themeButton.setAttribute("aria-label", theme === "dark" ? "切换到浅色主题" : "切换到深色主题");
  }
  setTheme(readStorage("ws-api-theme") || "light");
  themeButton.addEventListener("click", () => {
    const theme = document.documentElement.dataset.theme === "dark" ? "light" : "dark";
    setTheme(theme);
    writeStorage("ws-api-theme", theme);
  });
  window.addEventListener("hashchange", revealHash);
  window.addEventListener("resize", () => setMenu(window.innerWidth <= 900 && document.body.classList.contains("nav-open")));
  setMenu(false);
  updateExpansionButton();
  mountSystem(activeSystem);
  applyFilters();
  revealHash();
})();
