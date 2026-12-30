// SPDX-License-Identifier: GPL-3.0-or-later
// Hyprland-style tiling, one workspace at a time. Grew out of Devium Tiling (GPL-3.0).
//   Super+Shift+T               tiling on or off, for the workspace you are in
//   Super+Shift+Space           float or tile this window
//   Super+Alt+Shift+Left/Right  swap with the one before or after
//   Super+Alt+Return            make this the main window
// Dragging a window onto another swaps them; dragging an edge changes the split. Dialogs are left alone.

let gap = 10, outer = 10, smart = false, layout = "dwindle", share0 = 0.55, first = false, borderless = false, automatic = false, never = [];
const tiled = new Set();       // workspace ids
const order = [];              // every ordinary window, oldest first
const floating = new Set();    // windows taken out of the tiling
const ratios = {};             // "workspace|screen" -> how each split is divided, 0.5 when missing
const before = new Map();      // where a window was before it was tiled
let busy = false, ready = false;

function readSettings() {
    gap = Number(readConfig("gap", 10));
    outer = Number(readConfig("outer", 10));
    smart = yes(readConfig("smart", false));
    layout = String(readConfig("layout", "dwindle"));
    share0 = Number(readConfig("master", 55)) / 100;
    first = yes(readConfig("first", false));
    borderless = yes(readConfig("borderless", false));
    automatic = yes(readConfig("auto", false));
    never = String(readConfig("float", "")).toLowerCase().split(",").map(s => s.trim()).filter(Boolean);
}

const yes = v => v === true || String(v) === "true";
const id = d => String(d.id);
const key = w => String(w.internalId);
const place = (d, o) => id(d) + "|" + o.name;
const near = (a, b) => Math.abs(a - b) <= 3;

function tileable(w) {
    return w && !w.deleted && w.normalWindow && !w.transient && !w.specialWindow && !w.skipTaskbar && w.moveable && w.resizeable && !floating.has(key(w))
        && !never.includes(String(w.resourceClass).toLowerCase()) && !never.includes(String(w.desktopFileName).toLowerCase());
}

function windowsOn(desktop, output) {
    return order.filter(w => tileable(w) && !w.minimized && !w.fullScreen && !w.onAllDesktops && w.output === output && w.desktops.includes(desktop));
}

const rect = (x, y, width, height) => ({ x: Math.round(x), y: Math.round(y), width: Math.round(width), height: Math.round(height) });

function dwindle(r, n, share) {
    const out = [];
    for (let i = 0; i < n - 1; i++) {
        const f = share[i] || 0.5;
        if (r.width >= r.height) {
            const w = (r.width - gap) * f;
            out.push(rect(r.x, r.y, w, r.height));
            r = rect(r.x + w + gap, r.y, r.width - w - gap, r.height);
        } else {
            const h = (r.height - gap) * f;
            out.push(rect(r.x, r.y, r.width, h));
            r = rect(r.x, r.y + h + gap, r.width, r.height - h - gap);
        }
    }
    out.push(r);
    return out;
}

function columns(r, n) {
    const w = (r.width - gap * (n - 1)) / n, out = [];
    for (let i = 0; i < n; i++) out.push(rect(r.x + i * (w + gap), r.y, w, r.height));
    return out;
}

function rows(r, n) {
    const h = (r.height - gap * (n - 1)) / n, out = [];
    for (let i = 0; i < n; i++) out.push(rect(r.x, r.y + i * (h + gap), r.width, h));
    return out;
}

function grid(r, n) {
    const across = Math.ceil(Math.sqrt(n)), down = Math.ceil(n / across), out = [];
    rows(r, down).forEach((line, i) => out.push(...columns(line, i === down - 1 ? n - across * (down - 1) : across)));
    return out;
}

function master(r, n, share) {
    if (n === 1) return [r];
    const w = (r.width - gap) * (share[0] || share0), h = (r.height - gap * (n - 2)) / (n - 1);
    const out = [rect(r.x, r.y, w, r.height)];
    for (let i = 0; i < n - 1; i++) out.push(rect(r.x + w + gap, r.y + i * (h + gap), r.width - w - gap, h));
    return out;
}

function area(desktop, output, alone) {
    const a = workspace.clientArea(KWin.PlacementArea, output, desktop), g = alone && smart ? 0 : outer;
    return rect(a.x + g, a.y + g, a.width - 2 * g, a.height - 2 * g);
}

function retile(desktop) {
    if (busy || !desktop || !tiled.has(id(desktop))) return;
    busy = true;
    try {
        for (const output of workspace.screens) {
            const wins = windowsOn(desktop, output);
            if (!wins.length) continue;
            const make = { master, columns, rows, grid }[layout] || dwindle;
            const rects = make(area(desktop, output, wins.length === 1), wins.length, ratios[place(desktop, output)] || []);
            wins.forEach((w, i) => {
                if (!before.has(key(w))) before.set(key(w), rect(w.frameGeometry.x, w.frameGeometry.y, w.frameGeometry.width, w.frameGeometry.height));
                w.setMaximize(false, false);
                bare(w, borderless);
                w.frameGeometry = rects[i];
            });
        }
    } finally {
        busy = false;
    }
}

const retileAll = () => workspace.desktops.forEach(retile);
const retileFor = w => (w.onAllDesktops ? workspace.desktops : w.desktops).forEach(retile);

const stripped = new Set();   // windows whose frame was taken off here
function bare(w, on) {
    if (on && !w.noBorder) { w.noBorder = true; stripped.add(key(w)); }
    else if (!on && stripped.delete(key(w))) w.noBorder = false;
}

function giveBack(w) {
    bare(w, false);
    const r = before.get(key(w));
    before.delete(key(w));
    if (r && !w.deleted) w.frameGeometry = r;
}

function swap(a, b) {
    const i = order.indexOf(a), j = order.indexOf(b);
    if (i < 0 || j < 0 || i === j) return;
    order[i] = b;
    order[j] = a;
    retileFor(a);
}

// An edge was dragged: turn the new size into the share of the split that window belongs to.
function resized(w) {
    const desktop = workspace.currentDesktop, wins = windowsOn(desktop, w.output), i = wins.indexOf(w);
    if (wins.length < 2 || layout === "columns" || layout === "rows" || layout === "grid") return;
    const k = place(desktop, w.output), share = (ratios[k] || []).slice(), g = w.frameGeometry, all = area(desktop, w.output);
    const limit = f => Math.min(0.85, Math.max(0.15, f));
    if (layout === "master") {
        const width = i === 0 ? g.width : all.width - gap - g.width;
        share[0] = limit(width / (all.width - gap));
    } else {
        // the last window has no split of its own; it is what the one before leaves over
        const s = Math.min(i, wins.length - 2);
        let r = all;
        for (let n = 0; n < s; n++) r = dwindle(r, 2, [share[n] || 0.5])[1];
        const sideways = r.width >= r.height, whole = (sideways ? r.width : r.height) - gap, mine = sideways ? g.width : g.height;
        share[s] = limit((i === s ? mine : whole - mine) / whole);
    }
    ratios[k] = share;
}

function dropped(w, start) {
    if (!tileable(w) || !tiled.has(id(workspace.currentDesktop))) return;
    const g = w.frameGeometry;
    if (start && (!near(start.width, g.width) || !near(start.height, g.height))) {
        resized(w);
    } else {
        const x = workspace.cursorPos.x, y = workspace.cursorPos.y;
        const onto = windowsOn(workspace.currentDesktop, w.output).find(o => {
            const r = o.frameGeometry;
            return o !== w && x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
        });
        if (onto) return swap(w, onto);
    }
    retileFor(w);
}

function add(w) {
    if (!w || !w.normalWindow || order.includes(w)) return;
    first && ready ? order.unshift(w) : order.push(w);
    let start = null, was = w.desktops.slice();
    w.minimizedChanged.connect(() => retileFor(w));
    w.fullScreenChanged.connect(() => retileFor(w));
    w.outputChanged.connect(retileAll);
    w.desktopsChanged.connect(() => { was.forEach(retile); was = w.desktops.slice(); retileFor(w); });
    w.interactiveMoveResizeStarted.connect(() => { start = rect(w.frameGeometry.x, w.frameGeometry.y, w.frameGeometry.width, w.frameGeometry.height); });
    w.interactiveMoveResizeFinished.connect(() => dropped(w, start));
    retileFor(w);
    // Many apps set their own size a moment after opening.
    for (const ms of [150, 700]) {
        const t = new QTimer();
        t.singleShot = true;
        t.interval = ms;
        t.timeout.connect(() => { if (!w.deleted) retileFor(w); });
        t.start();
    }
}

function tell(desktop, on) {
    callDBus("org.bismuth.Shell", "/System", "org.bismuth.System", "tilingState", id(desktop), on);
}

function toggle() {
    const d = workspace.currentDesktop;
    if (tiled.has(id(d))) {
        tiled.delete(id(d));
        workspace.screens.forEach(o => windowsOn(d, o).forEach(giveBack));
        tell(d, false);
    } else {
        tiled.add(id(d));
        retile(d);
        tell(d, true);
    }
}

function neighbour(step) {
    const w = workspace.activeWindow;
    if (!w) return;
    const wins = windowsOn(workspace.currentDesktop, w.output), i = wins.indexOf(w);
    if (i >= 0 && wins.length > 1) swap(w, wins[(i + step + wins.length) % wins.length]);
}

// Tiling from the start, on every workspace. Turning it off for one still works.
const seen = new Set();
function everywhere() {
    if (!automatic) return seen.clear();
    for (const d of workspace.desktops) {
        if (seen.has(id(d))) continue;
        seen.add(id(d));
        if (!tiled.has(id(d))) { tiled.add(id(d)); tell(d, true); }
    }
}

readSettings();
workspace.windowList().forEach(add);
ready = true;
workspace.windowAdded.connect(add);
workspace.windowRemoved.connect(w => {
    const i = order.indexOf(w);
    if (i >= 0) order.splice(i, 1);
    floating.delete(key(w));
    before.delete(key(w));
    stripped.delete(key(w));
    retileAll();
});
workspace.currentDesktopChanged.connect(() => retile(workspace.currentDesktop));
workspace.screensChanged.connect(retileAll);
workspace.desktopsChanged.connect(() => { everywhere(); retileAll(); });
options.configChanged.connect(() => { readSettings(); everywhere(); retileAll(); });

registerShortcut("BismuthTilingToggle", "Tiling on or off for this workspace", "Meta+Shift+T", toggle);
registerShortcut("BismuthTilingFloat", "Float or tile this window", "Meta+Shift+Space", () => {
    const w = workspace.activeWindow;
    if (!w || !tiled.has(id(workspace.currentDesktop))) return;
    if (!floating.delete(key(w))) { floating.add(key(w)); giveBack(w); }
    retileFor(w);
});
registerShortcut("BismuthTilingBack", "Swap with the window before", "Meta+Alt+Shift+Left", () => neighbour(-1));
registerShortcut("BismuthTilingForward", "Swap with the window after", "Meta+Alt+Shift+Right", () => neighbour(1));
registerShortcut("BismuthTilingMain", "Make this the main window", "Meta+Alt+Return", () => {
    const w = workspace.activeWindow, i = order.indexOf(w);
    if (i > 0) { order.splice(i, 1); order.unshift(w); retileFor(w); }
});

// The shell remembers which workspaces were tiled if KWin or this script restarts.
callDBus("org.bismuth.Shell", "/System", "org.bismuth.System", "tilingDesktops", list => {
    String(list || "").split(",").filter(Boolean).forEach(d => tiled.add(d));
    everywhere();
    retileAll();
});
