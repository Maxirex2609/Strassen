(function () {
  "use strict";

  var REPO_URL = "https://github.com/Maxirex2609/Strassen";

  var SVG_CHEVRON =
    '<svg class="row-chevron" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M6 3.5L10.5 8L6 12.5" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var SVG_SHIELD =
    '<svg class="ico-md" viewBox="0 0 20 20" fill="none" aria-hidden="true">' +
    '<path d="M10 2.5L16 5V9.5C16 13.4 13.45 16.65 10 17.75C6.55 16.65 4 13.4 4 9.5V5L10 2.5Z" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/>' +
    '<path d="M7.5 10.2L9.2 11.9L12.7 8.4" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var CHALLENGE_UI = {
    "01-matmul-f32": {
      pill: "MatMul FP32",
      descHtml: "Dense 256&times;256 single-precision matrix multiplication (C = A &times; B).",
      abi: "void strassen_matmul_f32(size_t n, const float * restrict A, const float * restrict B, float * restrict C)",
    },
    "02-aes-sbox-circuit": {
      pill: "AES S-Box",
      descHtml: "NIST FIPS 197 straight-line Boolean circuit over GF(2<sup>8</sup>) verified across all 256 inputs.",
      abi: "256-vector Boolean SSA DAG",
    },
    "03-pqc-ntt-mlkem": {
      pill: "ML-KEM NTT",
      descHtml: "NIST FIPS 203 ML-KEM forward NTT over Z<sub>3329</sub> across 1,000 back-to-back transforms.",
      abi: "void strassen_mlkem_ntt(int16_t a[256])",
    },
    "04-keccak-f1600": {
      pill: "Keccak-f[1600]",
      descHtml: "NIST FIPS 202 24-round 1600-bit sponge permutation across 1,000 back-to-back states.",
      abi: "void strassen_keccak_f1600(uint64_t state[25])",
    },
  };

  var state = {
    data: null,
    activeChallenge: "01-matmul-f32",
    joinText: "",
  };

  var els = {
    tabs: document.getElementById("challenge-tabs"),
    challengeDesc: document.getElementById("challenge-desc"),
    challengeAbi: document.getElementById("challenge-abi"),
    challengeSpecLink: document.getElementById("challenge-spec-link"),
    thScore: document.getElementById("th-score"),
    tbody: document.getElementById("scoreboard-body"),
    footerMeta: document.getElementById("footer-meta"),
    drawer: document.getElementById("receipt-drawer"),
    drawerTitle: document.getElementById("drawer-title"),
    drawerSubtitle: document.getElementById("drawer-subtitle"),
    drawerBody: document.getElementById("drawer-body"),
    drawerClose: document.getElementById("drawer-close"),
    submitModal: document.getElementById("submit-modal"),
    submitModalClose: document.getElementById("submit-modal-close"),
    joinPreview: document.getElementById("join-preview"),
    copyJoinBtn: document.getElementById("copy-join-btn"),
    copyHeroCurl: document.getElementById("copy-hero-curl"),
    heroCurlCmd: document.getElementById("hero-curl-cmd"),
    copyVerifyCmd: document.getElementById("copy-verify-cmd"),
    modalVerifyCmd: document.getElementById("modal-verify-cmd"),
    heroSubmitBtn: document.getElementById("hero-submit-btn"),
    navSubmit: document.getElementById("nav-submit"),
    navArena: document.getElementById("nav-arena"),
    navBrand: document.getElementById("nav-brand"),
  };

  function esc(str) {
    return String(str === null || str === undefined ? "" : str)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  function fmtInt(n) {
    if (typeof n !== "number" || !isFinite(n)) return "&mdash;";
    return n.toLocaleString("en-US");
  }

  function fmtNs(ns) {
    if (typeof ns !== "number" || !isFinite(ns)) return "&mdash;";
    if (ns >= 1e6) return (ns / 1e6).toFixed(2) + " ms";
    if (ns >= 1e3) return (ns / 1e3).toFixed(1) + " &micro;s";
    return fmtInt(ns) + " ns";
  }

  function shortHash(h) {
    if (!h || h.length <= 20) return esc(h || "-");
    return esc(h.slice(0, 12) + "..." + h.slice(-8));
  }

  function copyWithFeedback(btn, text) {
    var labelEl = btn.querySelector(".btn-label") || btn;
    var orig = labelEl.textContent;
    var done = function () {
      labelEl.textContent = "Copied";
      btn.classList.add("copied");
      setTimeout(function () {
        labelEl.textContent = orig;
        btn.classList.remove("copied");
      }, 1300);
    };

    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(done, done);
      return;
    }

    try {
      var ta = document.createElement("textarea");
      ta.value = text;
      ta.setAttribute("readonly", "");
      ta.style.position = "fixed";
      ta.style.opacity = "0";
      document.body.appendChild(ta);
      ta.select();
      document.execCommand("copy");
      document.body.removeChild(ta);
    } catch (e) {
      // ignore fallback errors
    }
    done();
  }

  function renderTabs() {
    var challenges = Object.values(state.data.challenges || {});
    els.tabs.innerHTML = challenges
      .map(function (ch) {
        var ui = CHALLENGE_UI[ch.id] || {};
        var label = ui.pill || ch.title || ch.id;
        var isActive = ch.id === state.activeChallenge;
        return (
          '<button type="button" role="tab" aria-selected="' +
          (isActive ? "true" : "false") +
          '" class="pill-tab' +
          (isActive ? " active" : "") +
          '" data-challenge="' +
          esc(ch.id) +
          '">' +
          esc(label) +
          "</button>"
        );
      })
      .join("");
  }

  function renderChallengeView() {
    var meta = state.data.challenges[state.activeChallenge];
    if (!meta) return;

    var ui = CHALLENGE_UI[state.activeChallenge] || {};
    if (ui.descHtml) {
      els.challengeDesc.innerHTML = ui.descHtml;
    } else {
      els.challengeDesc.textContent = meta.subtitle || meta.title;
    }
    els.challengeAbi.textContent = ui.abi || meta.language;
    els.challengeSpecLink.href = REPO_URL + "/blob/main/" + (meta.spec_path || "README.md");

    var isWeighted = meta.primary_metric === "weighted_cost";
    els.thScore.textContent = isWeighted ? "Score" : "Gate Count";

    var entries = (state.data.entries[state.activeChallenge] || [])
      .slice()
      .sort(function (a, b) {
        return a.rank - b.rank;
      });

    if (entries.length === 0) {
      els.tbody.innerHTML =
        '<tr><td colspan="5" class="table-empty">No verified submissions yet.</td></tr>';
      return;
    }

    els.tbody.innerHTML = entries
      .map(function (e) {
        var rankCls = e.rank === 1 ? "rank-badge mono rank-1" : "rank-badge mono";
        var unitLabel = isWeighted ? "weighted cost" : "gates";
        var ratio = typeof e.vs_baseline === "number" ? e.vs_baseline : 1.0;
        var isBaseline = ratio <= 1.0001;
        var speedupText = ratio.toFixed(2) + "x";
        var speedupCls = isBaseline ? "speedup-val mono baseline" : "speedup-val mono";
        var statusHtml =
          e.constant_time === "PASS"
            ? '<span class="status-dot" aria-hidden="true"></span>Verified &middot; CT'
            : '<span class="status-dot" aria-hidden="true"></span>Verified';

        return (
          '<tr class="entry-row" tabindex="0" data-handle="' +
          esc(e.handle) +
          '" aria-label="View verified receipt for ' +
          esc(e.handle) +
          '">' +
          '<td><span class="' + rankCls + '">#' + esc(e.rank) + "</span></td>" +
          "<td>" +
            '<div class="contrib-cell">' +
              '<div class="contrib-top">' +
                '<span class="contrib-handle mono">' + esc(e.handle) + "</span>" +
                '<span class="type-pill">' + esc(e.author_type) + "</span>" +
              "</div>" +
              '<span class="contrib-team">' + esc(e.model_or_team) + "</span>" +
            "</div>" +
          "</td>" +
          '<td class="num">' +
            '<span class="score-main mono">' + fmtInt(e.primary_value) + "</span>" +
            '<span class="score-unit">' + esc(unitLabel) + "</span>" +
          "</td>" +
          '<td class="num"><span class="' + speedupCls + '">' + esc(speedupText) + "</span></td>" +
          '<td class="num">' +
            '<div class="status-wrap">' +
              '<span class="status-pill">' + statusHtml + "</span>" +
              SVG_CHEVRON +
            "</div>" +
          "</td>" +
          "</tr>"
        );
      })
      .join("");
  }

  function openReceipt(handle) {
    var entries = state.data.entries[state.activeChallenge] || [];
    var entry = entries.find(function (e) {
      return e.handle === handle;
    });
    if (!entry) return;

    var meta = state.data.challenges[state.activeChallenge];
    var ui = CHALLENGE_UI[state.activeChallenge] || {};
    var m = entry.metrics || {};
    var tc = entry.toolchain || {};
    var ratio = typeof entry.vs_baseline === "number" ? entry.vs_baseline.toFixed(2) + "x" : "1.00x";
    var isWeighted = meta.primary_metric === "weighted_cost";

    els.drawerTitle.textContent = entry.handle;
    els.drawerSubtitle.innerHTML =
      esc(ui.pill || entry.challenge) + " &middot; Rank #" + esc(entry.rank);

    var ctBanner =
      entry.constant_time === "PASS"
        ? '<div class="ct-banner">' +
          SVG_SHIELD +
          "<span>Constant-Time Gate: PASS (Valgrind Memcheck)</span>" +
          "</div>"
        : "";

    var perfRows = "";
    if (isWeighted) {
      perfRows =
        '<tr><th>Weighted Cost</th><td class="mono"><strong>' + fmtInt(m.weighted_cost) + "</strong></td></tr>" +
        '<tr><th>Instructions (Ir)</th><td class="mono">' + fmtInt(m.ir) + "</td></tr>" +
        '<tr><th>L1 Misses (I1 / D1r / D1w)</th><td class="mono">' +
          fmtInt(m.l1_misses) +
          " (" + fmtInt(m.i1mr) + " / " + fmtInt(m.d1mr) + " / " + fmtInt(m.d1mw) + ")" +
        "</td></tr>" +
        '<tr><th>LL Misses (IL / DLr / DLw)</th><td class="mono">' +
          fmtInt(m.ll_misses) +
          " (" + fmtInt(m.ilmr) + " / " + fmtInt(m.dlmr) + " / " + fmtInt(m.dlmw) + ")" +
        "</td></tr>" +
        '<tr><th>Median Latency</th><td class="mono">' + fmtNs(m.median_ns) + "</td></tr>" +
        '<tr><th>Peak RSS</th><td class="mono">' + fmtInt(m.peak_rss_kb) + " KiB</td></tr>";

      if (typeof m.gflops === "number") {
        perfRows += '<tr><th>Throughput</th><td class="mono">' + esc(m.gflops.toFixed(2)) + " GFLOP/s</td></tr>";
      }
      if (typeof m.ns_per_ntt === "number") {
        perfRows += '<tr><th>Per Transform</th><td class="mono">' + esc(m.ns_per_ntt.toFixed(2)) + " ns / NTT</td></tr>";
      }
      if (typeof m.ns_per_perm === "number") {
        perfRows += '<tr><th>Per Permutation</th><td class="mono">' + esc(m.ns_per_perm.toFixed(2)) + " ns / perm</td></tr>";
      }
    } else {
      perfRows = Object.keys(m)
        .map(function (k) {
          var v = m[k];
          return (
            '<tr><th class="mono">' +
            esc(k) +
            '</th><td class="mono">' +
            (typeof v === "number" ? fmtInt(v) : esc(v)) +
            "</td></tr>"
          );
        })
        .join("");
    }

    var provRows =
      '<tr><th>Schema</th><td class="mono">v' + esc(entry.schema_version || "1.2") + "</td></tr>" +
      '<tr><th>Runner</th><td class="mono">' + esc(entry.runner || "Linux-x86_64") + "</td></tr>";

    if (tc.gcc) {
      provRows +=
        '<tr><th>Compiler</th><td class="mono">' + esc(tc.gcc) + "</td></tr>" +
        '<tr><th>Profiler</th><td class="mono">' + esc(tc.valgrind) + "</td></tr>" +
        '<tr><th>Architecture</th><td class="mono">' + esc(tc.arch) + "</td></tr>";
    }

    provRows +=
      '<tr><th>Verified At</th><td class="mono">' + esc(entry.verified_at || "-") + "</td></tr>" +
      '<tr><th>Output Checksum</th><td class="mono">' + esc(entry.checksum || "-") + "</td></tr>" +
      '<tr><th>Solution SHA-256</th><td class="mono">' +
        '<div class="hash-row">' +
          '<span class="hash-short" title="' + esc(entry.solution_sha256 || "") + '">' + shortHash(entry.solution_sha256) + "</span>" +
          '<button type="button" class="mini-copy-btn" data-copy="' + esc(entry.solution_sha256 || "") + '">Copy</button>' +
        "</div>" +
      "</td></tr>" +
      '<tr><th>Receipt SHA-256</th><td class="mono">' +
        '<div class="hash-row">' +
          '<span class="hash-short" title="' + esc(entry.receipt_sha256 || "") + '">' + shortHash(entry.receipt_sha256) + "</span>" +
          '<button type="button" class="mini-copy-btn" data-copy="' + esc(entry.receipt_sha256 || "") + '">Copy</button>' +
        "</div>" +
      "</td></tr>";

    var reproCmd = "python3 scripts/run_benchmark.py submissions/" + entry.challenge + "/" + entry.handle;
    var statusBadgeText = entry.constant_time === "PASS" ? "Verified &middot; CT" : "Verified";
    var repoLinkHtml =
      entry.repo_url && entry.repo_url.trim()
        ? '<div style="margin-top:8px;"><a class="spec-link" style="padding:0;" href="' +
          esc(entry.repo_url.trim()) +
          '" target="_blank" rel="noopener noreferrer">View Source Repository &rarr;</a></div>'
        : "";

    els.drawerBody.innerHTML =
      '<div class="drawer-badges">' +
        '<span class="status-pill"><span class="status-dot" aria-hidden="true"></span>' + statusBadgeText + "</span>" +
        '<span class="type-pill">' + esc(entry.author_type) + " &middot; " + esc(entry.model_or_team) + "</span>" +
      "</div>" +
      '<div class="drawer-summary-grid">' +
        '<div class="summary-tile">' +
          '<div class="summary-tile-label">' + (isWeighted ? "Weighted Cost" : "Gate Count") + "</div>" +
          '<div class="summary-tile-val mono">' + fmtInt(entry.primary_value) + "</div>" +
        "</div>" +
        '<div class="summary-tile">' +
          '<div class="summary-tile-label">Speedup vs Baseline</div>' +
          '<div class="summary-tile-val mono sky">' + esc(ratio) + "</div>" +
        "</div>" +
      "</div>" +
      ctBanner +
      "<div>" +
        '<h3 class="drawer-section-title">Approach</h3>' +
        '<div class="approach-card">' + esc(entry.approach) + repoLinkHtml + "</div>" +
      "</div>" +
      "<div>" +
        '<h3 class="drawer-section-title">Performance Breakdown</h3>' +
        '<div class="kv-card"><table class="kv-table">' + perfRows + "</table></div>" +
      "</div>" +
      "<div>" +
        '<h3 class="drawer-section-title">Cryptographic Provenance</h3>' +
        '<div class="kv-card"><table class="kv-table">' + provRows + "</table></div>" +
      "</div>" +
      "<div>" +
        '<h3 class="drawer-section-title">Reproduce Locally</h3>' +
        '<div class="repro-wrap">' +
          '<code class="repro-code mono">' + esc(reproCmd) + "</code>" +
          '<button type="button" class="mini-copy-btn" data-copy="' + esc(reproCmd) + '">Copy</button>' +
        "</div>" +
      "</div>";

    els.drawer.classList.add("open");
    els.drawer.setAttribute("aria-hidden", "false");
  }

  function closeReceipt() {
    els.drawer.classList.remove("open");
    els.drawer.setAttribute("aria-hidden", "true");
  }

  function openSubmitModal() {
    closeReceipt();
    els.submitModal.classList.add("open");
    els.submitModal.setAttribute("aria-hidden", "false");
    els.navSubmit.classList.add("active");
    els.navArena.classList.remove("active");
  }

  function closeSubmitModal() {
    els.submitModal.classList.remove("open");
    els.submitModal.setAttribute("aria-hidden", "true");
    els.navSubmit.classList.remove("active");
    els.navArena.classList.add("active");
  }

  function bindEvents() {
    els.tabs.addEventListener("click", function (ev) {
      var btn = ev.target.closest(".pill-tab");
      if (!btn) return;
      state.activeChallenge = btn.dataset.challenge;
      renderTabs();
      renderChallengeView();
    });

    els.tbody.addEventListener("click", function (ev) {
      var row = ev.target.closest("tr.entry-row");
      if (!row) return;
      openReceipt(row.dataset.handle);
    });

    els.tbody.addEventListener("keydown", function (ev) {
      if (ev.key !== "Enter" && ev.key !== " ") return;
      var row = ev.target.closest("tr.entry-row");
      if (!row) return;
      ev.preventDefault();
      openReceipt(row.dataset.handle);
    });

    els.drawerBody.addEventListener("click", function (ev) {
      var btn = ev.target.closest(".mini-copy-btn");
      if (!btn) return;
      copyWithFeedback(btn, btn.dataset.copy || "");
    });

    els.drawerClose.addEventListener("click", closeReceipt);
    els.drawer.addEventListener("click", function (ev) {
      if (ev.target === els.drawer) closeReceipt();
    });

    els.navSubmit.addEventListener("click", openSubmitModal);
    els.heroSubmitBtn.addEventListener("click", openSubmitModal);
    els.submitModalClose.addEventListener("click", closeSubmitModal);
    els.submitModal.addEventListener("click", function (ev) {
      if (ev.target === els.submitModal) closeSubmitModal();
    });

    var resetToArena = function () {
      closeReceipt();
      closeSubmitModal();
    };
    els.navArena.addEventListener("click", resetToArena);
    els.navBrand.addEventListener("click", resetToArena);

    els.copyHeroCurl.addEventListener("click", function () {
      copyWithFeedback(els.copyHeroCurl, els.heroCurlCmd.textContent);
    });

    els.copyVerifyCmd.addEventListener("click", function () {
      copyWithFeedback(els.copyVerifyCmd, els.modalVerifyCmd.textContent);
    });

    els.copyJoinBtn.addEventListener("click", function () {
      copyWithFeedback(els.copyJoinBtn, state.joinText);
    });

    document.addEventListener("keydown", function (ev) {
      if (ev.key === "Escape") {
        closeReceipt();
        closeSubmitModal();
      }
    });
  }

  async function init() {
    bindEvents();
    try {
      var responses = await Promise.all([
        fetch("./scores.json", { cache: "no-store" }),
        fetch("./join.txt", { cache: "no-store" }),
      ]);
      var scoresRes = responses[0];
      var joinRes = responses[1];

      if (!scoresRes.ok) {
        throw new Error("HTTP " + scoresRes.status + " loading scores.json");
      }
      state.data = await scoresRes.json();

      var ids = Object.keys(state.data.challenges || {});
      if (ids.length > 0 && ids.indexOf(state.activeChallenge) === -1) {
        state.activeChallenge = ids[0];
      }

      if (joinRes.ok) {
        state.joinText = await joinRes.text();
        els.joinPreview.textContent = state.joinText;
      } else {
        els.joinPreview.textContent = "Unable to load join.txt";
      }

      if (els.footerMeta && state.data.updated_at) {
        els.footerMeta.innerHTML =
          "Schema v" +
          esc(state.data.schema_version || "1.2") +
          " &middot; Updated " +
          esc(state.data.updated_at.slice(0, 10));
      }

      renderTabs();
      renderChallengeView();
    } catch (err) {
      els.tbody.innerHTML =
        '<tr><td colspan="5" class="table-empty">Unable to load scoreboard (' +
        esc(err.message) +
        ").</td></tr>";
    }
  }

  init();
})();
