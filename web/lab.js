/* VibeKoder brand laboratory — the browser half of the splash screen work.
 *
 * Presentation only.  Every colour, hex, angle and contrast figure on the page
 * comes out of web/palette.js; this file decides what is shown, not what colour
 * it is.
 *
 * Loaded as a *classic* script, deliberately.  A page opened straight from
 * file:// has an opaque origin, and Chromium refuses to load any ES module from
 * one (module fetches are CORS-checked: "net::ERR_FAILED"), so
 * `<script type="module" src="./lab.js">` would show an empty page for anyone
 * who double-clicks the file.  Classic scripts do load from file://, so:
 *
 *   - served over http(s)  → the real modules are imported and used;
 *   - opened from file://  → the mirror below is used.
 *
 * The mirror is a verbatim copy of web/palette.js and web/logo-template.js.  It
 * is the price of the file:// requirement; when the real module is reachable
 * `auditMirror()` compares the two and the page says so in its footer, so drift
 * is visible rather than silent.
 */
(function () {
  "use strict";

  /* ------------------------------------------------------------------ *
   * Engine mirror — see the note above.                                  *
   * ------------------------------------------------------------------ */

/*__PALETTE_MIRROR__*/

/*__LOGO_MIRROR__*/

  const MIRROR = Object.freeze(
    Object.assign(Object.create(null), ENGINE_MIRROR, { LOGO_TEMPLATE: LOGO_TEMPLATE_MIRROR })
  );


  /**
   * The engine, from wherever this page is able to reach it.
   * @returns {Promise<{api: object, source: "module"|"mirror", reason: string}>}
   */
  async function loadEngine() {
    try {
      const [palette, template] = await Promise.all([
        import("./palette.js"),
        import("./logo-template.js"),
      ]);
      return {
        api: Object.assign(Object.create(null), palette, { LOGO_TEMPLATE: template.LOGO_TEMPLATE }),
        source: "module",
        reason: "",
      };
    } catch (err) {
      return { api: MIRROR, source: "mirror", reason: String(err && err.message ? err.message : err) };
    }
  }

  /**
   * Probes used to compare the mirror against the live module.  Each probe is
   * called with the engine it is auditing, so identical arguments reach both
   * copies — including the logo template, which is per-engine.
   */
  const AUDIT_PROBES = [
    { name: "schemeAt(light)", call: (e, t) => e.schemeAt(t, false) },
    { name: "schemeAt(dark)", call: (e, t) => e.schemeAt(t, true) },
    { name: "thetaAt", call: (e, t) => e.thetaAt(t * 1000) },
    { name: "contrastRatio", call: (e, t) => e.contrastRatio(e.schemeAt(t, false).a, e.schemeAt(t, false).b) },
    { name: "renderLogo", call: (e, t, tmpl) => e.renderLogo(tmpl, e.schemeAt(t, false)) },
  ];

  const AUDIT_CONSTANTS = ["ANCHOR_A", "ANCHOR_B", "ROTATION_PERIOD_MS", "SCHEMES"];

  const AUDIT_ANGLES = [0, 0.5, 45, 90.5, 135, 180, 225, 270, 315, 359.5];

  /**
   * Compare the mirror against the live module, probe by probe.  Only ever runs
   * when the live module actually loaded.  Returns the differences found — an
   * empty array means the copy is honest.
   */
  function auditMirror(api) {
    const diffs = [];
    const note = (text) => { if (diffs.length < 8) diffs.push(text); };

    for (const name of AUDIT_CONSTANTS) {
      if (JSON.stringify(MIRROR[name]) !== JSON.stringify(api[name])) note(name + " differs");
    }
    if (MIRROR.LOGO_TEMPLATE !== api.LOGO_TEMPLATE) note("LOGO_TEMPLATE differs");

    for (const theta of AUDIT_ANGLES) {
      for (const probe of AUDIT_PROBES) {
        let mirrored = null;
        let real = null;
        try { mirrored = probe.call(MIRROR, theta, MIRROR.LOGO_TEMPLATE); }
        catch (err) { note(probe.name + ": mirror threw"); }
        try { real = probe.call(api, theta, api.LOGO_TEMPLATE); }
        catch (err) { note(probe.name + ": palette.js threw"); }
        if (mirrored === null || real === null) continue;
        if (JSON.stringify(mirrored) !== JSON.stringify(real)) {
          note(probe.name + " differs at θ " + theta);
        }
      }
    }
    return diffs;
  }

  /* ------------------------------------------------------------------ *
   * Small DOM helpers.                                                   *
   * ------------------------------------------------------------------ */

  const $ = (id) => document.getElementById(id);

  function el(tag, className, text) {
    const node = document.createElement(tag);
    if (className) node.className = className;
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  /** A colour chip whose background is a colour the page itself produced. */
  function swatch(hex, extraClass) {
    const s = el("span", "swatch" + (extraClass ? " " + extraClass : ""));
    s.style.backgroundColor = hex;
    return s;
  }

  /** hex + code, the pairing used everywhere a colour is reported. */
  function colourChip(hex) {
    const wrap = el("span", "chip");
    wrap.appendChild(swatch(hex));
    wrap.appendChild(el("code", null, hex));
    return wrap;
  }

  let logoSerial = 0;

  /**
   * Build a recolourable logo element from the generated template.
   *
   * `renderLogo` substitutes only engine-produced hex strings into a template
   * that ships in this repository, so the result is trusted markup — but it is
   * still parsed by DOMParser rather than assigned to innerHTML, which both
   * validates it and lets us drop the XML prolog that would otherwise be
   * swallowed as a bogus comment by the HTML parser.
   *
   * @returns {{svg: SVGSVGElement, recolour: (scheme: object) => void}}
   */
  function makeLogo(engine, scheme, options) {
    const opts = options || {};
    const markup = engine.renderLogo(engine.LOGO_TEMPLATE, scheme);
    const doc = new DOMParser().parseFromString(markup, "image/svg+xml");
    if (doc.getElementsByTagName("parsererror").length > 0) {
      throw new Error("logo template is not well-formed XML");
    }
    const svg = document.importNode(doc.documentElement, true);
    if (!svg || svg.nodeName.toLowerCase() !== "svg") {
      throw new Error("logo template did not parse to an <svg> element");
    }

    // Sizing is CSS's job; the viewBox keeps the aspect ratio honest.
    svg.removeAttribute("width");
    svg.removeAttribute("height");
    svg.setAttribute("class", "vk-logo");
    svg.setAttribute("focusable", "false");

    // The template ships one fixed id per title.  With nine copies of the
    // lockup on the page those would collide, so re-scope them per instance and
    // repoint anything that references them.
    const uid = String(++logoSerial);
    const remap = new Map();
    for (const node of svg.querySelectorAll("[id]")) {
      remap.set(node.id, node.id + "-" + uid);
    }
    for (const node of svg.querySelectorAll("[id]")) {
      node.id = remap.get(node.id);
    }
    for (const node of svg.querySelectorAll("[aria-labelledby],[aria-describedby]")) {
      for (const attr of ["aria-labelledby", "aria-describedby"]) {
        const value = node.getAttribute(attr);
        if (!value) continue;
        node.setAttribute(attr, value.split(/\s+/).map((t) => remap.get(t) || t).join(" "));
      }
    }

    // Cache the colour slots once; the live logo repaints 30 times a second and
    // re-parsing the template at that rate would be silly.
    const slots = { A: [], B: [], INK: [] };
    for (const node of svg.querySelectorAll("[data-slot]")) {
      const slot = node.getAttribute("data-slot");
      if (slots[slot]) slots[slot].push(node);
    }
    const all = Array.prototype.slice.call(svg.querySelectorAll("[data-slot]"));

    return {
      svg: svg,
      recolour: function (next) {
        for (const node of slots.A) node.setAttribute("fill", next.a);
        for (const node of slots.B) node.setAttribute("fill", next.b);
        for (const node of slots.INK) node.setAttribute("fill", next.ink);
        if (opts.mono) for (const node of all) node.setAttribute("fill", next.ink);
      },
    };
  }

  /* ------------------------------------------------------------------ *
   * The living logo (section 1).                                         *
   * ------------------------------------------------------------------ */

  const FRAME_BUDGET_MS = 1000 / 30; // the DOM is repainted at most 30 times a second

  function initLiving(engine, state) {
    const host = $("live-logo");
    const logo = makeLogo(engine, engine.schemeAt(0, false), {});
    host.appendChild(logo.svg);

    const out = {
      theta: $("live-theta"),
      hue: $("live-hue"),
      a: $("live-a"),
      b: $("live-b"),
      ink: $("live-ink"),
      aSwatch: $("live-a-swatch"),
      bSwatch: $("live-b-swatch"),
      inkSwatch: $("live-ink-swatch"),
    };
    const scrub = $("scrub");
    const playButton = $("play-toggle");
    const motionNote = $("motion-note");
    const periodSeconds = Math.round(engine.ROTATION_PERIOD_MS / 1000);
    $("live-period").textContent = String(periodSeconds);

    let rafId = 0;
    let lastPaint = -Infinity;
    let lastTheta = null;

    function paint(theta) {
      const scheme = engine.schemeAt(theta, false);
      logo.recolour(scheme);

      // The page itself is themed by the engine: every custom property below is
      // read by style.css.
      const root = document.documentElement.style;
      root.setProperty("--a", scheme.a);
      root.setProperty("--b", scheme.b);
      root.setProperty("--ink", scheme.ink);
      root.setProperty("--paper", scheme.paper);
      root.setProperty("--plate", scheme.plate);
      root.setProperty("--on-accent", scheme.onAccent);

      if (lastTheta === null || Math.abs(theta - lastTheta) > 0.049) {
        lastTheta = theta;
        out.theta.textContent = theta.toFixed(1) + "°";
        out.hue.textContent = scheme.hue.toFixed(1) + "°";
        out.a.textContent = scheme.a;
        out.b.textContent = scheme.b;
        out.ink.textContent = scheme.ink;
        out.aSwatch.style.backgroundColor = scheme.a;
        out.bSwatch.style.backgroundColor = scheme.b;
        out.inkSwatch.style.backgroundColor = scheme.ink;
        if (state.mode === "clock") scrub.value = theta.toFixed(1);
      }
      return scheme;
    }

    function frame(now) {
      rafId = requestAnimationFrame(frame);
      if (now - lastPaint < FRAME_BUDGET_MS) return;
      // Keep the sub-frame remainder, or the repaints drift later and later.
      lastPaint = now - ((now - lastPaint) % FRAME_BUDGET_MS);
      paint(state.mode === "clock" ? engine.thetaAt(Date.now()) : state.theta);
    }

    function syncButton() {
      playButton.textContent = state.playing ? "Pause rotation" : "Play rotation";
    }

    function start() {
      if (rafId) return;
      lastPaint = -Infinity;
      rafId = requestAnimationFrame(frame);
    }

    function stop() {
      if (rafId) cancelAnimationFrame(rafId);
      rafId = 0;
    }

    playButton.addEventListener("click", function () {
      if (state.reducedMotion) return;
      state.playing = !state.playing;
      if (state.playing) {
        state.mode = "clock";
        start();
      } else {
        stop();
        paint(state.theta);
      }
      syncButton();
    });

    // The scrubber takes the clock over while it is being dragged, and hands it
    // straight back to the scrubbed angle when released.
    scrub.addEventListener("input", function () {
      state.theta = Number(scrub.value);
      if (state.mode !== "scrub") {
        state.mode = "scrub";
        if (state.playing) {
          state.playing = false;
          stop();
          syncButton();
        }
      }
      paint(state.theta);
    });

    const reducedQuery = window.matchMedia("(prefers-reduced-motion: reduce)");
    function applyMotionPreference() {
      state.reducedMotion = reducedQuery.matches;
      if (state.reducedMotion) {
        state.playing = false;
        state.mode = "scrub";
        state.theta = 0;
        stop();
        motionNote.hidden = false;
        playButton.disabled = true;
        playButton.textContent = "Rotation off (reduced motion)";
        scrub.value = "0";
        paint(0);
      } else {
        motionNote.hidden = true;
        playButton.disabled = false;
        if (!state.playing) {
          state.playing = true;
          state.mode = "clock";
          syncButton();
          start();
        }
      }
    }
    if (typeof reducedQuery.addEventListener === "function") {
      reducedQuery.addEventListener("change", applyMotionPreference);
    } else if (typeof reducedQuery.addListener === "function") {
      reducedQuery.addListener(applyMotionPreference);
    }
    applyMotionPreference();

    syncButton();
    paint(state.mode === "clock" ? engine.thetaAt(Date.now()) : state.theta);
  }

  /* ------------------------------------------------------------------ *
   * The family (section 2).                                              *
   * ------------------------------------------------------------------ */

  function verdictWord(ratio, threshold) {
    return ratio >= threshold ? "Pass" : "Fail";
  }

  function pill(text, ok) {
    return el("span", "pill " + (ok ? "pill--pass" : "pill--fail"), text);
  }

  function initFamily(engine) {
    const grid = $("family-grid");

    for (const entry of engine.SCHEMES) {
      const scheme = engine.schemeAt(entry.theta, false);
      const ratio = engine.contrastRatio(scheme.ink, scheme.paper);

      const item = el("li", "card");
      item.style.setProperty("--card-a", scheme.a);
      item.style.setProperty("--card-b", scheme.b);

      const head = el("div", "card__head");
      head.appendChild(el("h3", "card__title", entry.label));
      head.appendChild(el("p", "card__theta", "θ " + entry.theta + "°"));
      item.appendChild(head);

      const plate = el("div", "card__plate");
      const logo = makeLogo(engine, scheme, {});
      plate.appendChild(logo.svg);
      item.appendChild(plate);

      const facts = el("dl", "facts");
      const addFact = function (term, valueNode) {
        const group = el("div", "facts__row");
        group.appendChild(el("dt", null, term));
        const dd = el("dd");
        dd.appendChild(valueNode);
        group.appendChild(dd);
        facts.appendChild(group);
      };

      addFact("a", colourChip(scheme.a));
      addFact("b", colourChip(scheme.b));

      const ratioLine = el("span", "ratio-line");
      ratioLine.appendChild(el("span", "ratio", ratio.toFixed(2) + ":1"));
      ratioLine.appendChild(pill(ratio >= 4.5 ? "AA body" : ratio >= 3 ? "AA large only" : "Not text-safe",
        ratio >= (ratio >= 4.5 ? 4.5 : 3)));
      addFact("ink on paper", ratioLine);

      item.appendChild(facts);
      grid.appendChild(item);
    }
  }

  /* ------------------------------------------------------------------ *
   * Splash preview (section 3).                                          *
   * ------------------------------------------------------------------ */

  const APPLICATIONS = ["DirectDAV", "AkwaintNext", "Corbomite", "Penelope", "QtHugo", "Kiln"];

  function initSplash(engine) {
    const picker = $("splash-scheme");
    const cycleButton = $("app-cycle");
    const readout = $("app-name-readout");
    const darkScreen = $("splash-dark");
    const lightScreen = $("splash-light");

    let appIndex = 0;

    for (const entry of engine.SCHEMES) {
      const option = el("option", null, entry.label + " (θ " + entry.theta + "°)");
      option.value = entry.key;
      picker.appendChild(option);
    }

    const darkLockup = makeLogo(engine, engine.schemeAt(0, true), { mono: true });
    const lightLockup = makeLogo(engine, engine.schemeAt(0, false), { mono: true });
    $("splash-dark-lockup").appendChild(darkLockup.svg);
    $("splash-light-lockup").appendChild(lightLockup.svg);

    function applyScheme() {
      const entry = engine.SCHEMES.find((s) => s.key === picker.value) || engine.SCHEMES[0];
      const dark = engine.schemeAt(entry.theta, true);
      const light = engine.schemeAt(entry.theta, false);

      darkScreen.style.setProperty("--a", dark.a);
      darkScreen.style.setProperty("--b", dark.b);
      darkScreen.style.setProperty("--ink", dark.ink);
      darkScreen.style.setProperty("--paper", dark.paper);
      darkScreen.style.setProperty("--plate", dark.plate);

      lightScreen.style.setProperty("--a", light.a);
      lightScreen.style.setProperty("--b", light.b);
      lightScreen.style.setProperty("--ink", light.ink);
      lightScreen.style.setProperty("--paper", light.paper);
      lightScreen.style.setProperty("--plate", light.plate);

      darkLockup.recolour(dark);
      lightLockup.recolour(light);
    }

    function applyApp() {
      const name = APPLICATIONS[appIndex];
      readout.textContent = name;
      for (const node of document.querySelectorAll("[data-app-name]")) {
        node.textContent = name;
      }
    }

    picker.addEventListener("change", applyScheme);
    cycleButton.addEventListener("click", function () {
      appIndex = (appIndex + 1) % APPLICATIONS.length;
      applyApp();
    });

    applyApp();
    applyScheme();
  }

  /* ------------------------------------------------------------------ *
   * Contrast report (section 4).                                         *
   * ------------------------------------------------------------------ */

  const THRESHOLDS = { body: 4.5, large: 3.0, distinct: 1.0 };

  function plainVerdict(ratio) {
    if (ratio >= THRESHOLDS.body) return "Comfortable for body text and large headings.";
    if (ratio >= THRESHOLDS.large) return "Large headings and non-text UI only; body text fails.";
    return "Unusable as text at this size; a graphic accent at best.";
  }

  function initContrast(engine) {
    const body = $("contrast-body");
    let bodyPasses = 0;
    let total = 0;

    for (const entry of engine.SCHEMES) {
      const scheme = engine.schemeAt(entry.theta, false);
      const pairs = [
        { name: "ink on paper", fg: scheme.ink, bg: scheme.paper },
        { name: "onAccent on a", fg: scheme.onAccent, bg: scheme.a },
      ];

      pairs.forEach(function (pair, index) {
        const ratio = engine.contrastRatio(pair.fg, pair.bg);
        total += 1;
        const okBody = ratio >= THRESHOLDS.body;
        const okLarge = ratio >= THRESHOLDS.large;
        const okDistinct = ratio >= THRESHOLDS.distinct;
        if (okBody) bodyPasses += 1;

        const row = el("tr", index === 0 ? "row-first" : null);
        const nameCell = el("th", null);
        nameCell.setAttribute("scope", "row");
        nameCell.appendChild(el("span", "row-scheme", entry.label));
        nameCell.appendChild(el("span", "row-pair", pair.name));
        row.appendChild(nameCell);

        row.appendChild(el("td", null, colourChip(pair.fg)));
        row.appendChild(el("td", null, colourChip(pair.bg)));

        const ratioCell = el("td", "num");
        ratioCell.appendChild(el("span", "ratio", ratio.toFixed(2)));
        // The verdict uses the exact ratio; say so when the printed number would
        // read as a pass.
        const shown = Number(ratio.toFixed(2));
        if (shown >= THRESHOLDS.body && !okBody) {
          const flag = el("span", "flag", "▲");
          flag.title = "Exact ratio is " + ratio.toFixed(4) + ", which is below 4.5 — the displayed 4.50 is rounded up.";
          ratioCell.appendChild(flag);
        }
        row.appendChild(ratioCell);

        row.appendChild(el("td", null, pill("Pass", okBody)));
        row.appendChild(el("td", null, pill("Pass", okLarge)));
        row.appendChild(el("td", null, pill("Pass", okDistinct)));

        const verdict = el("td", "verdict");
        verdict.appendChild(el("span", "verdict-text", plainVerdict(ratio)));
        if (pair.name === "onAccent on a" && okBody) {
          verdict.appendChild(el("span", "verdict-note", "Text set on the accent colour."));
        }
        row.appendChild(verdict);

        body.appendChild(row);
      });
    }

    $("contrast-summary").textContent =
      bodyPasses + " of " + total + " pairs clear AA for body text (" +
      (total - bodyPasses) + " do not).";
  }

  /* ------------------------------------------------------------------ *
   * Boot.                                                               *
   * ------------------------------------------------------------------ */

  function reportEngine(result, diffs) {
    const badge = $("engine-badge");
    if (result.source === "module") {
      if (diffs.length === 0) {
        badge.textContent = "engine: web/palette.js (live module)";
        badge.classList.add("badge--ok");
      } else {
        badge.textContent = "engine: web/palette.js (live module) — mirror drift: " + diffs.join("; ");
        badge.classList.add("badge--bad");
      }
    } else {
      badge.textContent = "engine: embedded mirror of web/palette.js — opened from file://, " +
        "so the ES module could not be loaded (" + result.reason + ")";
      badge.classList.add("badge--warn");
    }
  }

  function boot(engine) {
    const state = { mode: "clock", theta: 0, playing: true, reducedMotion: false };
    initLiving(engine, state);
    initFamily(engine);
    initSplash(engine);
    initContrast(engine);
  }

  function start() {
    loadEngine().then(function (result) {
      const engine = result.api;
      // The engine surface this page needs: renderLogo, schemeAt, contrastRatio,
      // thetaAt, ROTATION_PERIOD_MS, SCHEMES and LOGO_TEMPLATE.
      boot(engine);
      reportEngine(result, result.source === "module" ? auditMirror(engine) : []);
    }).catch(function (err) {
      const badge = $("engine-badge");
      badge.textContent = "engine failed to start: " + err;
      badge.classList.add("badge--bad");
    });
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", start);
  } else {
    start();
  }
})();