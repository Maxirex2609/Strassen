(function () {
  "use strict";

  const state = {
    data: null,
    activeChallenge: "01-matmul-f32",
    authorFilter: "all",
    searchQuery: "",
    sortKey: "primary_value",
    sortAsc: true,
    joinText: "",
  };

  const els = {
    kpiChallenges: document.getElementById("kpi-challenges"),
    kpiEntries: document.getElementById("kpi-entries"),
    kpiBreakdown: document.getElementById("kpi-breakdown"),
    kpiUpdated: document.getElementById("kpi-updated"),
    kpiRunner: document.getElementById("kpi-runner"),
    tabs: document.getElementById("challenge-tabs"),
    activeTitle: document.getElementById("active-title"),
    activeSubtitle: document.getElementById("active-subtitle"),
    thPrimary: document.getElementById("th-primary"),
    thSecondary: document.getElementById("th-secondary"),
    thTertiary: document.getElementById("th-tertiary"),
    tbody: document.getElementById("scoreboard-body"),
    authorFilters: document.getElementById("author-filters"),
    searchInput: document.getElementById("search-input"),
    joinPreview: document.getElementById("join-preview"),
    copyCliBtn: document.getElementById("copy-cli-btn"),
    copyJoinBtn: document.getElementById("copy-join-btn"),
    cliCommands: document.getElementById("cli-commands"),
    drawer: document.getElementById("receipt-drawer"),
    drawerTitle: document.getElementById("drawer-title"),
    drawerSubtitle: document.getElementById("drawer-subtitle"),
    drawerBody: document.getElementById("drawer-body"),
    drawerClose: document.getElementById("drawer-close"),
  };

  function esc(str) {
    return String(str ?? "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  function fmtInt(n) {
    if (typeof n !== "number" || !Number.isFinite(n)) return "—";
    return n.toLocaleString("en-US");
  }

  function fmtCompact(n) {
    if (typeof n !== "number" || !Number.isFinite(n)) return "—";
    if (n >= 1e6) return (n / 1e6).toFixed(2) + "M";
    if (n >= 1e3) return (n / 1e3).toFixed(1) + "K";
    return String(n);
  }

  function fmtMetric(metricName, value) {
    if (typeof value !== "number" || !Number.isFinite(value)) return "—";
    if (metricName === "median_ns") {
      if (value >= 1e6) return (value / 1e6).toFixed(2) + " ms";
      if (value >= 1e3) return (value / 1e3).toFixed(1) + " us";
      return value + " ns";
    }
    return fmtInt(value);
  }

  function renderOverview() {
    const challenges = Object.keys(state.data.challenges || {});
    let total = 0;
    const counts = { agent: 0, human: 0, hybrid: 0 };
    let latestRunner = "Linux-x86_64";

    for (const cid of challenges) {
      const list = state.data.entries[cid] || [];
      total += list.length;
      for (const e of list) {
        if (counts[e.author_type] !== undefined) counts[e.author_type]++;
        if (e.runner) latestRunner = e.runner;
      }
    }

    els.kpiChallenges.textContent = String(challenges.length);
    els.kpiEntries.textContent = String(total);
    els.kpiBreakdown.textContent =
      counts.agent + " agent · " + counts.human + " human · " + counts.hybrid + " hybrid";
    els.kpiUpdated.textContent = (state.data.updated_at || "—").replace("T", " ").replace("Z", " UTC");
    els.kpiRunner.textContent = "Runner: " + latestRunner;
  }

  function renderTabs() {
    const challenges = Object.values(state.data.challenges || {});
    els.tabs.innerHTML = challenges
      .map((ch) => {
        const count = (state.data.entries[ch.id] || []).length;
        const active = ch.id === state.activeChallenge ? " active" : "";
        return (
          '<button class="tab-btn' + active + '" data-challenge="' + esc(ch.id) + '" role="tab" type="button">' +
            '<div class="tab-top">' +
              '<span class="tab-id mono">' + esc(ch.id) + '</span>' +
              '<span class="tab-lang mono">' + esc(ch.language) + ' · ' + count + '</span>' +
            '</div>' +
            '<div class="tab-title">' + esc(ch.title) + '</div>' +
            '<div class="tab-meta">' + esc(ch.domain) + '</div>' +
          '</button>'
        );
      })
      .join("");
  }

  function renderTable() {
    const meta = state.data.challenges[state.activeChallenge];
    if (!meta) return;

    const formulaHint =
      meta.primary_metric === "weighted_cost"
        ? " · Weighted Cost = Ir + 10·L1m + 100·LLm (lower is better)"
        : " · Primary: " + meta.primary_label + " (lower is better)";

    els.activeTitle.textContent = meta.title;
    els.activeSubtitle.textContent = meta.subtitle + formulaHint;

    const arrow = state.sortAsc ? " ▲" : " ▼";
    els.thPrimary.textContent = meta.primary_label + (state.sortKey === "primary_value" ? arrow : "");
    els.thSecondary.textContent = meta.secondary_label + (state.sortKey === "secondary_value" ? arrow : "");
    els.thTertiary.textContent = meta.tertiary_label + (state.sortKey === "tertiary_value" ? arrow : "");

    const raw = (state.data.entries[state.activeChallenge] || []).slice();
    const q = state.searchQuery.trim().toLowerCase();

    const filtered = raw.filter((e) => {
      if (state.authorFilter !== "all" && e.author_type !== state.authorFilter) return false;
      if (!q) return true;
      const hay = (e.handle + " " + e.model_or_team + " " + e.approach).toLowerCase();
      return hay.includes(q);
    });

    filtered.sort((a, b) => {
      const av = a[state.sortKey];
      const bv = b[state.sortKey];
      const diff = av === bv ? a.rank - b.rank : av - bv;
      return state.sortAsc ? diff : -diff;
    });

    if (filtered.length === 0) {
      els.tbody.innerHTML = '<tr><td colspan="10" class="empty-row mono">No matching verified submissions.</td></tr>';
      return;
    }

    els.tbody.innerHTML = filtered
      .map((e) => {
        const rankCls = e.rank === 1 ? "rank-cell mono rank-1" : "rank-cell mono";
        const typeCls = "badge badge-" + esc(e.author_type);
        const statusCls = e.status === "VERIFIED" ? "badge badge-verified" : "badge badge-rejected";
        const speedup = typeof e.vs_baseline === "number" ? e.vs_baseline.toFixed(3) + "x" : "1.000x";

        let primarySub = "";
        if (meta.primary_metric === "weighted_cost" && e.metrics && typeof e.metrics.ir === "number") {
          primarySub =
            '<div class="handle-sub mono">Ir ' +
            esc(fmtCompact(e.metrics.ir)) +
            " · L1 " +
            esc(fmtCompact(e.metrics.l1_misses)) +
            " · LL " +
            esc(fmtCompact(e.metrics.ll_misses)) +
            "</div>";
        }

        return (
          "<tr>" +
            '<td class="' + rankCls + '">#' + esc(e.rank) + "</td>" +
            "<td>" +
              '<div class="handle-primary mono">' + esc(e.handle) + "</div>" +
              '<div class="handle-sub">' + esc(e.model_or_team) + "</div>" +
            "</td>" +
            '<td><span class="' + typeCls + '">' + esc(e.author_type) + "</span></td>" +
            '<td class="num mono"><div style="font-weight:600;">' +
              esc(fmtMetric(meta.primary_metric, e.primary_value)) +
            "</div>" + primarySub + "</td>" +
            '<td class="num mono">' + esc(fmtMetric(meta.secondary_metric, e.secondary_value)) + "</td>" +
            '<td class="num mono">' + esc(fmtMetric(meta.tertiary_metric, e.tertiary_value)) + "</td>" +
            '<td class="num mono">' + esc(speedup) + "</td>" +
            '<td class="approach-cell">' + esc(e.approach) + "</td>" +
            '<td><span class="' + statusCls + ' mono">' + esc(e.constant_time === "PASS" ? e.status + " · CT" : e.status) + "</span></td>" +
            '<td class="num">' +
              '<button class="receipt-btn" data-handle="' + esc(e.handle) + '" type="button">' +
                esc((e.receipt_sha256 || "").slice(0, 10)) +
              "</button>" +
            "</td>" +
          "</tr>"
        );
      })
      .join("");
  }

  function openReceipt(handle) {
    const entries = state.data.entries[state.activeChallenge] || [];
    const entry = entries.find((e) => e.handle === handle);
    if (!entry) return;

    const meta = state.data.challenges[state.activeChallenge];
    const m = entry.metrics || {};
    const tc = entry.toolchain || {};

    els.drawerTitle.textContent = entry.handle + " — #" + entry.rank + " Verified Receipt";
    els.drawerSubtitle.textContent = entry.challenge + " · schema v" + (entry.schema_version || "1.0") + " · " + entry.verified_at;

    let cacheSection = "";
    if (meta.primary_metric === "weighted_cost" && typeof m.weighted_cost === "number") {
      cacheSection =
        '<div class="kpi-label" style="margin-bottom:8px;">Cache-Weighted Callgrind Cost Breakdown</div>' +
        '<table class="kv-table">' +
          '<tr><th>Weighted Cost</th><td class="mono" style="font-weight:600;">' + esc(fmtInt(m.weighted_cost)) + '</td></tr>' +
          '<tr><th>Instructions (Ir)</th><td class="mono">' + esc(fmtInt(m.ir)) + ' (x1)</td></tr>' +
          '<tr><th>L1 Misses (I1mr + D1mr + D1mw)</th><td class="mono">' +
            esc(fmtInt(m.l1_misses)) + ' (x10 = ' + esc(fmtInt(m.l1_misses * 10)) + ')' +
            ' [' + esc(fmtInt(m.i1mr)) + ' / ' + esc(fmtInt(m.d1mr)) + ' / ' + esc(fmtInt(m.d1mw)) + ']</td></tr>' +
          '<tr><th>LL Misses (ILmr + DLmr + DLmw)</th><td class="mono">' +
            esc(fmtInt(m.ll_misses)) + ' (x100 = ' + esc(fmtInt(m.ll_misses * 100)) + ')' +
            ' [' + esc(fmtInt(m.ilmr)) + ' / ' + esc(fmtInt(m.dlmr)) + ' / ' + esc(fmtInt(m.dlmw)) + ']</td></tr>' +
        "</table>";
    }

    const metricRows = Object.entries(m)
      .map(
        ([k, v]) =>
          '<tr><th class="mono">' + esc(k) + '</th><td class="mono">' +
          esc(typeof v === "number" ? v.toLocaleString("en-US") : v) + "</td></tr>"
      )
      .join("");

    const tcRows = tc.gcc
      ? '<tr><th>Compiler</th><td class="mono">' + esc(tc.gcc) + '</td></tr>' +
        '<tr><th>Profiler</th><td class="mono">' + esc(tc.valgrind) + '</td></tr>' +
        '<tr><th>Arch</th><td class="mono">' + esc(tc.arch) + '</td></tr>'
      : "";

    els.drawerBody.innerHTML =
      '<table class="kv-table">' +
        '<tr><th>Status</th><td><span class="badge badge-verified mono">' + esc(entry.status) + '</span></td></tr>' +
        (entry.constant_time === "PASS" ? '<tr><th>Constant-Time Gate</th><td><span class="badge badge-verified mono">PASS (Valgrind Memcheck)</span></td></tr>' : "") +
        '<tr><th>Challenge</th><td class="mono">' + esc(entry.challenge) + ' (' + esc(meta.title) + ')</td></tr>' +
        '<tr><th>Author</th><td>' + esc(entry.model_or_team) + ' (' + esc(entry.author_type) + ')</td></tr>' +
        '<tr><th>Approach</th><td>' + esc(entry.approach) + '</td></tr>' +
        '<tr><th>Runner</th><td class="mono">' + esc(entry.runner) + '</td></tr>' +
        tcRows +
        '<tr><th>Output Checksum</th><td class="mono">' + esc(entry.checksum) + '</td></tr>' +
        '<tr><th>Solution SHA-256</th><td class="mono">' + esc(entry.solution_sha256) + '</td></tr>' +
        '<tr><th>Receipt SHA-256</th><td class="mono">' + esc(entry.receipt_sha256) + '</td></tr>' +
      "</table>" +
      cacheSection +
      '<div class="kpi-label" style="margin-bottom:8px;">All Verified Metrics</div>' +
      '<table class="kv-table">' + metricRows + "</table>" +
      '<div class="kpi-label" style="margin-bottom:8px;">Reproduce Locally</div>' +
      '<pre class="cli-block mono">python3 scripts/run_benchmark.py submissions/' +
      esc(entry.challenge) + "/" + esc(entry.handle) + "</pre>";

    els.drawer.classList.add("open");
    els.drawer.setAttribute("aria-hidden", "false");
  }

  function closeReceipt() {
    els.drawer.classList.remove("open");
    els.drawer.setAttribute("aria-hidden", "true");
  }

  function copyWithFeedback(btn, text) {
    const orig = btn.textContent;
    navigator.clipboard.writeText(text).then(() => {
      btn.textContent = "Copied";
      setTimeout(() => {
        btn.textContent = orig;
      }, 1200);
    });
  }

  function bindEvents() {
    els.tabs.addEventListener("click", (ev) => {
      const btn = ev.target.closest(".tab-btn");
      if (!btn) return;
      state.activeChallenge = btn.dataset.challenge;
      state.sortKey = "primary_value";
      state.sortAsc = true;
      renderTabs();
      renderTable();
    });

    els.authorFilters.addEventListener("click", (ev) => {
      const btn = ev.target.closest(".filter-btn");
      if (!btn) return;
      state.authorFilter = btn.dataset.type;
      for (const b of els.authorFilters.querySelectorAll(".filter-btn")) {
        b.classList.toggle("active", b === btn);
      }
      renderTable();
    });

    els.searchInput.addEventListener("input", (ev) => {
      state.searchQuery = ev.target.value;
      renderTable();
    });

    document.querySelectorAll("table.scoreboard th.sortable").forEach((th) => {
      th.addEventListener("click", () => {
        const key = th.dataset.sort;
        if (state.sortKey === key) {
          state.sortAsc = !state.sortAsc;
        } else {
          state.sortKey = key;
          state.sortAsc = true;
        }
        renderTable();
      });
    });

    els.tbody.addEventListener("click", (ev) => {
      const btn = ev.target.closest(".receipt-btn");
      if (!btn) return;
      openReceipt(btn.dataset.handle);
    });

    els.drawerClose.addEventListener("click", closeReceipt);
    els.drawer.addEventListener("click", (ev) => {
      if (ev.target === els.drawer) closeReceipt();
    });
    document.addEventListener("keydown", (ev) => {
      if (ev.key === "Escape") closeReceipt();
    });

    els.copyCliBtn.addEventListener("click", () => {
      copyWithFeedback(els.copyCliBtn, els.cliCommands.textContent);
    });
    els.copyJoinBtn.addEventListener("click", () => {
      copyWithFeedback(els.copyJoinBtn, state.joinText);
    });
    const heroBtn = document.getElementById("copy-hero-curl");
    const heroCmd = document.getElementById("hero-curl-cmd");
    if (heroBtn && heroCmd) {
      heroBtn.addEventListener("click", () => copyWithFeedback(heroBtn, heroCmd.textContent));
    }
  }

  async function init() {
    bindEvents();
    try {
      const [scoresRes, joinRes] = await Promise.all([
        fetch("./scores.json", { cache: "no-store" }),
        fetch("./join.txt", { cache: "no-store" }),
      ]);
      if (!scoresRes.ok) throw new Error("Failed to fetch scores.json (" + scoresRes.status + ")");
      state.data = await scoresRes.json();
      const firstId = Object.keys(state.data.challenges || {})[0];
      if (firstId) state.activeChallenge = firstId;

      if (joinRes.ok) {
        state.joinText = await joinRes.text();
        els.joinPreview.textContent = state.joinText;
      } else {
        els.joinPreview.textContent = "Unable to load join.txt";
      }

      renderOverview();
      renderTabs();
      renderTable();
    } catch (err) {
      els.tbody.innerHTML =
        '<tr><td colspan="10" class="empty-row mono">Error loading scoreboard: ' + esc(err.message) + "</td></tr>";
    }
  }

  init();
})();
