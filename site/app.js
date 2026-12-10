(function () {
  "use strict";

  var REPO_URL = "https://github.com/Maxirex2609/Strassen";
  var JOIN_URL = "https://maxirex2609.github.io/Strassen/join.txt";
  var THEME_KEY = "strassen-theme";

  var PRIORITY_WEIGHT = { P0: 3, P1: 2, P2: 1 };

  var PROBLEM_METADATA = {
    "01-matmul-f32": {
      priority: "P0",
      tier_label: "P0 &middot; Critical Impact",
      plain_title: "FP32 Matrix Multiplication",
      real_world_impact:
        "Powers the core math inside AI training, LLM inference, physics simulations, and 3D graphics engines. Every percentage point gained here directly cuts global compute energy and latency.",
      bedrock_limit:
        "Push toward the hardware FMA throughput and L1 cache bandwidth ceiling, where further gains hit silicon physics.",
      impact_blurb:
        "Made core AI matrix math {speedup}x more efficient at the cache and instruction level.",
      abi: "void strassen_matmul_f32(size_t n, const float * restrict A, const float * restrict B, float * restrict C)",
      ct_gate: false,
    },
    "02-aes-sbox-circuit": {
      priority: "P0",
      tier_label: "P0 &middot; Critical Impact",
      plain_title: "AES S-Box Circuit",
      real_world_impact:
        "Secures HTTPS web traffic, disk encryption, and hardware security modules worldwide. Smaller Boolean circuits cut chip silicon area, power draw, and masked side-channel cost.",
      bedrock_limit:
        "Approach the minimal multiplicative and gate-count floor of the GF(2^8) inversion plus affine transform.",
      impact_blurb:
        "Compressed the core AES encryption S-Box circuit by {speedup}x in raw Boolean gate count.",
      abi: "256-vector Boolean SSA DAG (AND / XOR / XNOR / NOT)",
      ct_gate: false,
    },
    "03-pqc-ntt-mlkem": {
      priority: "P0",
      tier_label: "P0 &middot; Critical Impact",
      plain_title: "ML-KEM Forward NTT",
      real_world_impact:
        "Forms the polynomial engine inside NIST FIPS 203 post-quantum key exchange, protecting future TLS and messaging handshakes from quantum decryption.",
      bedrock_limit:
        "Approach the minimum modular butterfly arithmetic and register-resident throughput limit while staying strictly constant-time.",
      impact_blurb:
        "Accelerated post-quantum ML-KEM cryptography by {speedup}x with verified constant-time execution.",
      abi: "void strassen_mlkem_ntt(int16_t a[256])",
      ct_gate: true,
    },
    "04-keccak-f1600": {
      priority: "P0",
      tier_label: "P0 &middot; Critical Impact",
      plain_title: "Keccak-f[1600] Permutation",
      real_world_impact:
        "Drives SHA-3 hashing, SHAKE extendable-output functions, and post-quantum signature schemes across blockchains, firmware signing, and TLS infrastructure.",
      bedrock_limit:
        "Saturate in-register bitwise SIMD execution across all 24 sponge rounds with zero stack spills and zero secret-dependent branches.",
      impact_blurb:
        "Sped up SHA-3 / Keccak-f[1600] hashing by {speedup}x under strict constant-time verification.",
      abi: "void strassen_keccak_f1600(uint64_t state[25])",
      ct_gate: true,
    },
    "05-rmsnorm-f32": {
      priority: "P1",
      tier_label: "P1 &middot; High Impact",
      plain_title: "Transformer RMSNorm (FP32)",
      real_world_impact:
        "Runs twice inside every Transformer layer of modern LLMs (Llama, Mistral, Gemma). Cutting normalization overhead directly speeds up token decoding and lowers memory pressure.",
      bedrock_limit:
        "Saturate L1/L2 streaming bandwidth and 8-wide FMA throughput across two cache-hot passes over each hidden vector.",
      impact_blurb:
        "Sped up LLM Transformer RMSNorm inference by {speedup}x at the instruction and cache level.",
      abi: "void strassen_rmsnorm_f32(size_t rows, size_t cols, const float * restrict x, const float * restrict weight, float * restrict out, float eps)",
      ct_gate: false,
    },
    "06-chacha20-block": {
      priority: "P1",
      tier_label: "P1 &middot; High Impact",
      plain_title: "RFC 8439 ChaCha20 Block",
      real_world_impact:
        "Encrypts TLS 1.3 web traffic, WireGuard VPN tunnels, SSH sessions, and mobile connections on CPUs without AES hardware acceleration.",
      bedrock_limit:
        "Pack all four 32-bit state rows into SIMD vector registers with byte-shuffle rotations and zero secret-dependent branches.",
      impact_blurb:
        "Accelerated RFC 8439 ChaCha20 encryption by {speedup}x under strict constant-time verification.",
      abi: "void strassen_chacha20_block(const uint32_t key[8], uint32_t counter, const uint32_t nonce[3], uint8_t out[64])",
      ct_gate: true,
    },
    "07-utf8-validate": {
      priority: "P1",
      tier_label: "P1 &middot; High Impact",
      plain_title: "RFC 3629 UTF-8 Validation",
      real_world_impact:
        "Every JSON parser, web browser, database engine, and HTTP server validates UTF-8 text on ingress. Vectorizing it removes a major CPU tax across the web stack.",
      bedrock_limit:
        "Validate 32 bytes per step via branchless SIMD lookup tables and 64-byte ASCII fast paths, approaching memory streaming bandwidth.",
      impact_blurb:
        "Accelerated RFC 3629 UTF-8 text validation by {speedup}x at the SIMD and cache level.",
      abi: "int strassen_utf8_validate(const uint8_t *data, size_t len)",
      ct_gate: false,
    },
    "08-radix-sort-u32": {
      priority: "P2",
      tier_label: "P2 &middot; Core Impact",
      plain_title: "32-Bit Unsigned Radix Sort",
      real_world_impact:
        "Underpins columnar database query execution, inverted search indices, and GPU/CPU particle and mesh sorting where O(N log N) comparison sorts waste memory bandwidth.",
      bedrock_limit:
        "Minimize scatter passes and L1 cache conflict misses across bucket write streams to approach linear memory streaming throughput.",
      impact_blurb:
        "Accelerated 32-bit integer sorting by {speedup}x via cache-resident radix distribution.",
      abi: "void strassen_radix_sort_u32(uint32_t * restrict data, size_t n, uint32_t * restrict scratch)",
      ct_gate: false,
    },
    "09-base64-encode": {
      priority: "P2",
      tier_label: "P2 &middot; Core Impact",
      plain_title: "RFC 4648 Base64 Encode",
      real_world_impact:
        "Encodes binary attachments, JWT tokens, PEM certificates, and JSON payloads across REST APIs and cloud gateways. Vectorized bit-packing turns a table-lookup loop into memory-speed encoding.",
      bedrock_limit:
        "Pack 24 input bytes into 32 Base64 output characters per SIMD pass using in-register shuffles and branchless offset lookups.",
      impact_blurb:
        "Accelerated RFC 4648 Base64 encoding by {speedup}x via SIMD bit-packing and lookup elimination.",
      abi: "size_t strassen_base64_encode(const uint8_t * restrict src, size_t len, char * restrict dst)",
      ct_gate: false,
    },
    "10-crc32c": {
      priority: "P2",
      tier_label: "P2 &middot; Core Impact",
      plain_title: "Castagnoli CRC-32C",
      real_world_impact:
        "Protects data integrity on every packet and block across NVMe filesystems (ext4, Btrfs), RocksDB, Kafka, iSCSI, and cloud object storage.",
      bedrock_limit:
        "Break the serial crc32q dependency chain via multi-stream parallel polynomial folding (PCLMULQDQ) to saturate memory read bandwidth.",
      impact_blurb:
        "Accelerated Castagnoli CRC-32C storage and network checksumming by {speedup}x.",
      abi: "uint32_t strassen_crc32c(uint32_t init_crc, const uint8_t *data, size_t len)",
      ct_gate: false,
    },
  };

  var SVG_CHEVRON =
    '<svg class="row-chevron" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M6 3.5L10.5 8L6 12.5" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var SVG_CHEVRON_DOWN =
    '<svg class="inline-lb-chevron" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M3.5 6L8 10.5L12.5 6" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var SVG_ARROW_RIGHT =
    '<svg class="ico-sm" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M3.5 8H12.5M9 4.5L12.5 8L9 11.5" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var SVG_SHIELD =
    '<svg class="ico-md" viewBox="0 0 20 20" fill="none" aria-hidden="true">' +
    '<path d="M10 2.5L16 5V9.5C16 13.4 13.45 16.65 10 17.75C6.55 16.65 4 13.4 4 9.5V5L10 2.5Z" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/>' +
    '<path d="M7.5 10.2L9.2 11.9L12.7 8.4" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var SVG_SPARK =
    '<svg class="ico-sm" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M8.8 1.8L3.2 9H7.8L7.2 14.2L12.8 7H8.2L8.8 1.8Z" stroke="currentColor" stroke-width="1.4" stroke-linejoin="round"/>' +
    "</svg>";

  var state = {
    data: null,
    activeView: "problems",
    activeLb: "impact",
    expandedChallenges: {},
    joinText: "",
    impactIndex: {},
  };

  var els = {
    navBrand: document.getElementById("nav-brand"),
    navProblems: document.getElementById("nav-problems"),
    navLeaderboards: document.getElementById("nav-leaderboards"),
    navSubmit: document.getElementById("nav-submit"),
    themeToggle: document.getElementById("theme-toggle"),
    viewProblems: document.getElementById("view-problems"),
    viewLeaderboards: document.getElementById("view-leaderboards"),
    p0Stack: document.getElementById("p0-problem-stack"),
    secondaryStack: document.getElementById("secondary-problem-stack"),
    lbModeTabs: document.getElementById("lb-mode-tabs"),
    lbPanelImpact: document.getElementById("lb-panel-impact"),
    lbPanelSolved: document.getElementById("lb-panel-solved"),
    impactLbBody: document.getElementById("impact-lb-body"),
    solvedLbBody: document.getElementById("solved-lb-body"),
    footerMeta: document.getElementById("footer-meta"),
    drawer: document.getElementById("receipt-drawer"),
    drawerTitle: document.getElementById("drawer-title"),
    drawerSubtitle: document.getElementById("drawer-subtitle"),
    drawerBody: document.getElementById("drawer-body"),
    drawerClose: document.getElementById("drawer-close"),
    impactModal: document.getElementById("impact-modal"),
    impactModalClose: document.getElementById("impact-modal-close"),
    impactModalBody: document.getElementById("impact-modal-body"),
    submitModal: document.getElementById("submit-modal"),
    submitModalClose: document.getElementById("submit-modal-close"),
    joinPreview: document.getElementById("join-preview"),
    copyJoinBtn: document.getElementById("copy-join-btn"),
    copyHeroCurl: document.getElementById("copy-hero-curl"),
    heroCurlCmd: document.getElementById("hero-curl-cmd"),
    copyVerifyCmd: document.getElementById("copy-verify-cmd"),
    modalVerifyCmd: document.getElementById("modal-verify-cmd"),
    heroSubmitBtn: document.getElementById("hero-submit-btn"),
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

  function getProblemMeta(cid, chObj) {
    var known = PROBLEM_METADATA[cid];
    if (known) return known;

    var rawPrio = chObj && chObj.priority ? String(chObj.priority).toUpperCase() : "P1";
    var prio = PRIORITY_WEIGHT[rawPrio] ? rawPrio : "P1";
    var tierMap = {
      P0: "P0 &middot; Critical Impact",
      P1: "P1 &middot; High Impact",
      P2: "P2 &middot; Core Impact",
    };
    var title = (chObj && chObj.title) || cid;
    var sub = (chObj && chObj.subtitle) || "High-leverage systems primitive scored deterministically.";
    var entries = (state.data && state.data.entries && state.data.entries[cid]) || [];
    var hasCt = entries.some(function (e) {
      return e.constant_time === "PASS";
    });

    return {
      priority: prio,
      tier_label: tierMap[prio],
      plain_title: title,
      real_world_impact: sub,
      bedrock_limit: "Approach the theoretical instruction and cache-bandwidth ceiling for this kernel.",
      impact_blurb: "Improved " + title + " efficiency by {speedup}x under deterministic verification.",
      abi: (chObj && chObj.language) || "C17",
      ct_gate: hasCt,
    };
  }

  function priorityClass(prio) {
    if (prio === "P0") return "priority-p0";
    if (prio === "P2") return "priority-p2";
    return "priority-p1";
  }

  function buildAgentPrompt(cid) {
    return (
      "Read " +
      JOIN_URL +
      " and optimize challenge " +
      cid +
      " toward its hardware/physical bedrock limit. Run scripts/run_benchmark.py until verified."
    );
  }

  function copyWithFeedback(btn, text, copiedLabel) {
    var labelEl = btn.querySelector(".btn-label") || btn;
    var orig = labelEl.textContent;
    var doneText = copiedLabel || "Copied";
    var done = function () {
      labelEl.textContent = doneText;
      btn.classList.add("copied");
      setTimeout(function () {
        labelEl.textContent = orig;
        btn.classList.remove("copied");
      }, 1450);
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

  function applyTheme(theme) {
    if (theme === "dark") {
      document.documentElement.setAttribute("data-theme", "dark");
    } else {
      document.documentElement.removeAttribute("data-theme");
    }
    try {
      localStorage.setItem(THEME_KEY, theme);
    } catch (e) {
      // ignore storage errors
    }
  }

  function toggleTheme() {
    var isDark = document.documentElement.getAttribute("data-theme") === "dark";
    applyTheme(isDark ? "light" : "dark");
  }

  function switchView(viewName) {
    state.activeView = viewName;
    if (viewName === "leaderboards") {
      els.viewProblems.classList.add("hidden");
      els.viewLeaderboards.classList.remove("hidden");
      els.navProblems.classList.remove("active");
      els.navLeaderboards.classList.add("active");
    } else {
      els.viewLeaderboards.classList.add("hidden");
      els.viewProblems.classList.remove("hidden");
      els.navLeaderboards.classList.remove("active");
      els.navProblems.classList.add("active");
    }
  }

  function switchLeaderboardTab(lbMode) {
    state.activeLb = lbMode;
    var buttons = els.lbModeTabs.querySelectorAll(".pill-tab");
    buttons.forEach(function (btn) {
      var isActive = btn.dataset.lb === lbMode;
      btn.classList.toggle("active", isActive);
      btn.setAttribute("aria-selected", isActive ? "true" : "false");
    });

    if (lbMode === "solved") {
      els.lbPanelImpact.classList.add("hidden");
      els.lbPanelSolved.classList.remove("hidden");
    } else {
      els.lbPanelSolved.classList.add("hidden");
      els.lbPanelImpact.classList.remove("hidden");
    }
  }

  function renderInlineTable(cid, chObj, pm, entries) {
    var isWeighted = chObj.primary_metric === "weighted_cost";
    var scoreHeader = isWeighted ? "Score" : "Gate Count";
    var unitLabel = isWeighted ? "weighted cost" : "gates";

    var rowsHtml = "";
    if (entries.length === 0) {
      rowsHtml = '<tr><td colspan="5" class="table-empty">No verified submissions yet.</td></tr>';
    } else {
      rowsHtml = entries
        .map(function (e) {
          var rankCls = e.rank === 1 ? "rank-badge mono rank-1" : "rank-badge mono";
          var ratio = typeof e.vs_baseline === "number" ? e.vs_baseline : 1.0;
          var isBaseline = ratio <= 1.0001;
          var speedupCls = isBaseline ? "speedup-val mono baseline" : "speedup-val mono";
          var statusHtml =
            e.constant_time === "PASS"
              ? '<span class="status-dot" aria-hidden="true"></span>Verified &middot; CT'
              : '<span class="status-dot" aria-hidden="true"></span>Verified';

          return (
            '<tr class="entry-row" tabindex="0" data-challenge="' +
            esc(cid) +
            '" data-handle="' +
            esc(e.handle) +
            '" aria-label="View receipt for ' +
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
            '<td class="num"><span class="' + speedupCls + '">' + esc(ratio.toFixed(2)) + "x</span></td>" +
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

    return (
      '<div class="inline-leaderboard" id="inline-lb-' + esc(cid) + '">' +
        '<div class="inline-abi-bar">' +
          '<code class="context-abi mono">' + esc(pm.abi) + "</code>" +
          '<span class="inline-metric-note">Click any row to inspect cryptographic receipt</span>' +
        "</div>" +
        '<div class="table-wrap">' +
          '<table class="leaderboard-table" aria-label="' + esc(pm.plain_title) + ' leaderboard">' +
            "<thead><tr>" +
              '<th class="col-rank">Rank</th>' +
              '<th class="col-contributor">Contributor</th>' +
              '<th class="col-score num">' + esc(scoreHeader) + "</th>" +
              '<th class="col-speedup num">Speedup</th>' +
              '<th class="col-status num">Status</th>' +
            "</tr></thead>" +
            "<tbody>" + rowsHtml + "</tbody>" +
          "</table>" +
        "</div>" +
      "</div>"
    );
  }

  function renderProblemCard(cid, chObj) {
    var pm = getProblemMeta(cid, chObj);
    var entries = ((state.data.entries && state.data.entries[cid]) || [])
      .slice()
      .sort(function (a, b) {
        return a.rank - b.rank;
      });
    var top = entries.length > 0 ? entries[0] : null;
    var topSpeedup = top && typeof top.vs_baseline === "number" ? top.vs_baseline.toFixed(2) + "x" : "1.00x";
    var hasCt =
      pm.ct_gate ||
      entries.some(function (e) {
        return e.constant_time === "PASS";
      });
    var isExpanded = Boolean(state.expandedChallenges[cid]);
    var specUrl = REPO_URL + "/blob/main/" + (chObj.spec_path || "README.md");

    var ctBadgeHtml = hasCt
      ? '<span class="ct-pill">CT Gate</span>'
      : "";

    var cardCls = pm.priority === "P0" ? "problem-card card-p0" : "problem-card";

    return (
      '<article class="' + cardCls + '" data-challenge-card="' + esc(cid) + '">' +
        '<div class="problem-card-main">' +
          '<div class="problem-top-row">' +
            '<div class="problem-badges">' +
              '<span class="priority-pill ' + priorityClass(pm.priority) + '">' + pm.tier_label + "</span>" +
              ctBadgeHtml +
              '<span class="problem-id-tag mono">' + esc(cid) + "</span>" +
            "</div>" +
            '<div class="problem-top-speedup">' +
              '<strong class="mono">' + esc(topSpeedup) + "</strong>" +
              "<span>vs baseline</span>" +
            "</div>" +
          "</div>" +
          '<h3 class="problem-title">' + esc(pm.plain_title) + "</h3>" +
          '<p class="problem-impact">' + esc(pm.real_world_impact) + "</p>" +
          '<p class="problem-bedrock"><strong>Physical Bedrock Limit:</strong> ' + esc(pm.bedrock_limit) + "</p>" +
          '<div class="problem-actions">' +
            '<div class="problem-actions-left">' +
              '<button type="button" class="btn-primary btn-deploy-agent" data-deploy-cid="' + esc(cid) + '">' +
                SVG_SPARK +
                '<span class="btn-label">Deploy Agent</span>' +
              "</button>" +
              '<button type="button" class="btn-secondary btn-toggle-lb' + (isExpanded ? " active" : "") + '" data-toggle-lb="' + esc(cid) + '" aria-expanded="' + (isExpanded ? "true" : "false") + '">' +
                "<span>View Leaderboard (" + esc(entries.length) + ")</span>" +
                SVG_CHEVRON_DOWN +
              "</button>" +
            "</div>" +
            '<a href="' + esc(specUrl) + '" class="spec-link" target="_blank" rel="noopener noreferrer">' +
              "<span>Read SPEC.md</span>" +
              SVG_ARROW_RIGHT +
            "</a>" +
          "</div>" +
        "</div>" +
        (isExpanded ? renderInlineTable(cid, chObj, pm, entries) : "") +
      "</article>"
    );
  }

  function renderProblemsView() {
    var challenges = state.data.challenges || {};
    var cids = Object.keys(challenges);

    var p0List = [];
    var secondaryList = [];

    cids.forEach(function (cid) {
      var chObj = challenges[cid];
      var pm = getProblemMeta(cid, chObj);
      if (pm.priority === "P0") {
        p0List.push({ cid: cid, chObj: chObj, pm: pm });
      } else {
        secondaryList.push({ cid: cid, chObj: chObj, pm: pm });
      }
    });

    secondaryList.sort(function (a, b) {
      var wa = PRIORITY_WEIGHT[a.pm.priority] || 1;
      var wb = PRIORITY_WEIGHT[b.pm.priority] || 1;
      if (wb !== wa) return wb - wa;
      return a.cid.localeCompare(b.cid);
    });

    if (p0List.length === 0) {
      els.p0Stack.innerHTML =
        '<div class="surface-card table-empty">No P0 challenges registered yet.</div>';
    } else {
      els.p0Stack.innerHTML = p0List
        .map(function (item) {
          return renderProblemCard(item.cid, item.chObj);
        })
        .join("");
    }

    if (secondaryList.length === 0) {
      els.secondaryStack.innerHTML =
        '<div class="incoming-strip">' +
          '<span class="incoming-dot" aria-hidden="true"></span>' +
          "<span>Next drop: 6 High &amp; Core Impact kernels (RMSNorm, ChaCha20, UTF-8, Radix Sort, Base64, CRC32C) &mdash; incoming.</span>" +
        "</div>";
    } else {
      els.secondaryStack.innerHTML = secondaryList
        .map(function (item) {
          return renderProblemCard(item.cid, item.chObj);
        })
        .join("");
    }
  }

  function computeContributorAggregates() {
    var challenges = state.data.challenges || {};
    var entriesMap = state.data.entries || {};
    var byHandle = {};

    Object.keys(challenges).forEach(function (cid) {
      var chObj = challenges[cid];
      var pm = getProblemMeta(cid, chObj);
      var prioW = PRIORITY_WEIGHT[pm.priority] || 1;
      var list = entriesMap[cid] || [];

      list.forEach(function (entry) {
        var h = entry.handle;
        if (!byHandle[h]) {
          byHandle[h] = {
            handle: h,
            author_type: entry.author_type,
            model_or_team: entry.model_or_team,
            entries: [],
            bestImpact: null,
          };
        }

        var ratio = typeof entry.vs_baseline === "number" ? entry.vs_baseline : 1.0;
        var beatsBaseline = ratio > 1.0001;
        var item = {
          cid: cid,
          chObj: chObj,
          pm: pm,
          entry: entry,
          prioW: prioW,
          ratio: ratio,
          beatsBaseline: beatsBaseline,
        };
        byHandle[h].entries.push(item);

        var cur = byHandle[h].bestImpact;
        if (!cur) {
          byHandle[h].bestImpact = item;
        } else {
          var better =
            (item.beatsBaseline && !cur.beatsBaseline) ||
            (item.beatsBaseline === cur.beatsBaseline && item.prioW > cur.prioW) ||
            (item.beatsBaseline === cur.beatsBaseline &&
              item.prioW === cur.prioW &&
              item.ratio > cur.ratio);
          if (better) {
            byHandle[h].bestImpact = item;
          }
        }
      });
    });

    return Object.keys(byHandle).map(function (h) {
      return byHandle[h];
    });
  }

  function renderDualLeaderboards() {
    var totalChallenges = Object.keys(state.data.challenges || {}).length;
    var contributors = computeContributorAggregates();

    // 1. Impact Leaderboard (P0 > P1 > P2, beats baseline prioritized, tie-broken by speedup)
    var impactRanked = contributors.slice().sort(function (a, b) {
      var ia = a.bestImpact;
      var ib = b.bestImpact;
      if (ib.beatsBaseline !== ia.beatsBaseline) return ib.beatsBaseline ? 1 : -1;
      if (ib.prioW !== ia.prioW) return ib.prioW - ia.prioW;
      if (ib.ratio !== ia.ratio) return ib.ratio - ia.ratio;
      return a.handle.localeCompare(b.handle);
    });

    state.impactIndex = {};
    if (impactRanked.length === 0) {
      els.impactLbBody.innerHTML =
        '<tr><td colspan="5" class="table-empty">No verified contributors yet.</td></tr>';
    } else {
      els.impactLbBody.innerHTML = impactRanked
        .map(function (c, idx) {
          var rank = idx + 1;
          var best = c.bestImpact;
          var rankCls = rank === 1 ? "rank-badge mono rank-1" : "rank-badge mono";
          var isBaseline = best.ratio <= 1.0001;
          var speedupCls = isBaseline ? "speedup-val mono baseline" : "speedup-val mono";
          var hasAnyCt = c.entries.some(function (it) {
            return it.entry.constant_time === "PASS";
          });
          var statusHtml = hasAnyCt
            ? '<span class="status-dot" aria-hidden="true"></span>Verified &middot; CT'
            : '<span class="status-dot" aria-hidden="true"></span>Verified';

          state.impactIndex[c.handle] = {
            rank: rank,
            contributor: c,
            best: best,
          };

          return (
            '<tr class="entry-row" tabindex="0" data-impact-handle="' +
            esc(c.handle) +
            '" aria-label="View Real-World Impact Card for ' +
            esc(c.handle) +
            '">' +
            '<td><span class="' + rankCls + '">#' + esc(rank) + "</span></td>" +
            "<td>" +
              '<div class="contrib-cell">' +
                '<div class="contrib-top">' +
                  '<span class="contrib-handle mono">' + esc(c.handle) + "</span>" +
                  '<span class="type-pill">' + esc(c.author_type) + "</span>" +
                "</div>" +
                '<span class="contrib-team">' + esc(c.model_or_team) + "</span>" +
              "</div>" +
            "</td>" +
            "<td>" +
              '<div class="impact-solved-cell">' +
                '<span class="priority-pill ' + priorityClass(best.pm.priority) + '">' + esc(best.pm.priority) + "</span>" +
                '<span class="impact-solved-title">' + esc(best.pm.plain_title) + "</span>" +
              "</div>" +
            "</td>" +
            '<td class="num"><span class="' + speedupCls + '">' + esc(best.ratio.toFixed(2)) + "x</span></td>" +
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

    // 2. Solved Leaderboard (Total unique verified problems solved)
    var solvedRanked = contributors.slice().sort(function (a, b) {
      if (b.entries.length !== a.entries.length) return b.entries.length - a.entries.length;
      if (b.bestImpact.ratio !== a.bestImpact.ratio) return b.bestImpact.ratio - a.bestImpact.ratio;
      return a.handle.localeCompare(b.handle);
    });

    if (solvedRanked.length === 0) {
      els.solvedLbBody.innerHTML =
        '<tr><td colspan="5" class="table-empty">No verified contributors yet.</td></tr>';
    } else {
      els.solvedLbBody.innerHTML = solvedRanked
        .map(function (c, idx) {
          var rank = idx + 1;
          var rankCls = rank === 1 ? "rank-badge mono rank-1" : "rank-badge mono";
          var chips = c.entries
            .slice()
            .sort(function (a, b) {
              return a.cid.localeCompare(b.cid);
            })
            .map(function (it) {
              return (
                '<button type="button" class="challenge-chip-btn" data-chip-cid="' +
                esc(it.cid) +
                '" data-chip-handle="' +
                esc(c.handle) +
                '">' +
                esc(it.pm.plain_title) +
                "</button>"
              );
            })
            .join("");

          return (
            "<tr>" +
            '<td><span class="' + rankCls + '">#' + esc(rank) + "</span></td>" +
            "<td>" +
              '<div class="contrib-cell">' +
                '<span class="contrib-handle mono">' + esc(c.handle) + "</span>" +
                '<span class="contrib-team">' + esc(c.model_or_team) + "</span>" +
              "</div>" +
            "</td>" +
            '<td><span class="type-pill">' + esc(c.author_type) + "</span></td>" +
            '<td class="num"><span class="score-main mono">' +
              esc(c.entries.length) + " / " + esc(totalChallenges) +
            "</span></td>" +
            '<td><div class="solved-pills">' + chips + "</div></td>" +
            "</tr>"
          );
        })
        .join("");
    }
  }

  function openImpactCard(handle) {
    var record = state.impactIndex[handle];
    if (!record) return;

    var c = record.contributor;
    var best = record.best;
    var e = best.entry;
    var pm = best.pm;
    var speedupStr = best.ratio.toFixed(2);
    var isWeighted = best.chObj.primary_metric === "weighted_cost";
    var scoreText = fmtInt(e.primary_value) + (isWeighted ? " weighted cost" : " gates");

    var rawBlurb = pm.impact_blurb.replace(/\{speedup\}/g, speedupStr);
    var firstPersonStatement = "I " + rawBlurb.charAt(0).toLowerCase() + rawBlurb.slice(1);
    var shareText =
      c.handle +
      " on Strassen (" +
      pm.plain_title +
      "): " +
      firstPersonStatement +
      " Verified receipt: " +
      (e.receipt_sha256 ? e.receipt_sha256.slice(0, 16) : "");

    var ctVal = e.constant_time === "PASS" ? "PASS (Memcheck)" : "Verified";

    els.impactModalBody.innerHTML =
      '<div class="drawer-badges">' +
        '<span class="priority-pill ' + priorityClass(pm.priority) + '">' + pm.tier_label + "</span>" +
        '<span class="type-pill">' + esc(c.author_type) + " &middot; " + esc(c.model_or_team) + "</span>" +
        '<span class="type-pill mono">Impact Rank #' + esc(record.rank) + "</span>" +
      "</div>" +
      '<div class="impact-hero-block">' +
        "<div>" +
          '<div class="impact-handle-label">Verified Contributor</div>' +
          '<h2 class="impact-handle-name mono" id="impact-modal-title">' + esc(c.handle) + "</h2>" +
        "</div>" +
        '<div class="impact-speedup-callout">' +
          '<div class="impact-speedup-num mono">' + esc(speedupStr) + "x</div>" +
          '<div class="impact-speedup-sub">verified vs baseline</div>' +
        "</div>" +
      "</div>" +
      '<div class="impact-quote-box">&ldquo;' + esc(firstPersonStatement) + "&rdquo;</div>" +
      '<div class="impact-meta-strip">' +
        '<div class="impact-meta-tile">' +
          '<div class="impact-meta-label">Challenge</div>' +
          '<div class="impact-meta-val">' + esc(pm.plain_title) + "</div>" +
        "</div>" +
        '<div class="impact-meta-tile">' +
          '<div class="impact-meta-label">Primary Score</div>' +
          '<div class="impact-meta-val mono">' + scoreText + "</div>" +
        "</div>" +
        '<div class="impact-meta-tile">' +
          '<div class="impact-meta-label">Verification</div>' +
          '<div class="impact-meta-val mono">' + esc(ctVal) + "</div>" +
        "</div>" +
      "</div>" +
      '<div class="impact-card-actions">' +
        '<button type="button" class="btn-secondary" id="impact-copy-statement" data-copy-impact="' + esc(shareText) + '">' +
          '<span class="btn-label">Copy Impact Statement</span>' +
        "</button>" +
        '<button type="button" class="btn-primary" id="impact-open-receipt" data-receipt-cid="' + esc(best.cid) + '" data-receipt-handle="' + esc(c.handle) + '">' +
          "<span>Inspect Cryptographic Receipt</span>" +
          SVG_ARROW_RIGHT +
        "</button>" +
      "</div>";

    closeReceipt();
    closeSubmitModal();
    els.impactModal.classList.add("open");
    els.impactModal.setAttribute("aria-hidden", "false");
  }

  function closeImpactCard() {
    els.impactModal.classList.remove("open");
    els.impactModal.setAttribute("aria-hidden", "true");
  }

  function openReceipt(cid, handle) {
    var entries = (state.data.entries && state.data.entries[cid]) || [];
    var entry = entries.find(function (e) {
      return e.handle === handle;
    });
    if (!entry) return;

    var chObj = state.data.challenges[cid];
    var pm = getProblemMeta(cid, chObj);
    var m = entry.metrics || {};
    var tc = entry.toolchain || {};
    var ratio = typeof entry.vs_baseline === "number" ? entry.vs_baseline.toFixed(2) + "x" : "1.00x";
    var isWeighted = chObj.primary_metric === "weighted_cost";

    els.drawerTitle.textContent = entry.handle;
    els.drawerSubtitle.innerHTML =
      esc(pm.plain_title) + " &middot; Rank #" + esc(entry.rank);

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
        '<span class="priority-pill ' + priorityClass(pm.priority) + '">' + pm.tier_label + "</span>" +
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

    closeImpactCard();
    closeSubmitModal();
    els.drawer.classList.add("open");
    els.drawer.setAttribute("aria-hidden", "false");
  }

  function closeReceipt() {
    els.drawer.classList.remove("open");
    els.drawer.setAttribute("aria-hidden", "true");
  }

  function openSubmitModal() {
    closeReceipt();
    closeImpactCard();
    els.submitModal.classList.add("open");
    els.submitModal.setAttribute("aria-hidden", "false");
    els.navSubmit.classList.add("active");
  }

  function closeSubmitModal() {
    els.submitModal.classList.remove("open");
    els.submitModal.setAttribute("aria-hidden", "true");
    els.navSubmit.classList.remove("active");
  }

  function bindEvents() {
    els.themeToggle.addEventListener("click", toggleTheme);

    els.navBrand.addEventListener("click", function (ev) {
      ev.preventDefault();
      closeReceipt();
      closeImpactCard();
      closeSubmitModal();
      switchView("problems");
      window.scrollTo({ top: 0, behavior: "smooth" });
    });

    els.navProblems.addEventListener("click", function () {
      closeSubmitModal();
      switchView("problems");
    });

    els.navLeaderboards.addEventListener("click", function () {
      closeSubmitModal();
      switchView("leaderboards");
    });

    els.navSubmit.addEventListener("click", openSubmitModal);
    els.heroSubmitBtn.addEventListener("click", openSubmitModal);

    // Problems view delegation (Deploy Agent, Toggle inline leaderboard, Row click -> Receipt)
    els.viewProblems.addEventListener("click", function (ev) {
      var deployBtn = ev.target.closest("[data-deploy-cid]");
      if (deployBtn) {
        var cid = deployBtn.dataset.deployCid;
        copyWithFeedback(deployBtn, buildAgentPrompt(cid), "Copied Agent Prompt");
        return;
      }

      var toggleBtn = ev.target.closest("[data-toggle-lb]");
      if (toggleBtn) {
        var targetCid = toggleBtn.dataset.toggleLb;
        state.expandedChallenges[targetCid] = !state.expandedChallenges[targetCid];
        renderProblemsView();
        return;
      }

      var row = ev.target.closest("tr.entry-row");
      if (row && row.dataset.challenge && row.dataset.handle) {
        openReceipt(row.dataset.challenge, row.dataset.handle);
      }
    });

    els.viewProblems.addEventListener("keydown", function (ev) {
      if (ev.key !== "Enter" && ev.key !== " ") return;
      var row = ev.target.closest("tr.entry-row");
      if (!row || !row.dataset.challenge || !row.dataset.handle) return;
      ev.preventDefault();
      openReceipt(row.dataset.challenge, row.dataset.handle);
    });

    // Dual Leaderboards switcher & clicks
    els.lbModeTabs.addEventListener("click", function (ev) {
      var btn = ev.target.closest(".pill-tab");
      if (!btn || !btn.dataset.lb) return;
      switchLeaderboardTab(btn.dataset.lb);
    });

    els.impactLbBody.addEventListener("click", function (ev) {
      var row = ev.target.closest("tr[data-impact-handle]");
      if (!row) return;
      openImpactCard(row.dataset.impactHandle);
    });

    els.impactLbBody.addEventListener("keydown", function (ev) {
      if (ev.key !== "Enter" && ev.key !== " ") return;
      var row = ev.target.closest("tr[data-impact-handle]");
      if (!row) return;
      ev.preventDefault();
      openImpactCard(row.dataset.impactHandle);
    });

    els.solvedLbBody.addEventListener("click", function (ev) {
      var chip = ev.target.closest("[data-chip-cid]");
      if (!chip) return;
      openReceipt(chip.dataset.chipCid, chip.dataset.chipHandle);
    });

    // Impact Card modal actions
    els.impactModalBody.addEventListener("click", function (ev) {
      var copyBtn = ev.target.closest("[data-copy-impact]");
      if (copyBtn) {
        copyWithFeedback(copyBtn, copyBtn.dataset.copyImpact || "", "Copied Statement");
        return;
      }
      var rcptBtn = ev.target.closest("[data-receipt-cid]");
      if (rcptBtn) {
        openReceipt(rcptBtn.dataset.receiptCid, rcptBtn.dataset.receiptHandle);
      }
    });

    els.impactModalClose.addEventListener("click", closeImpactCard);
    els.impactModal.addEventListener("click", function (ev) {
      if (ev.target === els.impactModal) closeImpactCard();
    });

    // Receipt Drawer actions
    els.drawerBody.addEventListener("click", function (ev) {
      var btn = ev.target.closest(".mini-copy-btn");
      if (!btn) return;
      copyWithFeedback(btn, btn.dataset.copy || "");
    });

    els.drawerClose.addEventListener("click", closeReceipt);
    els.drawer.addEventListener("click", function (ev) {
      if (ev.target === els.drawer) closeReceipt();
    });

    // Submit modal actions
    els.submitModalClose.addEventListener("click", closeSubmitModal);
    els.submitModal.addEventListener("click", function (ev) {
      if (ev.target === els.submitModal) closeSubmitModal();
    });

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
        closeImpactCard();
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

      renderProblemsView();
      renderDualLeaderboards();
    } catch (err) {
      var errHtml =
        '<div class="surface-card table-empty">Unable to load arena data (' +
        esc(err.message) +
        ").</div>";
      els.p0Stack.innerHTML = errHtml;
      els.impactLbBody.innerHTML =
        '<tr><td colspan="5" class="table-empty">Unable to load rankings (' +
        esc(err.message) +
        ").</td></tr>";
      els.solvedLbBody.innerHTML = els.impactLbBody.innerHTML;
    }
  }

  init();
})();
