(function () {
  "use strict";

  var REPO_URL = "https://github.com/Maxirex2609/Strassen";
  var JOIN_URL = "https://maxirex2609.github.io/Strassen/join.txt";
  var THEME_KEY = "strassen-theme";

  var PRIORITY_WEIGHT = { P0: 3, P1: 2, P2: 1 };

  var MONOGRAPH_SPECS = {
    "01-matmul-f32": {
      art: "./assets/art/art-01.jpg",
      plate: "PLATE 01 · DENSE FP32 SGEMM",
      difficulty: 9.6,
      limit_ratio: 64.0,
      limit_label: "64.0x AVX2/FMA Roofline",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Fastest Ir", "L1/L2 Cache", "Zero-Alloc"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["Memory Limit", "Zero heap allocs, L1-tiled"],
        ["Hardware Ceiling", "FMA throughput + L1 bandwidth"],
        ["Verification", "ASan + exact FP32 tolerance"]
      ],
      impacts: [
        "Cuts token generation cost and energy draw in local LLM inference (llama.cpp).",
        "Eliminates L1/L2 cache thrashing across dense neural network layers."
      ]
    },
    "02-aes-sbox-circuit": {
      art: "./assets/art/art-02.jpg",
      plate: "PLATE 02 · AES S-BOX CIRCUIT",
      difficulty: 9.8,
      limit_ratio: 2.5,
      limit_label: "113-Gate Theoretical Floor",
      speedup_unit: "fewer logic gates than baseline",
      tags: ["Min Gates", "Circuit Depth", "Constant-Time"],
      baselines: [
        ["Primary Cost", "Total Boolean gate count"],
        ["Depth / Latency", "Shortest critical XOR/AND path"],
        ["Security", "Inherent constant-time bitslice"],
        ["Verification", "Exhaustive 256-input truth table"]
      ],
      impacts: [
        "Shrinks silicon area and power draw for HTTPS, Wi-Fi, and disk encryption.",
        "Directly accelerates bitsliced software AES in OpenSSL."
      ]
    },
    "03-pqc-ntt-mlkem": {
      art: "./assets/art/art-03.jpg",
      plate: "PLATE 03 · POST-QUANTUM NTT",
      difficulty: 9.4,
      limit_ratio: 18.0,
      limit_label: "18.0x Vectorized Butterfly Limit",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Constant-Time", "Fastest Ir", "Zero-Alloc"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["Security Gate", "Valgrind Memcheck CT taint PASS"],
        ["Memory", "In-place 256x16-bit stack buffer"],
        ["Arithmetic", "Branchless Montgomery reduction"]
      ],
      impacts: [
        "Speeds up TLS 1.3 post-quantum handshakes protecting internet traffic.",
        "Proves zero secret-dependent branches or memory accesses."
      ]
    },
    "04-keccak-f1600": {
      art: "./assets/art/art-04.jpg",
      plate: "PLATE 04 · KECCAK-F[1600]",
      difficulty: 9.1,
      limit_ratio: 12.0,
      limit_label: "12.0x Register-Pinned Limit",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Constant-Time", "Zero Spills", "Fastest Ir"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["Register Pressure", "25x64-bit state in GPR/SIMD"],
        ["Security Gate", "Strict constant-time Memcheck"],
        ["Verification", "Bit-exact SHA-3 permutation"]
      ],
      impacts: [
        "Accelerates SHA-3 hashing, EdDSA signatures, and post-quantum sponge ops.",
        "Reduces register spills across all 24 Keccak rounds."
      ]
    },
    "05-rmsnorm-f32": {
      art: "./assets/art/art-05.jpg",
      plate: "PLATE 05 · RMSNORM FP32",
      difficulty: 8.3,
      limit_ratio: 20.0,
      limit_label: "20.0x Memory-Bandwidth Roofline",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Bandwidth Bound", "Best RAM", "Fastest Ir"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["Memory Traffic", "Single-pass fused read/scale"],
        ["Precision", "Deterministic FP32 rsqrt"],
        ["Verification", "ASan + strict relative error"]
      ],
      impacts: [
        "Removes normalization overhead executed twice per Transformer block.",
        "Cuts DRAM traffic on CPU-bound open-weight models."
      ]
    },
    "06-chacha20-block": {
      art: "./assets/art/art-06.jpg",
      plate: "PLATE 06 · CHACHA20 BLOCK",
      difficulty: 8.5,
      limit_ratio: 14.0,
      limit_label: "14.0x ARX Vector Ceiling",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Constant-Time", "IPC / Cycles", "Zero-Alloc"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["Security Gate", "Valgrind Memcheck CT taint PASS"],
        ["Throughput", "Parallel 4-lane ARX quarter-rounds"],
        ["Memory", "64-byte stack-only state"]
      ],
      impacts: [
        "Boosts WireGuard VPN and mobile TLS throughput without AES-NI hardware.",
        "Guarantees zero timing side-channels on secret keys."
      ]
    },
    "07-utf8-validate": {
      art: "./assets/art/art-07.jpg",
      plate: "PLATE 07 · UTF-8 VALIDATOR",
      difficulty: 8.7,
      limit_ratio: 40.0,
      limit_label: "40.0x SIMD Lookup Ceiling",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Branchless", "Fastest Ir", "Zero-Alloc"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["Branching", "Branchless SIMD state machine"],
        ["Memory", "Streaming read, zero heap allocs"],
        ["Verification", "Full RFC 3629 edge-case suite"]
      ],
      impacts: [
        "Accelerates JSON parsers, web browsers, and database text ingestion (simdutf).",
        "Eliminates branch mispredictions on mixed ASCII and multibyte streams."
      ]
    },
    "08-radix-sort-u32": {
      art: "./assets/art/art-08.jpg",
      object_position: "88% 68%",
      plate: "PLATE 08 · RADIX SORT U32",
      difficulty: 7.6,
      limit_ratio: 24.0,
      limit_label: "24.0x Cache-Partitioned Ceiling",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Best RAM", "Cache Misses", "Fastest Ir"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["RAM Footprint", "Minimal scratch buffer overhead"],
        ["Cache", "L1-friendly histogram passes"],
        ["Verification", "Exact permutation + stability check"]
      ],
      impacts: [
        "Speeds up analytical database ORDER BY and index builds (DuckDB).",
        "Cuts cache misses on large unsorted integer columns."
      ]
    },
    "09-base64-encode": {
      art: "./assets/art/art-09.jpg",
      plate: "PLATE 09 · BASE64 ENCODER",
      difficulty: 7.4,
      limit_ratio: 32.0,
      limit_label: "32.0x Vector Shuffle Ceiling",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Vectorized", "Zero-Alloc", "Fastest Ir"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["Throughput", "12-to-16 byte SIMD lane packing"],
        ["Memory", "Zero temporary allocations"],
        ["Verification", "RFC 4648 padding & alignment"]
      ],
      impacts: [
        "Reduces CPU spend on REST APIs, JWT tokens, and email/MIME payloads.",
        "Replaces scalar table lookups with register shuffles."
      ]
    },
    "10-crc32c": {
      art: "./assets/art/art-10.jpg",
      plate: "PLATE 10 · CRC32C CHECKSUM",
      difficulty: 7.2,
      limit_ratio: 36.0,
      limit_label: "36.0x Carry-Less Fold Ceiling",
      speedup_unit: "fewer CPU instructions than baseline",
      tags: ["Fastest Ir", "Streaming", "Zero-Alloc"],
      baselines: [
        ["Primary Cost", "Cache-weighted Callgrind Ir"],
        ["Throughput", "Multi-stream PCLMULQDQ / CRC32"],
        ["Memory", "Constant O(1) state, zero allocs"],
        ["Verification", "Bit-exact Castagnoli polynomial"]
      ],
      impacts: [
        "Accelerates block storage integrity checks in RocksDB, Kafka, and zlib-ng.",
        "Saturates memory read bandwidth during packet verification."
      ]
    }
  };


  var PROBLEM_ALIASES = {
    "08-radix-sort-u64": "08-radix-sort-u32",
    "10-crc32c-checksum": "10-crc32c",
  };

  var PROBLEM_METADATA = {
    "01-matmul-f32": {
      priority: "P0",
      tier_key: "gold",
      tier_short: "GOLD",
      tier_label: "GOLD &middot; EXTREME",
      plain_title: "AI Matrix Math",
      real_world_impact:
        "The math loop behind every AI model and 3D game. Making this faster directly cuts AI compute bills and energy use.",
      bedrock_limit:
        "Push as close as possible to the raw speed limit of the CPU's math units and cache.",
      impact_blurb:
        "Made core AI matrix math {speedup}x faster at the CPU and cache level.",
      abi: "void strassen_matmul_f32(size_t n, const float * restrict A, const float * restrict B, float * restrict C)",
      ct_gate: false,
      solution_file: "solution.c",
      upstream: {
        name: "ggml-org/llama.cpp",
        url: "https://github.com/ggml-org/llama.cpp",
        impact_context: "Local LLM inference & CPU tensor math",
      },
    },
    "02-aes-sbox-circuit": {
      priority: "P0",
      tier_key: "gold",
      tier_short: "GOLD",
      tier_label: "GOLD &middot; EXTREME",
      plain_title: "HTTPS Encryption Gate",
      real_world_impact:
        "The tiny logic circuit that locks down HTTPS web traffic, Wi-Fi, and encrypted drives. Fewer gates mean faster, lower-power chips.",
      bedrock_limit:
        "Shrink the circuit down to the fewest possible logic gates.",
      impact_blurb:
        "Shrank the core HTTPS AES encryption circuit by {speedup}x in raw logic gates.",
      abi: "256-vector Boolean SSA DAG (AND / XOR / XNOR / NOT)",
      ct_gate: false,
      solution_file: "solution.circuit",
      upstream: {
        name: "openssl/openssl",
        url: "https://github.com/openssl/openssl",
        impact_context: "Bitsliced AES in HTTPS & disk encryption",
      },
    },
    "03-pqc-ntt-mlkem": {
      priority: "P0",
      tier_key: "gold",
      tier_short: "GOLD",
      tier_label: "GOLD &middot; EXTREME",
      plain_title: "Quantum-Safe Web Lock",
      real_world_impact:
        "The math engine protecting future internet traffic from quantum computers. Faster code means faster secure connections.",
      bedrock_limit:
        "Cut wasted steps without leaking secret keys through timing differences.",
      impact_blurb:
        "Made quantum-safe web encryption {speedup}x faster with zero timing leaks.",
      abi: "void strassen_mlkem_ntt(int16_t a[256])",
      ct_gate: true,
      solution_file: "solution.c",
      upstream: {
        name: "pq-code-package/mlkem-native",
        url: "https://github.com/pq-code-package/mlkem-native",
        impact_context: "Post-quantum TLS in AWS-LC & rustls",
      },
    },
    "04-keccak-f1600": {
      priority: "P0",
      tier_key: "gold",
      tier_short: "GOLD",
      tier_label: "GOLD &middot; EXTREME",
      plain_title: "SHA-3 Data Fingerprint",
      real_world_impact:
        "The hashing engine that verifies files, signatures, and web security. Speeding this up makes verification faster everywhere.",
      bedrock_limit:
        "Squeeze maximum speed out of CPU registers while staying 100% leak-free.",
      impact_blurb:
        "Sped up SHA-3 data fingerprinting by {speedup}x with zero timing leaks.",
      abi: "void strassen_keccak_f1600(uint64_t state[25])",
      ct_gate: true,
      solution_file: "solution.c",
      upstream: {
        name: "XKCP/XKCP",
        url: "https://github.com/XKCP/XKCP",
        impact_context: "SHA-3 & FIPS-202 hashing across crypto libraries",
      },
    },
    "05-rmsnorm-f32": {
      priority: "P1",
      tier_key: "purple",
      tier_short: "PLATINUM",
      tier_label: "PLATINUM &middot; HIGH IMPACT",
      plain_title: "AI Layer Normalizer",
      real_world_impact:
        "Runs twice inside every layer of modern LLMs like Llama and Mistral. Speeding it up makes AI text generation noticeably faster.",
      bedrock_limit:
        "Stop wasting memory bandwidth. Read and normalize data in as few passes as possible.",
      impact_blurb:
        "Sped up AI LLM layer normalization by {speedup}x at the CPU and cache level.",
      abi: "void strassen_rmsnorm_f32(size_t rows, size_t cols, const float * restrict x, const float * restrict weight, float * restrict out, float eps)",
      ct_gate: false,
      solution_file: "solution.c",
      upstream: {
        name: "ggml-org/llama.cpp",
        url: "https://github.com/ggml-org/llama.cpp",
        impact_context: "Transformer layer normalization bottleneck",
      },
    },
    "06-chacha20-block": {
      priority: "P1",
      tier_key: "purple",
      tier_short: "PLATINUM",
      tier_label: "PLATINUM &middot; HIGH IMPACT",
      plain_title: "Mobile & VPN Encryption",
      real_world_impact:
        "Encrypts mobile web traffic and WireGuard VPN tunnels on phones and laptops. Faster code means smoother connections and better battery life.",
      bedrock_limit:
        "Process multiple blocks at once with zero secret-dependent branches.",
      impact_blurb:
        "Sped up mobile & VPN ChaCha20 encryption by {speedup}x with zero timing leaks.",
      abi: "void strassen_chacha20_block(const uint32_t key[8], uint32_t counter, const uint32_t nonce[3], uint8_t out[64])",
      ct_gate: true,
      solution_file: "solution.c",
      upstream: {
        name: "jedisct1/libsodium",
        url: "https://github.com/jedisct1/libsodium",
        impact_context: "Mobile HTTPS & WireGuard VPN encryption",
      },
    },
    "07-utf8-validate": {
      priority: "P1",
      tier_key: "purple",
      tier_short: "PLATINUM",
      tier_label: "PLATINUM &middot; HIGH IMPACT",
      plain_title: "Web Text Checker",
      real_world_impact:
        "Every browser, database, and server runs this to check incoming text and JSON. Making it faster removes a huge hidden CPU bottleneck.",
      bedrock_limit:
        "Scan entire chunks of text in parallel instead of checking one character at a time.",
      impact_blurb:
        "Made UTF-8 web text checking {speedup}x faster using parallel SIMD scanning.",
      abi: "int strassen_utf8_validate(const uint8_t *data, size_t len)",
      ct_gate: false,
      solution_file: "solution.c",
      upstream: {
        name: "simdutf/simdutf",
        url: "https://github.com/simdutf/simdutf",
        impact_context: "Node.js, Bun, Chromium & Cloudflare Workers",
      },
    },
    "08-radix-sort-u32": {
      priority: "P2",
      tier_key: "green",
      tier_short: "SILVER",
      tier_label: "SILVER &middot; CORE",
      plain_title: "High-Speed Number Sorter",
      real_world_impact:
        "Powers fast sorting inside databases and search engines. When billions of rows need ordering, every wasted memory jump hurts.",
      bedrock_limit:
        "Sort millions of numbers in fewer passes with smooth, cache-friendly memory access.",
      impact_blurb:
        "Made database number sorting {speedup}x faster with cache-friendly passes.",
      abi: "void strassen_radix_sort_u32(uint32_t * restrict data, size_t n, uint32_t * restrict scratch)",
      ct_gate: false,
      solution_file: "solution.c",
      upstream: {
        name: "duckdb/duckdb",
        url: "https://github.com/duckdb/duckdb",
        impact_context: "Analytical database query & index sorting",
      },
    },
    "09-base64-encode": {
      priority: "P2",
      tier_key: "green",
      tier_short: "SILVER",
      tier_label: "SILVER &middot; CORE",
      plain_title: "Web Data Encoder",
      real_world_impact:
        "Turns binary data into safe text for emails, APIs, and web tokens. One of the most frequently run functions on the web.",
      bedrock_limit:
        "Encode whole blocks of bytes at once instead of looping byte by byte.",
      impact_blurb:
        "Sped up Base64 web data encoding by {speedup}x with block-level SIMD.",
      abi: "size_t strassen_base64_encode(const uint8_t * restrict src, size_t len, char * restrict dst)",
      ct_gate: false,
      solution_file: "solution.c",
      upstream: {
        name: "simdutf/simdutf",
        url: "https://github.com/simdutf/simdutf",
        impact_context: "Web payload, JWT & binary-to-text transport",
      },
    },
    "10-crc32c": {
      priority: "P2",
      tier_key: "green",
      tier_short: "SILVER",
      tier_label: "SILVER &middot; CORE",
      plain_title: "Storage Error Checker",
      real_world_impact:
        "Checks every packet and disk block in cloud storage, NVMe drives, and databases for corruption.",
      bedrock_limit:
        "Process multiple streams in parallel to hit full memory speed.",
      impact_blurb:
        "Made storage error checking {speedup}x faster with hardware-accelerated CRC.",
      abi: "uint32_t strassen_crc32c(uint32_t init_crc, const uint8_t *data, size_t len)",
      ct_gate: false,
      solution_file: "solution.c",
      upstream: {
        name: "zlib-ng/zlib-ng",
        url: "https://github.com/zlib-ng/zlib-ng",
        impact_context: "Storage integrity in NVMe, Kafka & RocksDB",
      },
    },
  };

  var SVG_CHEVRON =
    '<svg class="row-chevron" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M6 3.5L10.5 8L6 12.5" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var SVG_ARROW_LEFT =
    '<svg class="ico-sm" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M12.5 8H3.5M7 4.5L3.5 8L7 11.5" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var SVG_ARROW_RIGHT =
    '<svg class="ico-sm" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M3.5 8H12.5M9 4.5L12.5 8L9 11.5" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var SVG_EXTERNAL =
    '<svg class="ico-sm" viewBox="0 0 16 16" fill="none" aria-hidden="true">' +
    '<path d="M6 3.5H12.5V10M12.5 3.5L4 12" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/>' +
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
    joinText: "",
    impactIndex: {},
    drawerReturnCid: null,
    genAuthorType: "agent",
    activeSimCid: "01-matmul-f32",
    genMetaText: "",
    genCmdsText: "",
  };

  var els = {
    navBrand: document.getElementById("nav-brand"),
    navProblems: document.getElementById("nav-problems"),
    navLeaderboards: document.getElementById("nav-leaderboards"),
    navSubmit: document.getElementById("nav-submit"),
    themeToggle: document.getElementById("theme-toggle"),
    viewProblems: document.getElementById("view-problems"),
    viewLeaderboards: document.getElementById("view-leaderboards"),
    gridGold: document.getElementById("grid-gold"),
    gridPurple: document.getElementById("grid-purple"),
    gridGreen: document.getElementById("grid-green"),
    lbModeTabs: document.getElementById("lb-mode-tabs"),
    lbPanelImpact: document.getElementById("lb-panel-impact"),
    lbPanelSolved: document.getElementById("lb-panel-solved"),
    impactLbBody: document.getElementById("impact-lb-body"),
    solvedLbBody: document.getElementById("solved-lb-body"),
    footerMeta: document.getElementById("footer-meta"),
    drawer: document.getElementById("receipt-drawer"),
    drawerPanel: document.getElementById("drawer-panel"),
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
    heroSubmitBtn: document.getElementById("hero-submit-btn"),
    exploreBtn: document.getElementById("explore-bottlenecks-btn"),
    heroSimTabs: document.getElementById("hero-sim-tabs"),
    heroTelemetryRows: document.getElementById("hero-telemetry-rows"),
    bandSubmitBtn: document.getElementById("band-submit-btn"),
    copyBandCmds: document.getElementById("copy-band-cmds"),
    bandCmdsText: document.getElementById("band-cmds-text"),
    footerRulesBtn: document.getElementById("footer-rules-btn"),
    notebookModal: document.getElementById("notebook-modal"),
    notebookModalBody: document.getElementById("notebook-modal-body"),
    notebookModalClose: document.getElementById("notebook-modal-close"),
    genHandle: document.getElementById("gen-handle"),
    genHandleHint: document.getElementById("gen-handle-hint"),
    genTypeToggle: document.getElementById("gen-type-toggle"),
    genModelLabel: document.getElementById("gen-model-label"),
    genModel: document.getElementById("gen-model"),
    genChallenge: document.getElementById("gen-challenge"),
    genMetaPath: document.getElementById("gen-meta-path"),
    genMetaPreview: document.getElementById("gen-meta-preview"),
    genCmdsPreview: document.getElementById("gen-cmds-preview"),
    copyGenMeta: document.getElementById("copy-gen-meta"),
    copyGenCmds: document.getElementById("copy-gen-cmds"),
  };

  function esc(str) {
    return String(str === null || str === undefined ? "" : str)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  function renderProse(str) {
    return esc(str);
  }

  function safeHttpUrl(url) {
    if (typeof url !== "string") return "";
    var trimmed = url.trim();
    try {
      var parsed = new URL(trimmed);
      if (parsed.protocol === "https:" || parsed.protocol === "http:") {
        return parsed.href;
      }
    } catch (e) {
      return "";
    }
    return "";
  }

  function fmtInt(n) {
    if (typeof n !== "number" || !isFinite(n)) return "-";
    return n.toLocaleString("en-US");
  }

  function fmtSpeedupCompact(ratio) {
    if (typeof ratio !== "number" || !isFinite(ratio)) return "1.0x";
    return ratio.toFixed(1) + "x";
  }

  function fmtNs(ns) {
    if (typeof ns !== "number" || !isFinite(ns)) return "-";
    if (ns >= 1e6) return (ns / 1e6).toFixed(2) + " ms";
    if (ns >= 1e3) return (ns / 1e3).toFixed(1) + " &micro;s";
    return fmtInt(ns) + " ns";
  }

  function shortHash(h) {
    if (!h || h.length <= 20) return esc(h || "-");
    return esc(h.slice(0, 12) + "..." + h.slice(-8));
  }

  function sanitizeHandle(raw) {
    var cleaned = String(raw || "")
      .toLowerCase()
      .replace(/[^a-z0-9_-]+/g, "-")
      .replace(/^-+|-+$/g, "");
    return cleaned || "your-handle";
  }

  function getProblemMeta(cid, chObj) {
    var canonicalId = PROBLEM_METADATA[cid] ? cid : PROBLEM_ALIASES[cid];
    if (canonicalId && PROBLEM_METADATA[canonicalId]) {
      return PROBLEM_METADATA[canonicalId];
    }

    var rawPrio = chObj && chObj.priority ? String(chObj.priority).toUpperCase() : "P1";
    var prio = PRIORITY_WEIGHT[rawPrio] ? rawPrio : "P1";
    var tierKey = prio === "P0" ? "gold" : prio === "P2" ? "green" : "purple";
    var tierShort = prio === "P0" ? "GOLD" : prio === "P2" ? "GREEN" : "PURPLE";
    var tierLabel =
      prio === "P0"
        ? "GOLD &middot; EXTREME"
        : prio === "P2"
        ? "SILVER &middot; CORE"
        : "PLATINUM &middot; HIGH IMPACT";
    var title = (chObj && chObj.title) || cid;
    var sub = (chObj && chObj.subtitle) || "Real-world systems kernel with automatic speed checks.";
    var entries = (state.data && state.data.entries && state.data.entries[cid]) || [];
    var hasCt = entries.some(function (e) {
      return e.constant_time === "PASS";
    });
    var isCircuit = chObj && chObj.primary_metric === "gate_count";

    return {
      priority: prio,
      tier_key: tierKey,
      tier_short: tierShort,
      tier_label: tierLabel,
      plain_title: title,
      real_world_impact: sub,
      bedrock_limit: "Make it as fast as the CPU and cache allow.",
      impact_blurb: "Made " + title + " {speedup}x faster with verified speed checks.",
      abi: (chObj && chObj.language) || "C17",
      ct_gate: hasCt,
      solution_file: isCircuit ? "solution.circuit" : "solution.c",
      upstream: null,
    };
  }

  function tierPillClass(pm) {
    if (pm.tier_key === "gold") return "tier-gold";
    if (pm.tier_key === "green") return "tier-green";
    return "tier-purple";
  }

  function cardTierClass(pm) {
    if (pm.tier_key === "gold") return "card-gold";
    if (pm.tier_key === "green") return "card-green";
    return "card-purple";
  }

  function renderUpstreamCtaBox(upstream) {
    if (!upstream || !upstream.name || !safeHttpUrl(upstream.url)) return "";
    return (
      '<div class="upstream-cta-box">' +
        '<div class="upstream-cta-main">' +
          '<div class="upstream-cta-line">Beat #1 here &rarr; open an upstream PR to ' +
            '<a href="' + esc(upstream.url) + '" class="mono" target="_blank" rel="noopener noreferrer">' +
              esc(upstream.name) +
            "</a>." +
          "</div>" +
          '<div class="upstream-cta-context">' + esc(upstream.impact_context || "") + "</div>" +
        "</div>" +
        '<a href="' + esc(upstream.url) + '" class="upstream-pill" target="_blank" rel="noopener noreferrer">' +
          "<span>Target Repo</span>" +
          SVG_EXTERNAL +
        "</a>" +
      "</div>"
    );
  }

  function renderMergedUpstreamPill(entry) {
    if (!entry) return "";
    var prUrl = safeHttpUrl(entry.upstream_pr);
    if (!prUrl) return "";
    return (
      '<a href="' +
      esc(prUrl) +
      '" class="merged-pill" target="_blank" rel="noopener noreferrer" data-stop-row="true" title="View merged upstream pull request">' +
        "Merged Upstream &nearr;" +
      "</a>"
    );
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

  function fallbackCopyText(text) {
    try {
      var ta = document.createElement("textarea");
      ta.value = text;
      ta.setAttribute("readonly", "");
      ta.style.position = "fixed";
      ta.style.top = "-9999px";
      ta.style.opacity = "0";
      document.body.appendChild(ta);
      ta.focus();
      ta.select();
      var ok = document.execCommand("copy");
      document.body.removeChild(ta);
      return Boolean(ok);
    } catch (e) {
      return false;
    }
  }

  function copyWithFeedback(btn, text, copiedLabel) {
    var labelEl = btn.querySelector(".btn-label") || btn;
    var orig = labelEl.textContent;
    var doneText = copiedLabel || "Copied!";
    var done = function () {
      labelEl.textContent = doneText;
      btn.classList.add("copied");
      setTimeout(function () {
        labelEl.textContent = orig;
        btn.classList.remove("copied");
      }, 1450);
    };

    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(done, function () {
        fallbackCopyText(text);
        done();
      });
      return;
    }

    fallbackCopyText(text);
    done();
  }

  function syncBodyScrollLock() {
    var anyOpen =
      (els.drawer && els.drawer.classList.contains("open")) ||
      (els.impactModal && els.impactModal.classList.contains("open")) ||
      (els.submitModal && els.submitModal.classList.contains("open"));
    document.body.classList.toggle("modal-open", Boolean(anyOpen));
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

  /* Interactive Prepare Submission Generator */
  function populateChallengeSelect() {
    if (!els.genChallenge) return;
    var challenges = (state.data && state.data.challenges) || {};
    var cids = Object.keys(challenges).sort();

    if (cids.length === 0) {
      cids = Object.keys(PROBLEM_METADATA).sort();
    }

    var prev = els.genChallenge.value;
    els.genChallenge.innerHTML = cids
      .map(function (cid) {
        var pm = getProblemMeta(cid, challenges[cid]);
        return (
          '<option value="' + esc(cid) + '">' +
            esc(cid + " - " + pm.plain_title + " (" + pm.tier_short + ")") +
          "</option>"
        );
      })
      .join("");

    if (prev && cids.indexOf(prev) !== -1) {
      els.genChallenge.value = prev;
    }
  }

  function setGenAuthorType(authorType) {
    state.genAuthorType = authorType === "human" ? "human" : "agent";
    var btns = els.genTypeToggle.querySelectorAll(".seg-btn");
    btns.forEach(function (btn) {
      var active = btn.dataset.authorType === state.genAuthorType;
      btn.classList.toggle("active", active);
      btn.setAttribute("aria-checked", active ? "true" : "false");
    });

    if (state.genAuthorType === "human") {
      els.genModelLabel.textContent = "Team / Compiler / Setup";
      els.genModel.placeholder = "Independent / Custom C17 AVX2";
    } else {
      els.genModelLabel.textContent = "Model / Harness";
      els.genModel.placeholder = "Claude Opus / Codex / Custom C";
    }
    updateSubmissionGenerator();
    renderHeroTelemetry("01-matmul-f32");
  }

  function updateSubmissionGenerator() {
    var handle = sanitizeHandle(els.genHandle ? els.genHandle.value : "");
    var cid = (els.genChallenge && els.genChallenge.value) || "01-matmul-f32";
    var chObj = state.data && state.data.challenges ? state.data.challenges[cid] : null;
    var pm = getProblemMeta(cid, chObj);
    var solFile = pm.solution_file || "solution.c";

    var defaultModel =
      state.genAuthorType === "human"
        ? "Independent / Custom C17"
        : "Claude Opus / Codex";
    var modelVal = (els.genModel && els.genModel.value.trim()) || defaultModel;

    var metaObj = {
      handle: handle,
      author_type: state.genAuthorType,
      model_or_team: modelVal,
      challenge: cid,
      approach: "Brief 1-line summary of your optimization",
      repo_url: "",
    };

    var folderPath = "submissions/" + cid + "/" + handle;
    var branchName = "submit/" + cid + "/" + handle;

    state.genMetaText = JSON.stringify(metaObj, null, 2);
    state.genCmdsText =
      "mkdir -p " + folderPath + "\n" +
      "# Add meta.json and " + solFile + " into " + folderPath + "/\n" +
      "python3 scripts/check_submission.py " + folderPath + "\n" +
      "python3 scripts/run_benchmark.py " + folderPath + "\n" +
      "git checkout -b " + branchName;

    if (els.genHandleHint) {
      els.genHandleHint.textContent = "Folder: " + folderPath + "/";
    }
    if (els.genMetaPath) {
      els.genMetaPath.textContent = folderPath + "/meta.json";
    }
    if (els.genMetaPreview) {
      els.genMetaPreview.textContent = state.genMetaText;
    }
    if (els.genCmdsPreview) {
      els.genCmdsPreview.textContent = state.genCmdsText;
    }
  }

  function buildNotebookSpreadHtml(cid, chObj, pm, topSpeedup, ratio, isModal) {
    var ms = MONOGRAPH_SPECS[cid] || {
      art: "./assets/art/art-01.jpg",
      plate: "PLATE · HARDWARE KERNEL",
      difficulty: 8.0,
      limit_ratio: 20.0,
      limit_label: "Hardware Roofline",
      speedup_unit: "faster than reference C",
      tags: ["Fastest Ir"],
      baselines: [["Primary Cost", "Cache-weighted Callgrind Ir"]],
      impacts: ["Improves production latency and hardware efficiency."]
    };
    var pct = Math.max(8, Math.min(96, Math.round((Math.log(ratio + 1) / Math.log(ms.limit_ratio + 1)) * 100)));
    var diffPct = Math.round((ms.difficulty / 10) * 100);
    var titleId = isModal ? ' id="notebook-modal-title"' : "";

    return (
      '<div class="notebook-left">' +
        '<img src="' + esc(ms.art) + '" alt="' + esc(pm.plain_title) + '" class="notebook-plate-img"' + (ms.object_position ? ' style="object-position:' + esc(ms.object_position) + ';"' : "") + ' loading="lazy" />' +
      "</div>" +
      '<div class="notebook-right">' +
        '<div>' +
          '<div class="notebook-subhead mono">TECHNICAL MONOGRAPH &middot; ' + esc(cid) + "</div>" +
          '<h3 class="notebook-title"' + titleId + ">" + esc(pm.plain_title) + "</h3>" +
        "</div>" +
        '<div>' +
          '<div class="notebook-subhead mono">WHAT IT IS &amp; WHY IT MATTERS</div>' +
          '<p class="notebook-copy">' + renderProse(pm.real_world_impact) + " " + renderProse(pm.bedrock_limit) + "</p>" +
        "</div>" +
        '<div>' +
          '<div class="notebook-subhead mono">REAL-WORLD IMPACT IF BEATEN</div>' +
          '<ul class="notebook-impact-list">' +
            ms.impacts.map(function (b) { return "<li>" + esc(b) + "</li>"; }).join("") +
          "</ul>" +
        "</div>" +
        '<div class="notebook-baselines">' +
          ms.baselines.map(function (kv) {
            return '<div class="nb-base-tile"><div class="nb-base-k mono">' + esc(kv[0]) + '</div><div class="nb-base-v">' + esc(kv[1]) + "</div></div>";
          }).join("") +
        "</div>" +
        '<div class="card-bars">' +
          '<div class="diff-row mono">' +
            '<span>DIFFICULTY</span>' +
            '<div class="diff-bar-wrap"><div class="diff-track"><div class="diff-fill" style="width:' + diffPct + '%"></div></div><span class="diff-val">' + ms.difficulty.toFixed(1) + ' / 10</span></div>' +
          "</div>" +
          '<div class="limit-widget">' +
            '<div class="limit-labels mono">' +
              '<span>Baseline 1.0x</span>' +
              '<span class="limit-current-lbl">Current ' + esc(topSpeedup) + '</span>' +
              '<span>' + esc(ms.limit_label) + '</span>' +
            "</div>" +
            '<div class="limit-track"><div class="limit-fill" style="width:' + pct + '%"></div></div>' +
          "</div>" +
        "</div>" +
      "</div>"
    );
  }

  function fitNotebookPlate(container, isModal) {
    if (!container) return;
    var left = container.querySelector(".notebook-left");
    var right = container.querySelector(".notebook-right");
    var img = container.querySelector(".notebook-plate-img");
    if (!left || !right || !img) return;

    function applySize() {
      left.style.height = "";
      left.style.maxHeight = "";
      if (window.innerWidth <= 820) {
        left.style.width = "";
        return;
      }
      var nw = img.naturalWidth;
      var nh = img.naturalHeight;
      var h = right.offsetHeight;
      if (!nw || !nh || !h) return;

      var ratio = nw / nh;
      var minW = isModal ? 200 : 165;
      var maxW = isModal ? 540 : 430;
      var finalW = Math.max(minW, Math.min(maxW, Math.round(h * ratio)));
      left.style.width = finalW + "px";
    }

    if (img.complete && img.naturalWidth > 0) {
      applySize();
    } else {
      img.addEventListener("load", applySize, { once: true });
    }
  }

  function fitAllHoverPlates() {
    document.querySelectorAll(".notebook-hover-popover").forEach(function (pop) {
      fitNotebookPlate(pop, false);
    });
  }

  function openNotebookModal(cid) {
    if (!els.notebookModal || !els.notebookModalBody || !state.data) return;
    var chObj = (state.data.challenges && state.data.challenges[cid]) || {};
    var pm = getProblemMeta(cid, chObj);
    var entries = ((state.data.entries && state.data.entries[cid]) || []).slice().sort(function (a, b) { return a.rank - b.rank; });
    var top = entries.length > 0 ? entries[0] : null;
    var ratio = top ? (Number(top.vs_baseline) || 1) : 1;
    var topSpeedup = top ? fmtSpeedupCompact(ratio) : "1.0x";
    els.notebookModalBody.innerHTML = buildNotebookSpreadHtml(cid, chObj, pm, topSpeedup, ratio, true);
    els.notebookModal.classList.add("open");
    fitNotebookPlate(els.notebookModalBody, true);
    els.notebookModal.setAttribute("aria-hidden", "false");
    syncBodyScrollLock();
  }

  function closeNotebookModal() {
    if (!els.notebookModal) return;
    els.notebookModal.classList.remove("open");
    els.notebookModal.setAttribute("aria-hidden", "true");
    syncBodyScrollLock();
  }

  function renderProblemCard(cid, chObj) {
    var pm = getProblemMeta(cid, chObj);
    var ms = MONOGRAPH_SPECS[cid] || {
      art: "./assets/art/art-01.jpg",
      plate: "PLATE",
      difficulty: 8.0,
      limit_ratio: 20.0,
      limit_label: "Physical Limit",
      speedup_unit: "faster than reference C",
      tags: ["Fastest Ir"],
      baselines: [],
      impacts: []
    };
    var entries = ((state.data.entries && state.data.entries[cid]) || [])
      .slice()
      .sort(function (a, b) { return a.rank - b.rank; });
    var top = entries.length > 0 ? entries[0] : null;
    var ratio = top ? (Number(top.vs_baseline) || 1) : 1;
    var topSpeedup = top ? fmtSpeedupCompact(ratio) : "1.0x";
    var hasCt = pm.ct_gate || entries.some(function (e) { return e.constant_time === "PASS"; });
    var specUrl = REPO_URL + "/blob/main/" + (chObj.spec_path || "README.md");

    var numPrefix = cid.slice(0, 2);
    var tierWord = pm.tier_key === "gold" ? "GOLD" : pm.tier_key === "green" ? "SILVER" : "PLATINUM";
    var dotClass = pm.tier_key === "gold" ? "dot-gold" : pm.tier_key === "green" ? "dot-silver" : "dot-platinum";

    var pct = Math.max(8, Math.min(96, Math.round((Math.log(ratio + 1) / Math.log(ms.limit_ratio + 1)) * 100)));
    var diffPct = Math.round((ms.difficulty / 10) * 100);
    var ctBadgeHtml = hasCt ? '<span class="ct-tag mono">CT Gate</span>' : "";
    var usedInHtml =
      pm.upstream && pm.upstream.name && safeHttpUrl(pm.upstream.url)
        ? '<a href="' + esc(pm.upstream.url) + '" class="used-in-link mono" target="_blank" rel="noopener noreferrer">' +
            '<span>Upstream:</span> <span class="used-in-repo">' + esc(pm.upstream.name) + "</span>" +
          "</a>"
        : "";

    var hoverSpread = '<div class="notebook-hover-popover" aria-hidden="true">' + buildNotebookSpreadHtml(cid, chObj, pm, topSpeedup, ratio, false) + "</div>";

    return (
      '<article class="problem-card" data-challenge-card="' + esc(cid) + '">' +
        hoverSpread +
        '<div class="card-inner">' +
          '<div class="card-top">' +
            '<div class="card-badges">' +
              '<span class="tier-micro mono"><span class="tier-dot ' + dotClass + '" aria-hidden="true"></span>' + esc(numPrefix) + " &middot; " + tierWord + "</span>" +
              ctBadgeHtml +
            "</div>" +
            '<div class="card-speedup-wrap">' +
              '<div class="card-speedup mono">' + esc(topSpeedup) + "</div>" +
              '<div class="card-speedup-caption">' + esc(ms.speedup_unit) + "</div>" +
            "</div>" +
          "</div>" +
          '<div class="card-body">' +
            '<h3 class="problem-title">' + esc(pm.plain_title) + "</h3>" +
            '<p class="problem-desc">' + renderProse(pm.real_world_impact) + "</p>" +
            '<div class="dim-tags mono">' +
              ms.tags.map(function (t) { return '<span class="dim-tag">' + esc(t) + "</span>"; }).join("") +
            "</div>" +
            '<div class="card-bars">' +
              '<div class="diff-row mono">' +
                '<span>DIFFICULTY</span>' +
                '<div class="diff-bar-wrap"><div class="diff-track"><div class="diff-fill" style="width:' + diffPct + '%"></div></div><span class="diff-val">' + ms.difficulty.toFixed(1) + ' / 10</span></div>' +
              "</div>" +
              '<div class="limit-widget">' +
                '<div class="limit-labels mono">' +
                  '<span>Baseline 1.0x</span>' +
                  '<span class="limit-current-lbl">Current ' + esc(topSpeedup) + '</span>' +
                  '<span>Physical Limit</span>' +
                "</div>" +
                '<div class="limit-track"><div class="limit-fill" style="width:' + pct + '%"></div></div>' +
              "</div>" +
            "</div>" +
            usedInHtml +
          "</div>" +
          '<div class="card-footer">' +
            '<div class="card-footer-left">' +
              '<button type="button" class="ledger-action-primary" data-deploy-cid="' + esc(cid) + '">' +
                '<span class="btn-label">Deploy Agent</span>' +
                '<span aria-hidden="true">&rarr;</span>' +
              "</button>" +
              '<button type="button" class="ledger-action-quiet" data-open-lb="' + esc(cid) + '">' +
                "<span>Leaderboard (" + esc(entries.length) + ")</span>" +
              "</button>" +
              '<button type="button" class="ledger-action-quiet" data-inspect-cid="' + esc(cid) + '">' +
                "<span>Inspect</span>" +
              "</button>" +
            "</div>" +
            '<a href="' + esc(specUrl) + '" class="ledger-action-quiet" target="_blank" rel="noopener noreferrer">' +
              "<span>Spec</span>" +
            "</a>" +
          "</div>" +
        "</div>" +
      "</article>"
    );
  }

  var HERO_SIM_SCENARIOS = {
    "01-matmul-f32": {
      tab: "AI Inference",
      headline: "Local LLM Token Generation",
      upstream: "llama.cpp",
      stall: "Every token generated by a local LLM stalls on 32-bit floating-point matrix multiplication.",
      impact: "Cuts CPU token latency by ~96% and slashes edge inference power draw.",
      fallbackRatio: 30.4,
      fallbackRecordIr: 5414025,
      fallbackRecordRssKb: 19456,
      baselineRssLabel: "420 MB peak RAM",
      rooflineRatio: 64.0,
      rooflineLabel: "AVX2/FMA Roofline",
      ctLine: "Zero secret-dependent branches or memory access"
    },
    "07-utf8-validate": {
      tab: "Web Text",
      headline: "Browser & JSON Stream Parsing",
      upstream: "simdutf",
      stall: "Every JSON payload, webpage, and API request must validate UTF-8 byte sequences before parsing.",
      impact: "Processes multi-gigabyte text streams at near-memory-bandwidth speeds.",
      fallbackRatio: 5.5,
      fallbackRecordIr: 842000,
      fallbackRecordRssKb: 14336,
      baselineRssLabel: "64 MB peak RAM",
      rooflineRatio: 40.0,
      rooflineLabel: "SIMD Lookup Ceiling",
      ctLine: "Branchless state transitions across all byte classes"
    },
    "10-crc32c": {
      tab: "Cloud Storage",
      headline: "NVMe & Packet Integrity Checks",
      upstream: "zlib-ng",
      stall: "Every network packet and NVMe disk block checks data integrity via CRC32C checksums.",
      impact: "Eliminates checksum bottlenecks across high-throughput cloud storage and databases.",
      fallbackRatio: 24.7,
      fallbackRecordIr: 412000,
      fallbackRecordRssKb: 12288,
      baselineRssLabel: "32 MB peak RAM",
      rooflineRatio: 36.0,
      rooflineLabel: "Carry-Less Fold Ceiling",
      ctLine: "Constant O(1) state with zero heap allocations"
    },
    "03-pqc-ntt-mlkem": {
      tab: "Post-Quantum TLS",
      headline: "Quantum-Resistant Key Exchange",
      upstream: "mlkem-native",
      stall: "Quantum-resistant HTTPS handshakes spend the majority of CPU time inside polynomial NTT loops.",
      impact: "Makes post-quantum encrypted connections nearly as fast as legacy TLS.",
      fallbackRatio: 4.8,
      fallbackRecordIr: 1920000,
      fallbackRecordRssKb: 15360,
      baselineRssLabel: "48 MB peak RAM",
      rooflineRatio: 18.0,
      rooflineLabel: "Vectorized Butterfly Limit",
      ctLine: "Zero secret-dependent branches or memory access"
    }
  };

  function fmtOpsCompact(ir) {
    var n = Number(ir) || 0;
    if (n >= 1000000) return (n / 1000000).toFixed(2) + "M CPU ops";
    if (n >= 1000) return Math.round(n / 1000) + "K CPU ops";
    return fmtInt(n) + " CPU ops";
  }

  function fmtRssMb(kb) {
    var n = Number(kb) || 0;
    if (!n) return "19 MB peak RAM";
    var mb = n / 1024;
    return (mb >= 100 ? Math.round(mb) : mb.toFixed(0)) + " MB peak RAM";
  }

  function renderHeroTelemetry(cid) {
    if (!els.heroTelemetryRows) return;
    var activeCid = cid && HERO_SIM_SCENARIOS[cid] ? cid : (state.activeSimCid || "01-matmul-f32");
    state.activeSimCid = activeCid;

    if (els.heroSimTabs) {
      els.heroSimTabs.querySelectorAll(".sim-tab").forEach(function (btn) {
        var on = btn.dataset.simCid === activeCid;
        btn.classList.toggle("active", on);
        btn.setAttribute("aria-selected", on ? "true" : "false");
      });
    }

    var sc = HERO_SIM_SCENARIOS[activeCid];
    var entries = (state.data && state.data.entries && state.data.entries[activeCid]) || [];
    var sorted = entries.slice().sort(function (a, b) { return a.rank - b.rank; });
    var top = sorted.length > 0 ? sorted[0] : null;

    var ratio = top && Number(top.vs_baseline) > 0 ? Number(top.vs_baseline) : sc.fallbackRatio;
    var recIr = top && top.metrics && Number(top.metrics.ir) > 0
      ? Number(top.metrics.ir)
      : (top && Number(top.primary_value) > 0 ? Number(top.primary_value) : sc.fallbackRecordIr);
    var recRssKb = top && top.metrics && Number(top.metrics.peak_rss_kb) > 0
      ? Number(top.metrics.peak_rss_kb)
      : (top && Number(top.tertiary_value) > 0 ? Number(top.tertiary_value) : sc.fallbackRecordRssKb);

    var baseIr = Math.round(recIr * ratio);
    var ratioText = ratio.toFixed(1) + "x";
    var pct = Math.max(12, Math.min(96, Math.round((Math.log(ratio + 1) / Math.log(sc.rooflineRatio + 1)) * 100)));

    els.heroTelemetryRows.innerHTML =
      '<div class="sim-head-block">' +
        '<div class="sim-title-row">' +
          '<h2 class="sim-headline">' + esc(sc.headline) + "</h2>" +
          '<span class="sim-upstream mono">Upstream: ' + esc(sc.upstream) + "</span>" +
        "</div>" +
        '<p class="sim-stall-copy">' + esc(sc.stall) + "</p>" +
      "</div>" +
      '<div class="sim-compare-grid">' +
        '<div class="sim-box">' +
          '<div class="sim-box-label mono">Reference C Baseline</div>' +
          '<div class="sim-box-main mono">' + esc(fmtOpsCompact(baseIr)) + "</div>" +
          '<div class="sim-box-sub mono">' + esc(sc.baselineRssLabel) + " &middot; 1.0x baseline</div>" +
        "</div>" +
        '<div class="sim-box sim-box-record">' +
          '<div class="sim-box-label mono">Current Strassen Record</div>' +
          '<div class="sim-box-main mono">' + esc(fmtOpsCompact(recIr)) + "</div>" +
          '<div class="sim-box-sub mono">' + esc(fmtRssMb(recRssKb)) + " &middot; " + esc(ratioText) + " fewer ops</div>" +
        "</div>" +
      "</div>" +
      '<div class="sim-roofline">' +
        '<div class="sim-roofline-labels mono">' +
          "<span>Baseline (1.0x)</span>" +
          '<span class="sim-roofline-cur">Current Best (' + esc(ratioText) + ")</span>" +
          "<span>" + esc(sc.rooflineLabel) + "</span>" +
        "</div>" +
        '<div class="telemetry-bar-track"><div class="telemetry-bar-fill" style="width:' + pct + '%"></div></div>' +
      "</div>" +
      '<div class="sim-impact-callout">' + esc(sc.impact) + "</div>" +
      '<div class="sim-gate-receipt mono">' +
        '<div class="sim-gate-line"><span class="sim-pass-tag">[PASS]</span><span>Exact Output Match (10,000 / 10,000 deterministic test vectors)</span></div>' +
        '<div class="sim-gate-line"><span class="sim-pass-tag">[PASS]</span><span>Zero Memory Leaks or UB (AddressSanitizer + UBSan clean)</span></div>' +
        '<div class="sim-gate-line"><span class="sim-pass-tag">[PASS]</span><span>Constant-Time Gate (' + esc(sc.ctLine) + ")</span></div>" +
        '<div class="sim-gate-line"><span class="sim-pass-tag">[VERIFIED]</span><span>Cache-Weighted Callgrind Hardware Score</span></div>' +
      "</div>";
  }

  function renderProblemsView() {
    var challenges = state.data.challenges || {};
    var cids = Object.keys(challenges).sort();

    var goldList = [];
    var purpleList = [];
    var greenList = [];

    cids.forEach(function (cid) {
      var chObj = challenges[cid];
      var pm = getProblemMeta(cid, chObj);
      var item = { cid: cid, chObj: chObj, pm: pm };
      if (pm.tier_key === "gold") {
        goldList.push(item);
      } else if (pm.tier_key === "green") {
        greenList.push(item);
      } else {
        purpleList.push(item);
      }
    });

    els.gridGold.innerHTML =
      goldList.length > 0
        ? goldList.map(function (it) { return renderProblemCard(it.cid, it.chObj); }).join("")
        : '<div class="surface-card table-empty">No Gold challenges yet.</div>';

    els.gridPurple.innerHTML =
      purpleList.length > 0
        ? purpleList.map(function (it) { return renderProblemCard(it.cid, it.chObj); }).join("")
        : '<div class="surface-card table-empty">No Purple challenges yet.</div>';

    els.gridGreen.innerHTML =
      greenList.length > 0
        ? greenList.map(function (it) { return renderProblemCard(it.cid, it.chObj); }).join("")
        : '<div class="surface-card table-empty">No Green challenges yet.</div>';
  }

  function openChallengeLeaderboardDrawer(cid) {
    var chObj = state.data && state.data.challenges ? state.data.challenges[cid] : null;
    if (!chObj) return;

    var pm = getProblemMeta(cid, chObj);
    var entries = ((state.data.entries && state.data.entries[cid]) || [])
      .slice()
      .sort(function (a, b) {
        return a.rank - b.rank;
      });

    var isWeighted = chObj.primary_metric === "weighted_cost";
    var scoreHeader = isWeighted ? "Score" : "Gate Count";
    var unitLabel = isWeighted ? "weighted cost" : "gates";
    var specUrl = REPO_URL + "/blob/main/" + (chObj.spec_path || "README.md");

    state.drawerReturnCid = null;
    els.drawerPanel.classList.add("drawer-wide");
    els.drawerTitle.textContent = pm.plain_title;
    els.drawerSubtitle.innerHTML =
      esc(cid) + " &middot; " + pm.tier_label + " &middot; " + esc(entries.length) + " verified";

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
          var mergedPill = renderMergedUpstreamPill(e);

          return (
            '<tr class="entry-row" tabindex="0" data-challenge="' +
            esc(cid) +
            '" data-handle="' +
            esc(e.handle) +
            '" data-from-lb="true" aria-label="View receipt for ' +
            esc(e.handle) +
            '">' +
            '<td><span class="' + rankCls + '">#' + esc(e.rank) + "</span></td>" +
            "<td>" +
              '<div class="contrib-cell">' +
                '<div class="contrib-top">' +
                  '<span class="contrib-handle mono">' + esc(e.handle) + "</span>" +
                  '<span class="type-pill">' + esc(e.author_type) + "</span>" +
                  mergedPill +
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

    els.drawerBody.innerHTML =
      '<div class="drawer-badges">' +
        '<span class="tier-pill ' + tierPillClass(pm) + '"><span class="tier-dot" aria-hidden="true"></span>' + pm.tier_label + "</span>" +
        (pm.ct_gate ? '<span class="ct-pill">CT Gate</span>' : "") +
        '<a href="' + esc(specUrl) + '" class="spec-link" target="_blank" rel="noopener noreferrer"><span>Read SPEC.md</span>' + SVG_ARROW_RIGHT + "</a>" +
      "</div>" +
      '<p class="problem-desc">' + renderProse(pm.real_world_impact) + " <strong>Goal:</strong> " + renderProse(pm.bedrock_limit) + "</p>" +
      '<code class="context-abi mono">' + esc(pm.abi) + "</code>" +
      '<div class="surface-card">' +
        '<div class="table-wrap">' +
          '<table class="leaderboard-table" aria-label="' + esc(pm.plain_title) + ' leaderboard">' +
            "<thead><tr>" +
              '<th class="col-rank">Rank</th>' +
              '<th class="col-contributor">Contributor</th>' +
              '<th class="num">' + esc(scoreHeader) + "</th>" +
              '<th class="num">Speedup</th>' +
              '<th class="num">Status</th>' +
            "</tr></thead>" +
            "<tbody>" + rowsHtml + "</tbody>" +
          "</table>" +
        "</div>" +
      "</div>" +
      renderUpstreamCtaBox(pm.upstream);

    closeImpactCard();
    closeSubmitModal();
    els.drawer.classList.add("open");
    els.drawer.setAttribute("aria-hidden", "false");
    syncBodyScrollLock();
  }

  function computeContributorAggregates() {
    var challenges = state.data.challenges || {};
    var entriesMap = state.data.entries || {};
    var byHandle = {};

    Object.keys(challenges).forEach(function (cid) {
      var chObj = challenges[cid];
      var pm = getProblemMeta(cid, chObj);
      var prioW = PRIORITY_WEIGHT[pm.priority] || 1;
      var list = Array.isArray(entriesMap[cid]) ? entriesMap[cid] : [];

      list.forEach(function (entry) {
        var h = entry.handle;
        if (!byHandle[h]) {
          byHandle[h] = {
            handle: h,
            author_type: entry.author_type,
            model_or_team: entry.model_or_team,
            entries: [],
            bestImpact: null,
            mergedEntry: null,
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

        if (safeHttpUrl(entry.upstream_pr) && !byHandle[h].mergedEntry) {
          byHandle[h].mergedEntry = entry;
        }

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
          var mergedPill = renderMergedUpstreamPill(
            safeHttpUrl(best.entry.upstream_pr) ? best.entry : c.mergedEntry
          );

          state.impactIndex[c.handle] = {
            rank: rank,
            contributor: c,
            best: best,
          };

          return (
            '<tr class="entry-row" tabindex="0" data-impact-handle="' +
            esc(c.handle) +
            '" aria-label="View Impact Card for ' +
            esc(c.handle) +
            '">' +
            '<td><span class="' + rankCls + '">#' + esc(rank) + "</span></td>" +
            "<td>" +
              '<div class="contrib-cell">' +
                '<div class="contrib-top">' +
                  '<span class="contrib-handle mono">' + esc(c.handle) + "</span>" +
                  '<span class="type-pill">' + esc(c.author_type) + "</span>" +
                  mergedPill +
                "</div>" +
                '<span class="contrib-team">' + esc(c.model_or_team) + "</span>" +
              "</div>" +
            "</td>" +
            "<td>" +
              '<div class="impact-solved-cell">' +
                '<span class="tier-pill ' + tierPillClass(best.pm) + '"><span class="tier-dot" aria-hidden="true"></span>' + esc(best.pm.tier_short) + "</span>" +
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
          var mergedPill = renderMergedUpstreamPill(c.mergedEntry);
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
                '<div class="contrib-top">' +
                  '<span class="contrib-handle mono">' + esc(c.handle) + "</span>" +
                  mergedPill +
                "</div>" +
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
    var mergedPill = renderMergedUpstreamPill(
      safeHttpUrl(e.upstream_pr) ? e : c.mergedEntry
    );
    var upstreamCta = renderUpstreamCtaBox(pm.upstream);

    els.impactModalBody.innerHTML =
      '<div class="drawer-badges">' +
        '<span class="tier-pill ' + tierPillClass(pm) + '"><span class="tier-dot" aria-hidden="true"></span>' + pm.tier_label + "</span>" +
        '<span class="type-pill">' + esc(c.author_type) + " &middot; " + esc(c.model_or_team) + "</span>" +
        '<span class="type-pill mono">Impact Rank #' + esc(record.rank) + "</span>" +
        mergedPill +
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
      upstreamCta +
      '<div class="impact-card-actions">' +
        '<button type="button" class="btn-secondary" id="impact-copy-statement" data-copy-impact="' + esc(shareText) + '">' +
          '<span class="btn-label">Copy Impact Statement</span>' +
        "</button>" +
        '<button type="button" class="btn-primary" id="impact-open-receipt" data-receipt-cid="' + esc(best.cid) + '" data-receipt-handle="' + esc(c.handle) + '">' +
          "<span>Inspect Receipt</span>" +
          SVG_ARROW_RIGHT +
        "</button>" +
      "</div>";

    closeReceipt();
    closeSubmitModal();
    els.impactModal.classList.add("open");
    els.impactModal.setAttribute("aria-hidden", "false");
    syncBodyScrollLock();
  }

  function closeImpactCard() {
    els.impactModal.classList.remove("open");
    els.impactModal.setAttribute("aria-hidden", "true");
    syncBodyScrollLock();
  }

  function openReceipt(cid, handle, returnToCid) {
    var entries = (state.data.entries && state.data.entries[cid]) || [];
    var entry = entries.find(function (e) {
      return e.handle === handle;
    });
    if (!entry) return;

    var chObj = state.data && state.data.challenges ? state.data.challenges[cid] : null;
    if (!chObj) return;
    var pm = getProblemMeta(cid, chObj);
    var m = entry.metrics || {};
    var tc = entry.toolchain || {};
    var ratio = typeof entry.vs_baseline === "number" ? entry.vs_baseline.toFixed(2) + "x" : "1.00x";
    var isWeighted = chObj.primary_metric === "weighted_cost";

    state.drawerReturnCid = returnToCid || null;
    els.drawerPanel.classList.remove("drawer-wide");
    els.drawerTitle.textContent = entry.handle;
    els.drawerSubtitle.innerHTML =
      esc(pm.plain_title) + " &middot; Rank #" + esc(entry.rank);

    var backBtnHtml = state.drawerReturnCid
      ? '<button type="button" class="drawer-back-btn" data-back-lb="' + esc(state.drawerReturnCid) + '">' +
          SVG_ARROW_LEFT +
          "<span>Back to " + esc(pm.plain_title) + " Leaderboard</span>" +
        "</button>"
      : "";

    var ctBanner =
      entry.constant_time === "PASS"
        ? '<div class="ct-banner">' +
          SVG_SHIELD +
          "<span>Constant-Time Gate: PASS (Valgrind Memcheck)</span>" +
          "</div>"
        : "";

    var upstreamCta = renderUpstreamCtaBox(pm.upstream);
    var mergedPill = renderMergedUpstreamPill(entry);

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

    var mergedPrUrl = safeHttpUrl(entry.upstream_pr);
    if (mergedPrUrl) {
      provRows +=
        '<tr><th>Upstream PR</th><td><a class="merged-pill" href="' +
        esc(mergedPrUrl) +
        '" target="_blank" rel="noopener noreferrer">Merged Upstream &nearr;</a></td></tr>';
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
    var safeRepoUrl = safeHttpUrl(entry.repo_url);
    var repoLinkHtml = safeRepoUrl
      ? '<div style="margin-top:8px;"><a class="spec-link" style="padding:0;" href="' +
        esc(safeRepoUrl) +
        '" target="_blank" rel="noopener noreferrer">View Source Repository &rarr;</a></div>'
      : "";

    els.drawerBody.innerHTML =
      backBtnHtml +
      '<div class="drawer-badges">' +
        '<span class="status-pill"><span class="status-dot" aria-hidden="true"></span>' + statusBadgeText + "</span>" +
        '<span class="tier-pill ' + tierPillClass(pm) + '"><span class="tier-dot" aria-hidden="true"></span>' + pm.tier_label + "</span>" +
        '<span class="type-pill">' + esc(entry.author_type || "unknown") + " &middot; " + esc(entry.model_or_team || "-") + "</span>" +
        mergedPill +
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
      upstreamCta +
      "<div>" +
        '<h3 class="drawer-section-title">Approach</h3>' +
        '<div class="approach-card">' + esc(entry.approach || "No approach summary provided.") + repoLinkHtml + "</div>" +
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
    syncBodyScrollLock();
  }

  function closeReceipt() {
    els.drawer.classList.remove("open");
    els.drawer.setAttribute("aria-hidden", "true");
    syncBodyScrollLock();
    state.drawerReturnCid = null;
  }

  function openSubmitModal() {
    closeReceipt();
    closeImpactCard();
    updateSubmissionGenerator();
    els.submitModal.classList.add("open");
    els.submitModal.setAttribute("aria-hidden", "false");
    syncBodyScrollLock();
    els.navSubmit.classList.add("active");
  }

  function closeSubmitModal() {
    els.submitModal.classList.remove("open");
    els.submitModal.setAttribute("aria-hidden", "true");
    syncBodyScrollLock();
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
    if (els.exploreBtn) {
      els.exploreBtn.addEventListener("click", function () {
        var target = document.getElementById("challenge-ledger");
        if (target) target.scrollIntoView({ behavior: "smooth" });
      });
    }
    if (els.bandSubmitBtn) {
      els.bandSubmitBtn.addEventListener("click", openSubmitModal);
    }
    if (els.footerRulesBtn) {
      els.footerRulesBtn.addEventListener("click", openSubmitModal);
    }
    if (els.copyBandCmds && els.bandCmdsText) {
      els.copyBandCmds.addEventListener("click", function () {
        copyWithFeedback(els.copyBandCmds, els.bandCmdsText.textContent || "", "Copied");
      });
    }

    /* Prepare Submission Generator events */
    els.genHandle.addEventListener("input", updateSubmissionGenerator);
    els.genModel.addEventListener("input", updateSubmissionGenerator);
    els.genChallenge.addEventListener("change", updateSubmissionGenerator);

    els.genTypeToggle.addEventListener("click", function (ev) {
      var btn = ev.target.closest(".seg-btn");
      if (!btn || !btn.dataset.authorType) return;
      setGenAuthorType(btn.dataset.authorType);
    });

    els.copyGenMeta.addEventListener("click", function () {
      copyWithFeedback(els.copyGenMeta, state.genMetaText, "Copied meta.json");
    });

    els.copyGenCmds.addEventListener("click", function () {
      copyWithFeedback(els.copyGenCmds, state.genCmdsText, "Copied Commands");
    });


    /* Keep sideways notebook hover spread clamped cleanly within viewport height */
    els.viewProblems.addEventListener("pointerenter", function (ev) {
      var card = ev.target.closest(".problem-card");
      if (!card) return;
      var pop = card.querySelector(".notebook-hover-popover");
      if (!pop) return;
      fitNotebookPlate(pop, false);
      pop.style.top = "";
      pop.style.bottom = "";
      pop.style.transform = "";
      var rect = pop.getBoundingClientRect();
      if (rect.width === 0 || rect.height === 0) return;
      var padTop = 76;
      var padBot = 16;
      var shiftY = 0;
      if (rect.top < padTop) {
        shiftY = padTop - rect.top;
      } else if (rect.bottom > window.innerHeight - padBot) {
        shiftY = (window.innerHeight - padBot) - rect.bottom;
      }
      var padSide = 16;
      var shiftX = 0;
      if (rect.left < padSide) {
        shiftX = padSide - rect.left;
      } else if (rect.right > window.innerWidth - padSide) {
        shiftX = (window.innerWidth - padSide) - rect.right;
      }
      if (shiftX !== 0 || shiftY !== 0) {
        pop.style.transform = "translate(" + Math.round(shiftX) + "px, calc(-50% + " + Math.round(shiftY) + "px))";
      }
    }, true);

    /* Problems grid delegation */
    els.viewProblems.addEventListener("click", function (ev) {
      var deployBtn = ev.target.closest("[data-deploy-cid]");
      if (deployBtn) {
        var cid = deployBtn.dataset.deployCid;
        copyWithFeedback(deployBtn, buildAgentPrompt(cid), "Copied Agent Prompt");
        return;
      }

      var lbBtn = ev.target.closest("[data-open-lb]");
      if (lbBtn) {
        openChallengeLeaderboardDrawer(lbBtn.dataset.openLb);
        return;
      }
      var inspBtn = ev.target.closest("[data-inspect-cid]");
      if (inspBtn) {
        openNotebookModal(inspBtn.dataset.inspectCid);
      }
    });

    /* Dual Leaderboards switcher & clicks */
    els.lbModeTabs.addEventListener("click", function (ev) {
      var btn = ev.target.closest(".pill-tab");
      if (!btn || !btn.dataset.lb) return;
      switchLeaderboardTab(btn.dataset.lb);
    });

    els.impactLbBody.addEventListener("click", function (ev) {
      if (ev.target.closest("[data-stop-row]")) return;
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

    /* Impact Card modal actions */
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
    if (els.notebookModalClose) els.notebookModalClose.addEventListener("click", closeNotebookModal);
    if (els.notebookModal) {
      els.notebookModal.addEventListener("click", function (ev) {
        if (ev.target === els.notebookModal) closeNotebookModal();
      });
    }
    els.impactModal.addEventListener("click", function (ev) {
      if (ev.target === els.impactModal) closeImpactCard();
    });

    /* Drawer actions (leaderboard rows, back button, copy buttons) */
    els.drawerBody.addEventListener("click", function (ev) {
      if (ev.target.closest("[data-stop-row]")) return;

      var backBtn = ev.target.closest("[data-back-lb]");
      if (backBtn) {
        openChallengeLeaderboardDrawer(backBtn.dataset.backLb);
        return;
      }

      var copyBtn = ev.target.closest(".mini-copy-btn");
      if (copyBtn) {
        copyWithFeedback(copyBtn, copyBtn.dataset.copy || "");
        return;
      }

      var row = ev.target.closest("tr.entry-row");
      if (row && row.dataset.challenge && row.dataset.handle) {
        openReceipt(
          row.dataset.challenge,
          row.dataset.handle,
          row.dataset.fromLb ? row.dataset.challenge : null
        );
      }
    });

    els.drawerBody.addEventListener("keydown", function (ev) {
      if (ev.key !== "Enter" && ev.key !== " ") return;
      var row = ev.target.closest("tr.entry-row");
      if (!row || !row.dataset.challenge || !row.dataset.handle) return;
      ev.preventDefault();
      openReceipt(
        row.dataset.challenge,
        row.dataset.handle,
        row.dataset.fromLb ? row.dataset.challenge : null
      );
    });

    els.drawerClose.addEventListener("click", closeReceipt);
    els.drawer.addEventListener("click", function (ev) {
      if (ev.target === els.drawer) closeReceipt();
    });

    /* Submit modal actions */
    els.submitModalClose.addEventListener("click", closeSubmitModal);
    els.submitModal.addEventListener("click", function (ev) {
      if (ev.target === els.submitModal) closeSubmitModal();
    });

    els.copyHeroCurl.addEventListener("click", function () {
      copyWithFeedback(els.copyHeroCurl, "curl -sL https://maxirex2609.github.io/Strassen/join.txt");
    });
    if (els.heroSimTabs) {
      els.heroSimTabs.addEventListener("click", function (ev) {
        var tab = ev.target.closest("[data-sim-cid]");
        if (!tab) return;
        renderHeroTelemetry(tab.dataset.simCid);
      });
    }

    els.copyJoinBtn.addEventListener("click", function () {
      copyWithFeedback(els.copyJoinBtn, state.joinText);
    });

    document.addEventListener("keydown", function (ev) {
      if (ev.key === "Escape") {
        closeReceipt();
        closeImpactCard();
        closeSubmitModal();
        closeNotebookModal();
      }
    });
  }

  async function init() {
    bindEvents();
    populateChallengeSelect();
    updateSubmissionGenerator();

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

      populateChallengeSelect();
      updateSubmissionGenerator();
      renderHeroTelemetry();
      renderProblemsView();
      fitAllHoverPlates();
      window.addEventListener("resize", fitAllHoverPlates);
      renderDualLeaderboards();
    } catch (err) {
      var errHtml =
        '<div class="surface-card table-empty">Unable to load arena data (' +
        esc(err.message) +
        ").</div>";
      els.gridGold.innerHTML = errHtml;
      els.impactLbBody.innerHTML =
        '<tr><td colspan="5" class="table-empty">Unable to load rankings (' +
        esc(err.message) +
        ").</td></tr>";
      els.solvedLbBody.innerHTML = els.impactLbBody.innerHTML;
    }
  }

  init();
})();
