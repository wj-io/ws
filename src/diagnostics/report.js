"use strict";
(() => {
  const ns = "http://www.w3.org/2000/svg";
  const array = value => Array.isArray(value) ? value : [];
  const number = value => Number.isFinite(Number(value)) ? Number(value) : 0;
  const node = (tag, attrs, text) => {
    const element = document.createElementNS(ns, tag);
    for (const [key, value] of Object.entries(attrs || {})) element.setAttribute(key, String(value));
    if (text !== undefined) element.textContent = text;
    return element;
  };
  const svg = (parent, height) => {
    const element = node("svg", {viewBox: `0 0 1000 ${height}`, role: "img"});
    element.style.cssText = "width:100%;height:auto;min-width:650px;background:#fff";
    parent.appendChild(element);
    return element;
  };
  const title = (element, text) => element.appendChild(node("title", {}, text));
  const color = key => {
    let hash = 0;
    for (const c of String(key)) hash = ((hash * 31) + c.charCodeAt(0)) >>> 0;
    return `hsl(${hash % 55 + 10} 80% 73%)`;
  };
  const empty = (parent, text) => {
    const p = document.createElement("p"); p.className = "muted"; p.textContent = text; parent.appendChild(p);
  };
  const ranking = (parent, profile) => {
    const frames = array(profile.frames).map((frame, index) => ({...frame, index}));
    if (!frames.length) return empty(parent, "没有可显示的函数观测。");
    const observed = (frame, field) => number(frame[`observed_${field}`] ?? frame[field]);
    frames.sort((a, b) => observed(b, "running_ns") - observed(a, "running_ns"));
    const table = document.createElement("table"), header = document.createElement("tr");
    for (const text of ["函数 / 来源", "调用 / 完整", "观测运行 ms", "self ms", "elapsed ms", "观测 CPU ms"]) {
      const cell = document.createElement("th"); cell.textContent = text; header.appendChild(cell);
    }
    table.appendChild(header);
    for (const frame of frames.slice(0, 50)) {
      const row = document.createElement("tr");
      const values = [`${frame.name || "unknown"} · ${frame.file || "native"}:${frame.line || "?"}`,
        `${number(frame.calls)} / ${number(frame.completed)}`,
        (observed(frame, "running_ns") / 1e6).toFixed(4), (observed(frame, "self_ns") / 1e6).toFixed(4),
        (observed(frame, "elapsed_ns") / 1e6).toFixed(4),
        profile.mode !== "calls" || profile.thread_cpu_available === false || frame.observed_cpu_ns === undefined && frame.cpu_ns === undefined ? "unavailable" : (observed(frame, "cpu_ns") / 1e6).toFixed(4)];
      for (const text of values) { const cell = document.createElement("td"); cell.textContent = text; row.appendChild(cell); }
      table.appendChild(row);
    }
    parent.appendChild(table);
    empty(parent, "观测耗时包含采集窗口内尚未返回的函数；inclusive 行之间会重叠，不能相加当作总 CPU。仅显示前 50 项。");
  };
  const flame = (parent, profile) => {
    const scope = profile.speedscope;
    if (!scope || !array(scope.profiles).length) return empty(parent, "未采集 Lua 指令样本；这不是 CPU 时间火焰图。");
    const frames = array(scope.shared && scope.shared.frames);
    const root = {name: "Lua instruction samples", weight: 0, children: new Map()};
    let depth = 0;
    for (const item of array(scope.profiles).filter(item => item && typeof item === "object")) {
      if (item.type !== "sampled") continue;
      array(item.samples).forEach((stack, index) => {
        const weight = number(array(item.weights)[index]);
        let current = root; current.weight += weight;
        array(stack).slice(0, 128).forEach((frame, level) => {
          if (!current.children.has(frame)) current.children.set(frame, {name: frames[frame]?.name || "unknown", weight: 0, children: new Map()});
          current = current.children.get(frame); current.weight += weight; depth = Math.max(depth, level + 1);
        });
      });
    }
    if (!root.weight) return empty(parent, "没有有效样本。");
    const height = Math.max(70, (depth + 2) * 22), plot = svg(parent, height);
    let rectangles = 0;
    const draw = (frame, x, width, level) => {
      if (++rectangles > 4000 || width < 0.35) return;
      const y = height - (level + 1) * 22;
      const rect = node("rect", {x, y, width, height: 21, fill: color(frame.name), stroke: "white"});
      title(rect, `${frame.name}\n${frame.weight} sample weight · ${(100 * frame.weight / root.weight).toFixed(2)}%`);
      plot.appendChild(rect);
      if (width > 70) plot.appendChild(node("text", {x: x + 3, y: y + 15, "font-size": 11, fill: "#332"}, frame.name.slice(0, Math.floor(width / 7))));
      let offset = x;
      for (const child of frame.children.values()) {
        const w = width * child.weight / frame.weight; draw(child, offset, w, level + 1); offset += w;
      }
    };
    draw(root, 0, 1000, 0);
    if (rectangles >= 4000) empty(parent, "图表限制为 4000 个可见节点；完整数据在 profile artifact 中。");
  };
  const calls = (parent, profile) => {
    const invocations = array(profile.invocations).filter(item => item && item.status === "complete");
    if (!invocations.length) return empty(parent, "未采集完整函数调用；指令采样不能推导逐次耗时。");
    const frames = array(profile.frames), choices = new Map();
    for (const item of invocations) choices.set(item.frame, frames[item.frame]?.name || `frame ${item.frame}`);
    const select = document.createElement("select"), metric = document.createElement("select"), view = document.createElement("select");
    for (const [value, text] of choices) { const option = document.createElement("option"); option.value = value; option.textContent = text; select.appendChild(option); }
    for (const [value, text] of [["duration_ns", "调用 elapsed (ms)"], ["running_ns", "on-worker elapsed (ms)"], ["cpu_ns", "观测 CPU (ms)"]]) {
      if (value === "cpu_ns" && (profile.mode !== "calls" || profile.thread_cpu_available === false)) continue;
      const option = document.createElement("option"); option.value = value; option.textContent = text; metric.appendChild(option);
    }
    for (const [value, text] of [["calls", "逐次调用"], ["mean", "1 秒窗口平均值"], ["p50", "1 秒窗口 P50"], ["p95", "1 秒窗口 P95"], ["p99", "1 秒窗口 P99（至少1000样本）"]]) {
      const option = document.createElement("option"); option.value = value; option.textContent = text; view.appendChild(option);
    }
    const label = document.createElement("p"); label.textContent = "函数："; label.appendChild(select); label.appendChild(metric); label.appendChild(view); parent.appendChild(label);
    const target = document.createElement("div"); target.className = "chart"; parent.appendChild(target);
    const render = () => {
      target.replaceChildren();
      const complete = invocations.filter(item => String(item.frame) === select.value && item[metric.value] !== undefined);
      let values = complete;
      if (view.value !== "calls") {
        const bins = new Map();
        for (const item of complete) {
          const window = Math.floor((number(item.start_ns) + number(item.duration_ns)) / 1e9);
          if (!bins.has(window)) bins.set(window, []);
          bins.get(window).push(number(item[metric.value]));
        }
        values = [];
        for (const [window, observations] of bins) {
          if (view.value === "p99" && observations.length < 1000) continue;
          observations.sort((a, b) => a - b);
          const fraction = {p50: 0.5, p95: 0.95, p99: 0.99}[view.value];
          const value = fraction ? observations[Math.max(0, Math.ceil(observations.length * fraction) - 1)] : observations.reduce((a, b) => a + b, 0) / observations.length;
          values.push({frame: number(select.value), start_ns: (window + 0.5) * 1e9, [metric.value]: value, count: observations.length});
        }
        values.sort((a, b) => a.start_ns - b.start_ns);
      }
      if (!values.length) return empty(target, "所选指标不可用。");
      const stride = Math.max(1, Math.ceil(values.length / 3000)), shown = values.filter((_, i) => i % stride === 0);
      const origin = values.reduce((n, item) => Math.min(n, number(item.start_ns)), Infinity), end = values.reduce((n, item) => Math.max(n, number(item.start_ns)), -Infinity);
      const maximum = values.reduce((n, item) => Math.max(n, number(item[metric.value])), 0) || 1;
      const plot = svg(target, 270);
      plot.appendChild(node("path", {d: "M65 15V230H980", fill: "none", stroke: "#667085"}));
      plot.appendChild(node("text", {x: 70, y: 258, "font-size": 12}, `${view.value === "calls" ? "调用开始时间" : "按完成时间分桶，窗口中心"}：${(origin / 1e6).toFixed(2)} → ${(end / 1e6).toFixed(2)} ms`));
      plot.appendChild(node("text", {x: 5, y: 15, "font-size": 11}, (maximum / 1e6).toFixed(3)));
      let previous;
      for (const item of shown) {
        const x = 65 + 915 * (number(item.start_ns) - origin) / Math.max(1, end - origin);
        const y = 230 - 210 * number(item[metric.value]) / maximum;
        if (view.value !== "calls" && previous && number(item.start_ns) - previous.time <= 1e9) plot.appendChild(node("path", {d: `M${previous.x} ${previous.y}L${x} ${y}`, stroke: "#175cd3", fill: "none"}));
        const point = node("circle", {cx: x, cy: y, r: 2.4, fill: "#175cd3", opacity: 0.65});
        title(point, `${choices.get(item.frame)}\nstart ${(number(item.start_ns) / 1e6).toFixed(3)} ms · ${(number(item[metric.value]) / 1e6).toFixed(6)} ms\n${item.count ? `${item.count} samples` : `coroutine ${item.coroutine ?? "unknown"}`}`);
        plot.appendChild(point);
        previous = {x, y, time: number(item.start_ns)};
      }
      empty(target, `${complete.length} 个已观测完整调用，显示 ${shown.length} 个点；空窗口为无数据，tail_replaced / incomplete 不进入曲线。${profile.status === "PARTIAL" ? "采集不完整，曲线只代表保留片段。" : ""}`);
    };
    select.addEventListener("change", render); metric.addEventListener("change", render); view.addEventListener("change", render); render();
  };
  const timeline = (parent, profile) => {
    const events = array(profile.traceEvents).filter(event => event && event.ph === "X" && number(event.dur) >= 0);
    if (!events.length) return empty(parent, "未采集运行时完整区间。");
    const shown = events.slice(0, 3000), tracks = new Map();
    for (const event of shown) { const key = `${event.pid}:${event.tid}`; if (!tracks.has(key)) tracks.set(key, tracks.size); }
    const origin = Math.min(...shown.map(event => number(event.ts))), end = Math.max(...shown.map(event => number(event.ts) + number(event.dur)));
    const plot = svg(parent, 35 + tracks.size * 27);
    for (const [key, row] of tracks) plot.appendChild(node("text", {x: 0, y: 20 + row * 27, "font-size": 10}, key));
    for (const event of shown) {
      const x = 130 + 865 * (number(event.ts) - origin) / Math.max(1, end - origin), row = tracks.get(`${event.pid}:${event.tid}`);
      const width = Math.max(0.6, 865 * number(event.dur) / Math.max(1, end - origin));
      const rect = node("rect", {x, y: 7 + row * 27, width, height: 20, fill: color(event.cat || event.name)});
      title(rect, `${event.name}\n${(number(event.ts) / 1000).toFixed(3)} ms · duration ${(number(event.dur) / 1000).toFixed(3)} ms\n${event.cat || ""}`);
      plot.appendChild(rect);
    }
    empty(parent, `时间线显示 ${shown.length}/${events.length} 个区间；完整 RPC flow 和轨道请打开 Perfetto 导出。`);
  };
  document.getElementById("search")?.addEventListener("input", function () {
    const query = this.value.toLowerCase();
    document.querySelectorAll("article").forEach(element => { element.hidden = !element.querySelector("summary").textContent.toLowerCase().includes(query); });
  });
  for (const block of document.querySelectorAll("script.profile-data")) {
    let profile;
    try { profile = JSON.parse(block.textContent); } catch { continue; }
    if (!profile || typeof profile !== "object") continue;
    const root = block.parentElement;
    let loaded = false;
    root.addEventListener("toggle", () => {
      if (!root.open || loaded) return; loaded = true;
      ranking(root.querySelector(".ranking"), profile);
      flame(root.querySelector(".flame"), profile);
      calls(root.querySelector(".calls"), profile);
      timeline(root.querySelector(".timeline"), profile);
    });
  }
})();
